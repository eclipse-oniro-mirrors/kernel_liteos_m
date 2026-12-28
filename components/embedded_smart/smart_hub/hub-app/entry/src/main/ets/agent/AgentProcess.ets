/**
 * Agent 进程管理：启动上游 OpenDesk 自带的 HTTP 服务，并确认它开始响应。
 * 创建进程、环境变量这些公共做法见 SandboxProcess。
 */
import { httpGetOk, SandboxProcess } from './SandboxProcess';

/** 上游服务的监听地址：只监听本机回环地址，不对局域网开放 */
const AGENT_HOST = '127.0.0.1';
export const AGENT_PORT = 4096;
export const AGENT_BASE_URL = `http://${AGENT_HOST}:${AGENT_PORT}`;

/** 上游报告就绪的地址 */
const READY_URL = `${AGENT_BASE_URL}/global/health`;
/** 冷启动到可响应约十几秒，首次加载插件更慢，留足余量 */
const READY_TIMEOUT_MS = 120000;

export class AgentProcess extends SandboxProcess {
  constructor() {
    super('Agent', 'HubProcess', 'agent.pid', 'logs/agent.log');
  }

  /** 启动 Agent 进程，等它报告就绪后返回 */
  async start(filesDir: string): Promise<void> {
    await this.launch(filesDir, [
      `${filesDir}/cli/opendesk`,
      'serve',
      '--hostname', AGENT_HOST,
      '--port', `${AGENT_PORT}`,
      '--config-directory', `${filesDir}/cfg`
    ], `${filesDir}/workspace`, READY_URL, READY_TIMEOUT_MS);
  }

  /** Agent 服务当前是否可响应（不论进程由谁启动） */
  isServing(): Promise<boolean> {
    return httpGetOk(READY_URL);
  }
}
