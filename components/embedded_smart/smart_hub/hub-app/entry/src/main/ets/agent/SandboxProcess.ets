/**
 * 用运行时包里的 Node 启动的子进程的公共部分：创建进程、记录进程号、查询和结束进程、等待就绪。
 * Agent（AgentProcess）和中枢服务（HubCoreProcess）都基于它，所以两者的启动方式、环境变量和系统调用垫片相同。
 *
 * 进程结构：加载器(rt/ld-linux-aarch64.so.1) → Node(rt/node) → 脚本
 * 板子自带的系统库是 musl 版，Node 需要 glibc，所以经自带的 glibc 加载器启动。
 */
import { http } from '@kit.NetworkKit';
import { hilog } from '@kit.PerformanceAnalysisKit';
import { getExitStatus, isProcessAlive, startProcess, stopProcess } from 'libhub_process.so';
import { readTextIfPresent, writeText } from './SandboxFiles';

const DOMAIN = 0x1201;

const POLL_INTERVAL_MS = 500;

function sleep(ms: number): Promise<void> {
  return new Promise<void>((resolve: (value: void) => void): void => {
    setTimeout((): void => {
      resolve();
    }, ms);
  });
}

/** 请求本机的一个地址，返回状态码是否为 200；连接不上或超时都返回 false */
export function httpGetOk(url: string): Promise<boolean> {
  const client = http.createHttp();
  const options: http.HttpRequestOptions = {
    method: http.RequestMethod.GET,
    expectDataType: http.HttpDataType.STRING,
    connectTimeout: 2000,
    readTimeout: 2000
  };
  return client.request(url, options)
    .then((response: http.HttpResponse): boolean => {
      client.destroy();
      return response.responseCode === 200;
    })
    .catch((): boolean => {
      client.destroy();
      return false;
    });
}

export class SandboxProcess {
  private pid: number = -1;
  protected filesDir: string = '';
  /** 进程的名字，用在日志和错误信息中 */
  private label: string = '';
  /** 日志标签 */
  private tag: string = '';
  /** 记录进程号的文件名（位于应用沙箱根目录下）；应用重启后据此找到并结束上一轮遗留的进程 */
  private pidFile: string = '';
  /** 进程的标准输出和错误写入的文件（相对于应用沙箱根目录） */
  private logFile: string = '';

  constructor(label: string, tag: string, pidFile: string, logFile: string) {
    this.label = label;
    this.tag = tag;
    this.pidFile = pidFile;
    this.logFile = logFile;
  }

  /**
   * 启动进程，等它就绪后返回。
   * scriptArgs 是传给 Node 的参数，第一项是要运行的脚本；readyUrl 返回 200 即视为就绪。
   */
  protected async launch(filesDir: string, scriptArgs: string[], cwd: string, readyUrl: string,
    timeoutMs: number): Promise<void> {
    this.filesDir = filesDir;
    const runtimeDir = `${filesDir}/rt`;
    const argv: string[] = ['--library-path', runtimeDir, `${runtimeDir}/node`];
    for (const arg of scriptArgs) {
      argv.push(arg);
    }
    const pid = startProcess(
      `${runtimeDir}/ld-linux-aarch64.so.1`, argv, cwd, this.buildEnvironment(), `${filesDir}/${this.logFile}`);
    if (pid <= 0) {
      throw new Error(`无法创建 ${this.label} 进程`);
    }
    this.pid = pid;
    writeText(`${filesDir}/${this.pidFile}`, `${pid}\n`);
    hilog.info(DOMAIN, this.tag, `${this.label} 进程已创建，进程号 ${pid}`);
    await this.waitUntilReady(readyUrl, timeoutMs);
  }

  /** 结束上一轮应用留下的进程（应用重启后它不再是本进程的子进程） */
  stopStale(filesDir: string): void {
    const text: string = readTextIfPresent(`${filesDir}/${this.pidFile}`).trim();
    const stalePid: number = Number(text);
    if (text.length === 0 || !Number.isInteger(stalePid) || stalePid <= 0) {
      return;
    }
    if (isProcessAlive(stalePid)) {
      hilog.info(DOMAIN, this.tag, `结束上一轮遗留的 ${this.label} 进程 ${stalePid}`);
      stopProcess(stalePid);
    }
  }

  stop(): void {
    if (this.pid > 0) {
      stopProcess(this.pid);
      this.pid = -1;
    }
  }

  isAlive(): boolean {
    return this.pid > 0 && isProcessAlive(this.pid);
  }

  /** 查询 readyUrl，直到返回 200。进程在就绪之前退出，或者超过 timeoutMs 仍未就绪，都视为启动失败 */
  private async waitUntilReady(readyUrl: string, timeoutMs: number): Promise<void> {
    const deadline = Date.now() + timeoutMs;
    while (Date.now() < deadline) {
      if (await httpGetOk(readyUrl)) {
        hilog.info(DOMAIN, this.tag, `${this.label} 已就绪`);
        return;
      }
      if (!this.isAlive()) {
        // 先查询退出状态再读日志：两步之间进程状态不会再变化
        const exit = this.describeExit();
        const tail = readTextIfPresent(`${this.filesDir}/${this.logFile}`).trim();
        hilog.error(DOMAIN, this.tag, `${this.label} 进程退出，${exit}；日志末尾：${tail.length > 0 ? tail.slice(-400) : '（空）'}`);
        throw new Error(`${this.label} 进程启动后即退出（${exit}），详情见 ${this.logFile}`);
      }
      await sleep(POLL_INTERVAL_MS);
    }
    this.stop();
    throw new Error(`等待 ${this.label} 就绪超时`);
  }

  /** 把进程的结束状态写成一句话 */
  private describeExit(): string {
    const status: number = getExitStatus(this.pid);
    if (status < 0) {
      return `被信号 ${-status} 终止`;
    }
    return status >= 0 ? `退出码 ${status}` : '结束状态未知';
  }

  /** 子进程不继承应用的环境变量，按运行时的需要逐项给出 */
  private buildEnvironment(): string[] {
    const env: string[] = [
      `PATH=${this.filesDir}/rt:/bin:/usr/bin:/system/bin:/system/xbin:/vendor/bin`,
      `HOME=${this.filesDir}`,
      `TMPDIR=${this.filesDir}/tmp`,
      `LD_LIBRARY_PATH=${this.filesDir}/rt`,
      // 以下环境变量沿用板子上已验证的启动参数（hub-build/tools/device/run_cli.sh）
      'GLIBC_TUNABLES=glibc.pthread.rseq=0',
      `OPENDESK_BUILTIN_PLUGINS_DIRECTORY=${this.filesDir}/plugins`,
      // 加载系统调用垫片：让 Node 对名单之外调用的探测得到"不支持"的结果（见 tools/syscall_shim.c）
      `LD_PRELOAD=${this.filesDir}/rt/libsyscall_shim.so`
    ];
    return env;
  }
}
