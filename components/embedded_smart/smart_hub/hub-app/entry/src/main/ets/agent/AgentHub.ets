/**
 * Agent 与中枢服务的统一管理入口。
 *
 * 启动顺序：开放本地接口 →（必要时）安装运行时 → 启动中枢服务并等它就绪 → 启动 Agent 进程并等它就绪。
 * 本地接口最先开放，这样在安装、启动期间调用方查询 /health 就能知道当前进度。
 * 中枢服务必须先于 Agent 就绪：Agent 只在启动后的头几秒连接中枢服务提供的工具，之后不再重试；
 * 中枢服务也是在开始监听之前，才把这些工具登记到 Agent 的配置里。
 *
 * 两个进程在运行中意外退出时会自动重启，重试间隔逐次加长（最长 1 分钟）：
 *   Agent 退出：只重启 Agent。
 *   中枢服务退出：先结束 Agent，重启中枢服务，等它就绪后再重启 Agent，否则 Agent 连不上重启后的中枢服务。
 * 首次安装或启动就失败时停在失败状态，重新启动应用时会再试一次。
 */
import { resourceManager } from '@kit.LocalizationKit';
import { hilog } from '@kit.PerformanceAnalysisKit';
import { AgentGateway } from './AgentGateway';
import { AgentProcess } from './AgentProcess';
import { HubCoreProcess } from './HubCoreProcess';
import { ensureRuntime } from './AgentRuntime';

const TAG = 'HubAgent';
const DOMAIN = 0x1201;
/** 检查两个进程是否仍在运行的间隔 */
const CHECK_INTERVAL_MS = 3000;
/** 进程运行超过这个时长后再退出，视为偶发问题，下次立即重启 */
const STABLE_RUN_MS = 30000;
const FIRST_RETRY_DELAY_MS = 1000;
const MAX_RETRY_DELAY_MS = 60000;

export type HubState = 'idle' | 'installing' | 'starting' | 'ready' | 'failed' | 'stopped';

export class AgentHub {
  private static readonly instance: AgentHub = new AgentHub();

  static getInstance(): AgentHub {
    return AgentHub.instance;
  }

  private state: HubState = 'idle';
  private detail: string = '';
  private process: AgentProcess = new AgentProcess();
  private hubCore: HubCoreProcess = new HubCoreProcess();
  private gateway: AgentGateway = new AgentGateway();
  private resMgr: resourceManager.ResourceManager | undefined = undefined;
  private filesDir: string = '';
  /** 正在进行的首次启动流程；启动结束后清空，失败后允许再次调用 start 重试 */
  private starting: Promise<void> | undefined = undefined;
  /** 启动流程（首次启动或重启）是否正在进行 */
  private launching: boolean = false;
  private supervisor: number = -1;
  /** 已安排、还没开始的重启 */
  private restartTimer: number = -1;
  private startedAt: number = 0;
  private retryDelayMs: number = FIRST_RETRY_DELAY_MS;

  private constructor() {
    this.gateway.isReady = (): boolean => this.state === 'ready' && this.process.isAlive() && this.hubCore.isAlive();
    this.gateway.stateText = (): string => this.state;
  }

  /** 开始提供 Agent 服务。首次调用会启动流程，之后的调用返回同一个启动流程 */
  start(resMgr: resourceManager.ResourceManager, filesDir: string): Promise<void> {
    this.resMgr = resMgr;
    this.filesDir = filesDir;
    this.gateway.setWorkspace(`${filesDir}/workspace`);
    if (!this.starting) {
      this.starting = this.launch(true);
    }
    return this.starting;
  }

  stop(): void {
    if (this.supervisor >= 0) {
      clearInterval(this.supervisor);
      this.supervisor = -1;
    }
    this.cancelRestart();
    // 与启动的顺序相反：先结束 Agent，再结束中枢服务
    this.process.stop();
    this.hubCore.stop();
    this.gateway.stop();
    this.setState('stopped', '');
  }

  getState(): HubState {
    return this.state;
  }

  getDetail(): string {
    return this.detail;
  }

  /** installRuntime 为 true 时是应用启动后的第一次：必要时安装运行时，并结束上一轮应用留下的进程 */
  private async launch(installRuntime: boolean): Promise<void> {
    this.launching = true;
    try {
      if (!this.gateway.isListening()) {
        await this.gateway.start();
      }
      if (installRuntime) {
        this.setState('installing', '正在安装运行时，首次启动需要一两分钟');
        // 先结束上一轮应用留下的两个进程，再替换运行时文件；它们还占着中枢服务和 Agent 的端口
        this.process.stopStale(this.filesDir);
        this.hubCore.stopStale(this.filesDir);
        if (this.resMgr === undefined) {
          throw new Error('应用资源尚未就绪');
        }
        await ensureRuntime(this.resMgr, this.filesDir);
      }
      await this.startServices();
      this.retryDelayMs = FIRST_RETRY_DELAY_MS;
      this.setState('ready', '');
      this.startSupervisor();
    } catch (e) {
      this.setState('failed', (e as Error).message);
      hilog.error(DOMAIN, TAG, `启动失败：${(e as Error).message}`);
    } finally {
      this.starting = undefined;
      this.launching = false;
    }
  }

  /** 启动中枢服务，等它就绪后再启动 Agent；仍在运行的那个进程不重启 */
  private async startServices(): Promise<void> {
    this.startedAt = Date.now();
    if (!this.hubCore.isAlive()) {
      // Agent 需要重新连接中枢服务提供的工具，所以中枢服务重启时 Agent 必须跟着重启
      this.process.stop();
      this.setState('starting', '正在启动中枢服务');
      await this.hubCore.start(this.filesDir);
    }
    this.setState('starting', '正在启动 Agent');
    await this.process.start(this.filesDir);
    this.gateway.resetSession();
    if (!this.hubCore.isAlive()) {
      // 中枢服务在 Agent 启动期间退出：报错后由看护逻辑按重启规则处理，Agent 届时随中枢服务一起重启
      throw new Error('中枢服务在 Agent 启动期间退出');
    }
  }

  private startSupervisor(): void {
    if (this.supervisor >= 0) {
      return;
    }
    this.supervisor = setInterval((): void => {
      this.checkProcesses();
    }, CHECK_INTERVAL_MS);
  }

  /** 两个进程中任何一个退出，都在一段间隔之后重启，间隔逐次加长 */
  private checkProcesses(): void {
    // 正在启动，或者已经安排了重启：启动中途退出的情况由启动流程报告，这里不重复安排
    if (this.launching || this.restartTimer >= 0) {
      return;
    }
    const hubAlive: boolean = this.hubCore.isAlive();
    if (hubAlive && this.process.isAlive()) {
      return;
    }
    if (Date.now() - this.startedAt > STABLE_RUN_MS) {
      this.retryDelayMs = FIRST_RETRY_DELAY_MS;
    }
    const delay = this.retryDelayMs;
    this.retryDelayMs = Math.min(this.retryDelayMs * 2, MAX_RETRY_DELAY_MS);
    this.gateway.resetSession();
    const reason: string = hubAlive ? 'Agent 进程已退出' : '中枢服务进程已退出';
    this.setState('starting', `${reason}，${Math.round(delay / 1000)} 秒后重启`);
    this.restartTimer = setTimeout((): void => {
      this.restartTimer = -1;
      this.launch(false);
    }, delay);
  }

  private cancelRestart(): void {
    if (this.restartTimer >= 0) {
      clearTimeout(this.restartTimer);
      this.restartTimer = -1;
    }
  }

  private setState(state: HubState, detail: string): void {
    this.state = state;
    this.detail = detail;
    hilog.info(DOMAIN, TAG, `状态：${state}${detail.length > 0 ? '，' + detail : ''}`);
  }
}
