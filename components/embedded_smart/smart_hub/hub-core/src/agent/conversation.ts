// 对话入口（05 §3）：给对话请求排队，记录当前对话的成员，处理取消。
// 对话请求按提交的先后顺序处理，同一时间只进行一轮。用户发起的对话和模块发起的请求共用同一个队列。
import { LOG_KIND } from '../common/log.ts';
import type { MemberId, Recorder } from '../common/types.ts';
import { identifyMember, type Identity } from '../common/identity.ts';
import type { MemberRegistry } from '../common/members.ts';
import type { AgentClient, AgentFailure } from './agent-client.ts';

export interface MessageRequest {
  text: string; // 用户的话
  identity?: Identity; // 入口设备给出的身份信息
}

export interface MessageResponse {
  ok: boolean;
  reply?: string; // Agent 的回复
  error?: string; // ok 为 false 时的原因
}

/** 当前对话 */
export interface CurrentConversation {
  seq: number; // 对话的序号，每轮加 1
  memberId?: MemberId; // 发起这轮对话的成员。由模块发起的请求没有成员
  startedAt: number;
}

export type TurnOrigin = 'user' | 'module';

export type TurnOutcome = { ok: true; reply: string } | { ok: false; code: AgentFailure; error: string };

/** 失败时告诉入口设备的原因 */
export const FAILURE_TEXT: Record<AgentFailure, string> = {
  not_ready: 'Agent 没有就绪，请稍后再试',
  busy: 'Agent 正忙，请稍后再试',
  timeout: '处理超时',
  failed: 'Agent 服务暂时无法处理',
  cancelled: '已取消',
};

interface Turn {
  seq: number;
  text: string;
  memberId?: MemberId;
  origin: TurnOrigin;
  startedAt: number;
  resolve: (outcome: TurnOutcome) => void;
}

export interface ConversationDeps {
  client: AgentClient;
  members: MemberRegistry;
  identifyConfidence: () => number;
  log: Recorder;
  /** 一轮对话开始、识别出成员和房间之后调用 */
  onTurnStart?: (memberId: MemberId | undefined, identity: Identity | undefined) => void;
}

export class Conversation {
  readonly #deps: ConversationDeps;
  #active: { turn: Turn; controller: AbortController } | undefined;
  readonly #queue: Turn[] = [];
  #seq = 0;
  #pumping = false;

  constructor(deps: ConversationDeps) {
    this.#deps = deps;
  }

  /** 当前进行中的那一轮对话 */
  get current(): CurrentConversation | undefined {
    const turn = this.#active?.turn;
    return turn ? { seq: turn.seq, memberId: turn.memberId, startedAt: turn.startedAt } : undefined;
  }

  queueLength(): number {
    return this.#queue.length;
  }

  /** 提交一轮对话：加入对话队列，轮到它时交给 Agent。返回这一轮的结果 */
  request(text: string, memberId: MemberId | undefined, origin: TurnOrigin): Promise<TurnOutcome> {
    return new Promise<TurnOutcome>((resolve) => {
      this.#queue.push({ seq: ++this.#seq, text, memberId, origin, startedAt: Date.now(), resolve });
      void this.#pump();
    });
  }

  /** 取消正在处理的那一轮对话。排队中的请求不受影响 */
  async cancel(): Promise<boolean> {
    const active = this.#active;
    if (!active) return false;
    active.controller.abort();
    // 中枢服务自己取消了这一轮：后面收到的响应一律忽略，以取消的结果为准
    const cancelled: TurnOutcome = { ok: false, code: 'cancelled', error: FAILURE_TEXT.cancelled };
    this.#finish(active, cancelled);
    await this.#deps.client.cancelUpstream();
    return true;
  }

  async #pump(): Promise<void> {
    if (this.#pumping) return;
    this.#pumping = true;
    try {
      for (;;) {
        const turn = this.#queue.shift();
        if (!turn) return;
        // 轮到它时才写入当前对话记录，Agent 调用的工具从这里读取成员标识
        const active = { turn, controller: new AbortController() };
        this.#active = active;
        // 一轮对话超过了 agent.timeoutMs：取消这一轮
        const result = await this.#deps.client.talk(turn.text, active.controller.signal, () => this.#deps.client.cancelUpstream());
        const outcome: TurnOutcome = result.ok ? result : { ok: false, code: result.code, error: FAILURE_TEXT[result.code] };
        this.#finish(active, outcome);
      }
    } finally {
      this.#pumping = false;
    }
  }

  #finish(active: { turn: Turn; controller: AbortController }, outcome: TurnOutcome): void {
    if (this.#active !== active) return;
    this.#active = undefined;
    this.#deps.log.log(LOG_KIND.conversation, { origin: active.turn.origin, memberId: active.turn.memberId, ok: outcome.ok, code: outcome.ok ? undefined : outcome.code, durationMs: Date.now() - active.turn.startedAt });
    active.turn.resolve(outcome);
  }

  /** 入口设备提交一句话：识别成员，记下当前对话的成员，把文字交给 Agent */
  async handleMessage(request: MessageRequest): Promise<MessageResponse> {
    const memberId = identifyMember(request.identity, this.#deps.members, this.#deps.identifyConfidence());
    if (request.identity?.room) this.#deps.onTurnStart?.(memberId, request.identity);
    const outcome = await this.request(request.text, memberId, 'user');
    if (outcome.ok) return { ok: true, reply: outcome.reply };
    return { ok: false, error: outcome.error };
  }

  /** 停止：取消进行中的对话和排队中的请求 */
  stop(): void {
    const active = this.#active;
    if (active) {
      active.controller.abort();
      this.#finish(active, { ok: false, code: 'cancelled', error: '停止服务' });
    }
    for (const turn of this.#queue.splice(0)) {
      turn.resolve({ ok: false, code: 'failed', error: '停止服务' });
    }
  }
}
