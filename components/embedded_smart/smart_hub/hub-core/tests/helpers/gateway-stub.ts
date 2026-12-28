// hub-app 的 8766 接口的替身（测试计划 4.2，开发方案 5.6）：
//   POST /message：按预先设定的顺序回复；也可以返回 409、503，或者不响应；还可以在收到一句话时执行一段自定义的逻辑（模拟 Agent 调用工具）
//   POST /cancel：中止当前这一轮对话，返回 { ok: true }；正在不响应的那一轮随后返回一句占位的文字
//   GET /health：返回就绪状态
import http from 'node:http';
import { replyJson, startStub, type Stub } from './http-stub.ts';

export type Step = { status: number; body?: unknown } | { hang: true; delayMs?: number };

/** 收到一句话时执行的处理；返回 undefined 表示按 steps 回复 */
export type MessageHandler = (text: string, index: number) => Promise<Step | undefined>;

export interface GatewayStub {
  url: string;
  stub: Stub;
  /** 依次返回的回复；用完后一直返回 { ok: true, reply: '好的' } */
  steps: Step[];
  readonly messages: string[];
  cancels: number;
  /** 不响应的那一轮的响应对象，测试可以用 release() 让它返回 */
  release(reply?: string): void;
  close(): Promise<void>;
}

export async function startGateway(steps: Step[] = [], onMessage?: MessageHandler): Promise<GatewayStub> {
  const messages: string[] = [];
  const state = { cancels: 0, pending: undefined as http.ServerResponse | undefined };
  const stub = await startStub(async (request, res) => {
    if (request.method === 'GET' && request.url === '/health') {
      replyJson(res, 200, { ok: true, state: 'ready', busy: state.pending !== undefined });
      return;
    }
    if (request.url === '/cancel') {
      state.cancels += 1;
      // 中止当前这一轮对话：正在不响应的那一轮返回一句占位的文字
      if (state.pending) {
        replyJson(state.pending, 200, { ok: true, reply: '（已取消）' });
        state.pending = undefined;
      }
      replyJson(res, 200, { ok: true });
      return;
    }
    if (request.url === '/message') {
      const text = String((request.json as { text?: string } | undefined)?.text ?? '');
      messages.push(text);
      const step: Step = (await onMessage?.(text, messages.length - 1)) ?? (steps.length > 0 ? steps.shift()! : { status: 200, body: { ok: true, reply: '好的' } });
      if ('hang' in step) {
        if (step.delayMs) {
          await new Promise<void>((resolve) => setTimeout(resolve, step.delayMs));
        } else {
          state.pending = res;
          return;
        }
      }
      replyJson(res, (step as { status: number }).status, (step as { body?: unknown }).body ?? {});
      return;
    }
    replyJson(res, 404, { ok: false, error: '接口不存在' });
  });
  return {
    url: stub.url,
    stub,
    steps,
    messages,
    get cancels(): number {
      return state.cancels;
    },
    release(reply = '（已取消）'): void {
      if (state.pending) replyJson(state.pending, 200, { ok: true, reply });
      state.pending = undefined;
    },
    close: () => stub.close(),
  };
}
