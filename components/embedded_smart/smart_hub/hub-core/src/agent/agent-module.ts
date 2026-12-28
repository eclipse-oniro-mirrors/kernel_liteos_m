// Agent 接入的模块入口（05 §1）：装配 MCP 服务、对话入口、调用 Agent 的客户端，启动时在 OpenDesk 一侧登记和放置文件。
import type { ExecutionReceipt, FetchLike, Recorder } from '../common/types.ts';
import { IdGenerator } from '../common/ids.ts';
import type { HubConfig } from '../common/config.ts';
import type { Logger } from '../common/log.ts';
import type { MemberRegistry } from '../common/members.ts';
import type { Notifier } from '../common/notify.ts';
import type { DeviceModule } from '../device/device-module.ts';
import type { DslModule } from '../dsl/dsl-module.ts';
import type { GateModule } from '../gate/gate-module.ts';
import type { ProactiveModule } from '../proactive/proactive-module.ts';
import { AgentClient } from './agent-client.ts';
import { placeAgentFiles, registerMcpServer } from './agent-config.ts';
import { Conversation, type MessageRequest, type MessageResponse } from './conversation.ts';
import { recordFeedback } from './feedback.ts';
import { ActionResultStore } from './intents.ts';
import { McpEndpoint } from './mcp-server.ts';
import { SceneAuthor } from './scene-author.ts';
import { ToolHost, type ToolContext } from './tools.ts';

export interface AgentModuleOptions {
  config: HubConfig;
  logger: Logger;
  members: MemberRegistry;
  device: DeviceModule;
  proactive: ProactiveModule;
  dsl: DslModule;
  gate: GateModule;
  notifier: Notifier;
  port: number;
  ids: IdGenerator;
  fetchImpl?: FetchLike;
}

interface Waiter {
  resolve: (receipt: ExecutionReceipt) => void;
  timer: NodeJS.Timeout;
}

/** 解析入口设备提交的请求体：必须是一个对象，并且带有非空的文字 */
export function parseMessageBody(raw: unknown): { ok: true; request: MessageRequest } | { ok: false } {
  if (typeof raw !== 'object' || raw === null || Array.isArray(raw)) return { ok: false };
  const body = raw as Record<string, unknown>;
  if (typeof body.text !== 'string' || body.text.trim() === '') return { ok: false };
  const identity = body.identity;
  const request: MessageRequest = { text: body.text };
  if (typeof identity === 'object' && identity !== null && !Array.isArray(identity)) {
    const source = (identity as Record<string, unknown>).source;
    if (source === 'voice' || source === 'app' || source === 'panel') {
      // 入口设备给出的身份信息；取值不对的项按没有给出处理
      const record = identity as Record<string, unknown>;
      request.identity = {
        source,
        ...(typeof record.voiceprint === 'string' ? { voiceprint: record.voiceprint } : {}),
        ...(typeof record.confidence === 'number' ? { confidence: record.confidence } : {}),
        ...(typeof record.appAccount === 'string' ? { appAccount: record.appAccount } : {}),
        ...(typeof record.memberId === 'string' ? { memberId: record.memberId } : {}),
        ...(typeof record.room === 'string' && record.room ? { room: record.room } : {}),
      };
    }
  }
  return { ok: true, request };
}

export class AgentModule {
  readonly log: Recorder;
  readonly results: ActionResultStore;
  readonly client: AgentClient;
  readonly conversation: Conversation;
  readonly sceneAuthor: SceneAuthor;
  readonly tools: ToolHost;
  readonly mcp: McpEndpoint;
  readonly #options: AgentModuleOptions;
  readonly #waiters = new Map<string, Waiter>();

  constructor(options: AgentModuleOptions) {
    this.#options = options;
    this.log = options.logger.scoped('agent');
    this.results = new ActionResultStore();
    this.client = new AgentClient(options.config, options.fetchImpl);
    this.conversation = new Conversation({
      client: this.client,
      members: options.members,
      identifyConfidence: () => options.config.identifyConfidence,
      log: this.log,
      // 入口带有房间时，写入这位成员在这个房间的位置
      onTurnStart: (memberId, identity) => {
        if (memberId && identity?.room) options.proactive.setMemberRoom(memberId, identity.room);
      },
    });
    this.sceneAuthor = new SceneAuthor({ dsl: options.dsl });
    this.tools = new ToolHost({
      device: options.device,
      proactive: options.proactive,
      dsl: options.dsl,
      gate: options.gate,
      notifier: options.notifier,
      logger: options.logger,
      sceneAuthor: this.sceneAuthor,
      results: this.results,
      ids: options.ids,
      config: options.config,
      recordFeedback,
      waitForReceipt: (requestId, ms) => this.waitForReceipt(requestId, ms),
    });
    this.mcp = new McpEndpoint({
      host: this.tools,
      log: this.log,
      ids: options.ids,
      // 有一轮对话正在进行时取这轮对话的成员，没有进行中的对话时为 guest
      context: (): ToolContext => ({ memberId: this.conversation.current?.memberId ?? 'guest' }),
    });
  }

  /**
   * 登记 MCP 服务器，放置技能文件和角色说明。
   * 这几件事必须在本地接口开始监听之前完成。MCP 服务（McpEndpoint）没有单独的启动步骤，由本地接口把 /mcp 转给它。
   */
  async start(configDir: string | undefined, workdir: string | undefined, agentFilesDir: string): Promise<void> {
    if (configDir) {
      const result = registerMcpServer(configDir, this.#options.port, this.log);
      if (!result.ok) this.log.error('在 OpenDesk 配置中登记 MCP 服务器失败，下一次启动时重新登记', { code: result.code, file: result.file });
    }
    placeAgentFiles({ sourceDir: agentFilesDir, configDir, workdir }, this.log);
  }

  async stop(): Promise<void> {
    this.conversation.stop();
    await this.mcp.stop();
    for (const waiter of this.#waiters.values()) clearTimeout(waiter.timer);
    this.#waiters.clear();
  }

  /** 当前对话的成员；没有进行中的对话时为 guest */
  currentMemberId(): string {
    return this.conversation.current?.memberId ?? 'guest';
  }

  /** 入口设备提交一句话 */
  handleMessage(raw: unknown): Promise<MessageResponse> {
    const parsed = parseMessageBody(raw);
    if (!parsed.ok) return Promise.resolve({ ok: false, error: '请求中没有文字' });
    return this.conversation.handleMessage(parsed.request);
  }

  /** 取消正在处理的那一轮对话 */
  cancel(): Promise<boolean> {
    return this.conversation.cancel();
  }

  /** 执行回执到达：保存结果，并通知正在等待它的工具调用 */
  handleReceipt(receipt: ExecutionReceipt): void {
    this.results.complete(receipt);
    const waiter = this.#waiters.get(receipt.requestId);
    if (waiter) {
      clearTimeout(waiter.timer);
      this.#waiters.delete(receipt.requestId);
      waiter.resolve(receipt);
    }
  }

  /** 等待某个请求的执行回执，最多等待 ms 毫秒 */
  waitForReceipt(requestId: string, ms: number): Promise<ExecutionReceipt | undefined> {
    return new Promise((resolve) => {
      const waiter: Waiter = {
        resolve: (receipt) => resolve(receipt),
        timer: setTimeout(() => {
          this.#waiters.delete(requestId);
          resolve(undefined);
        }, ms),
      };
      waiter.timer.unref?.();
      this.#waiters.set(requestId, waiter);
    });
  }
}
