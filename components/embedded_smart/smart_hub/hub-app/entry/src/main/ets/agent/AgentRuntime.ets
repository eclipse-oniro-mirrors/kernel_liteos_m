/**
 * Agent 运行时的安装：把安装包里携带的运行时解压到应用沙箱。
 *
 * 运行时（Node、glibc、上游 OpenDesk 及其依赖、中枢服务）与配置分开存放：
 *   rt/  cli/  node_modules/  plugins/  hub/   来自安装包，版本变化时整体替换
 *     hub/ 中是中枢服务的构建产物：hub.js、package.json、agent-files/、defaults/
 *   cfg/setting.json                    模型地址与密钥，首次启动生成，之后不随运行时升级而改变
 *   hub-data/                           中枢服务的数据（设备状态、场景库、日志等），与运行时版本无关
 */
import { fileIo } from '@kit.CoreFileKit';
import { zlib } from '@kit.BasicServicesKit';
import { resourceManager } from '@kit.LocalizationKit';
import { util } from '@kit.ArkTS';
import { hilog } from '@kit.PerformanceAnalysisKit';
import { chmodPath } from 'libhub_process.so';
import { ensureDir, readTextIfPresent, removeTree, writeBytes, writeText } from './SandboxFiles';

const TAG = 'HubRuntime';
const DOMAIN = 0x1201;

/** 安装包内携带的资源（位于 rawfile 目录） */
const RAW_RUNTIME_ZIP = 'agent-runtime.zip';
const RAW_RUNTIME_VERSION = 'agent-runtime.version';
const RAW_DEFAULT_SETTING = 'default-setting.json';
const RAW_SYSCALL_SHIM = 'libsyscall_shim.so';

/** 应用沙箱根目录下的文件与目录 */
const INSTALLED_VERSION_FILE = '.runtime-version';
const SETTING_FILE = 'cfg/setting.json';
const SYSCALL_SHIM_FILE = 'rt/libsyscall_shim.so';
/** 运行时压缩包解压出的顶层目录；运行时版本变化时先整体删除再重新解压 */
const RUNTIME_DIRS: string[] = ['rt', 'cli', 'node_modules', 'plugins', 'hub'];
/** 运行期间需要的工作目录，与运行时版本无关 */
const WORK_DIRS: string[] = ['cfg', 'tmp', 'logs', 'cache', 'workspace', 'hub-data'];

/** 压缩包分块写入磁盘，避免整包占用一块连续内存 */
const WRITE_CHUNK_BYTES = 16 * 1024 * 1024;

async function readRawText(resMgr: resourceManager.ResourceManager, name: string): Promise<string> {
  const data: Uint8Array = await resMgr.getRawFileContent(name);
  return new util.TextDecoder('utf-8').decodeToString(data);
}

/** 把 rawfile 中的运行时压缩包写到沙箱并解压到沙箱根目录 */
async function extractRuntime(resMgr: resourceManager.ResourceManager, filesDir: string): Promise<void> {
  const zipPath = `${filesDir}/${RAW_RUNTIME_ZIP}`;
  const data: Uint8Array = await resMgr.getRawFileContent(RAW_RUNTIME_ZIP);
  const file = fileIo.openSync(zipPath,
    fileIo.OpenMode.CREATE | fileIo.OpenMode.READ_WRITE | fileIo.OpenMode.TRUNC);
  try {
    let offset = 0;
    while (offset < data.byteLength) {
      const end = Math.min(offset + WRITE_CHUNK_BYTES, data.byteLength);
      const chunk = data.buffer.slice(data.byteOffset + offset, data.byteOffset + end) as ArrayBuffer;
      const written = fileIo.writeSync(file.fd, chunk);
      if (written <= 0) {
        throw new Error('写入运行时压缩包失败');
      }
      offset += written;
    }
  } finally {
    fileIo.closeSync(file);
  }
  await zlib.decompressFile(zipPath, filesDir);
  fileIo.unlinkSync(zipPath);
}

/** 解压后的文件没有可执行位，运行时目录下的文件统一补上 */
function makeExecutableTree(dir: string): void {
  const names: string[] = fileIo.listFileSync(dir);
  for (const name of names) {
    const full = `${dir}/${name}`;
    if (fileIo.statSync(full).isDirectory()) {
      makeExecutableTree(full);
    } else {
      chmodPath(full, 0o755);
    }
  }
}

/**
 * 安装系统调用垫片（随应用一起发布，与运行时版本无关，所以每次启动都重新写入）。
 * 应用进程受系统的系统调用允许名单约束，Node 启动时会探测一个名单之外的调用（io_uring），
 * 垫片让这次探测得到"不支持"的结果，Node 就会改用常规方式工作。
 */
async function installSyscallShim(resMgr: resourceManager.ResourceManager, filesDir: string): Promise<void> {
  const data: Uint8Array = await resMgr.getRawFileContent(RAW_SYSCALL_SHIM);
  const target = `${filesDir}/${SYSCALL_SHIM_FILE}`;
  writeBytes(target, data);
  chmodPath(target, 0o644);
}

/**
 * 确认运行时已安装且版本与安装包一致，否则重新安装。
 * 版本标识在全部文件写完后才记录，中途被打断时下次启动会重新安装。
 */
export async function ensureRuntime(resMgr: resourceManager.ResourceManager, filesDir: string): Promise<void> {
  for (const dir of WORK_DIRS) {
    ensureDir(`${filesDir}/${dir}`);
  }
  const expected: string = (await readRawText(resMgr, RAW_RUNTIME_VERSION)).trim();
  const installed: string = readTextIfPresent(`${filesDir}/${INSTALLED_VERSION_FILE}`).trim();
  if (expected.length > 0 && installed === expected && fileIo.accessSync(`${filesDir}/rt/node`)) {
    await installSyscallShim(resMgr, filesDir);
    return;
  }

  const startedAt = Date.now();
  hilog.info(DOMAIN, TAG, `开始安装运行时，版本 ${expected.slice(0, 16)}，原有版本 ${installed.slice(0, 16)}`);
  // 已有的模型配置先读出来，重新解压后再放回去
  const setting: string = readTextIfPresent(`${filesDir}/${SETTING_FILE}`);
  for (const dir of RUNTIME_DIRS) {
    await removeTree(`${filesDir}/${dir}`);
  }
  await extractRuntime(resMgr, filesDir);
  makeExecutableTree(`${filesDir}/rt`);
  chmodPath(`${filesDir}/cli/opendesk`, 0o755);
  await installSyscallShim(resMgr, filesDir);

  if (setting.length > 0) {
    writeText(`${filesDir}/${SETTING_FILE}`, setting);
  } else if (!fileIo.accessSync(`${filesDir}/${SETTING_FILE}`)) {
    writeText(`${filesDir}/${SETTING_FILE}`, await readRawText(resMgr, RAW_DEFAULT_SETTING));
  }
  writeText(`${filesDir}/${INSTALLED_VERSION_FILE}`, expected);
  hilog.info(DOMAIN, TAG, `运行时安装完成，用时 ${(Date.now() - startedAt) / 1000} 秒`);
}
