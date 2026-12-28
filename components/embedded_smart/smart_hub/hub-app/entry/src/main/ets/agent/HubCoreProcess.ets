/**
 * 中枢服务进程管理：用运行时包里的 Node 启动中枢服务（hub-core）的构建产物，并确认它的本地接口开始响应。
 * 创建进程、环境变量这些公共做法见 SandboxProcess；中枢服务和 Agent 用的是同一个 Node、同一套环境变量。
 *
 * 中枢服务在本地接口开始监听之前，先把提供的工具登记到 OpenDesk 的配置里，并放好技能文件和角色说明；
 * Agent 只在启动后的头几秒连接这些工具，之后不再重试。所以必须等这里的 /health 返回就绪之后再启动 Agent。
 */
import { httpGetOk, SandboxProcess } from './SandboxProcess';

/** 中枢服务的监听地址：只监听本机回环地址 */
const HUB_CORE_HOST = '127.0.0.1';
export const HUB_CORE_PORT = 8767;
export const HUB_CORE_BASE_URL = `http://${HUB_CORE_HOST}:${HUB_CORE_PORT}`;

/** 中枢服务报告就绪的地址 */
const READY_URL = `${HUB_CORE_BASE_URL}/health`;
/** 中枢服务启动时不调用模型，电脑上不到一秒；板子较慢时留出余量 */
const READY_TIMEOUT_MS = 30000;

export class HubCoreProcess extends SandboxProcess {
  constructor() {
    super('hub-core', 'HubCore', 'hub-core.pid', 'logs/hub-core.log');
  }

  /**
   * 启动中枢服务，等它就绪后返回。启动参数共四个，见开发方案 5.1 节：
   * 数据目录、本地接口的端口、OpenDesk 的配置目录（工具登记在这里）、Agent 的工作目录（角色说明放在这里）。
   */
  async start(filesDir: string): Promise<void> {
    await this.launch(filesDir, [
      `${filesDir}/hub/hub.js`,
      '--data-dir', `${filesDir}/hub-data`,
      '--port', `${HUB_CORE_PORT}`,
      '--opendesk-config-dir', `${filesDir}/cfg`,
      '--agent-workdir', `${filesDir}/workspace`
    ], filesDir, READY_URL, READY_TIMEOUT_MS);
  }

  /** 中枢服务当前是否可响应（不论进程由谁启动） */
  isServing(): Promise<boolean> {
    return httpGetOk(READY_URL);
  }
}
