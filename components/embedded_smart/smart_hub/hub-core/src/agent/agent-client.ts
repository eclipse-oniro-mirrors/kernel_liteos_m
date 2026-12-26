// 调用 Agent（05 §11）：把一句话交给 hub-app 的本地接口，等待回复。
//   HTTP 409（Agent 正在处理上一条消息）、HTTP 503（Agent 还没有就绪）→ 2 秒后重试
//   超过 agent.timeoutMs 还没有收到回复 → 调用 hub-app 的 /cancel，结果为 timeout
//   其他失败 → failed
//   重试的累计等待时间达到 agent.timeoutMs 时不再重试：409 的结果为 busy，503 的结果为 not_ready
import type { FetchLike } from '../common/types.ts';
import type { HubConfig } from '../common/config.ts';
import { httpJson, httpRequest } from '../common/http-client.ts';

export type AgentFailure = 'not_ready' | 'busy' | 'timeout' | 'failed' | 'cancelled';

export type TurnResult = { ok: true; reply: string } | { ok: false; code: AgentFailure };

/** 两次重试之间的间隔 */
export const RETRY_INTERVAL_MS = 2000;

function cancelUrl(messageUrl: string): string {
  try {
    const url = new URL(messageUrl);
    url.pathname = url.pathname.replace(/\/message\/?$/, '/cancel');
    return url.toString();
  } catch {
    return messageUrl.replace(/\/message\/?$/, '/cancel');
  }
}

export class AgentClient {
  readonly #config: HubConfig;
  readonly #fetch: FetchLike;

  constructor(config: HubConfig, fetchImpl: FetchLike = globalThis.fetch) {
    this.#config = config;
    this.#fetch = fetchImpl;
  }

  /** 请求 hub-app 中止当前这一轮对话 */
  async cancelUpstream(): Promise<boolean> {
    const result = await httpRequest(cancelUrl(this.#config.agent.url), { method: 'POST', headers: { 'content-type': 'application/json; charset=utf-8' }, body: '{}' }, 5000, this.#fetch);
    return result.ok;
  }

  /**
   * 把一句话交给 Agent，等待回复。
   * signal 是本轮对话的中止信号：中枢服务自己取消这一轮时，后面收到的响应一律忽略，以取消的结果为准。
   * onTimeout 在等待时间用完时调用，由调用方取消上游的这一轮。
   */
  async talk(text: string, signal: AbortSignal, onTimeout: () => void): Promise<TurnResult> {
    const startedAt = Date.now();
    const timeoutMs = this.#config.agent.timeoutMs;
    let lastStatus: number | undefined;
    for (;;) {
      if (signal.aborted) return { ok: false, code: 'cancelled' };
      const remaining = timeoutMs - (Date.now() - startedAt);
      if (remaining <= 0) {
        // 直到等待时间用完，Agent 都在处理别的对话或没有就绪
        if (lastStatus === 409) return { ok: false, code: 'busy' };
        if (lastStatus === 503) return { ok: false, code: 'not_ready' };
        return { ok: false, code: 'timeout' };
      }
      const response = await httpJson<{ ok?: boolean; reply?: string; error?: string }>(this.#config.agent.url, { text }, remaining, this.#fetch, signal);
      if (signal.aborted) return { ok: false, code: 'cancelled' };
      if (response.reason === 'timeout') {
        await onTimeout();
        return { ok: false, code: 'timeout' };
      }
      if (response.reason === 'network') return { ok: false, code: 'failed' };
      lastStatus = response.status;
      if (response.status === 409 || response.status === 503) {
        // 2 秒后重试；等待时间不够再等 2 秒时不再重试
        if (remaining <= RETRY_INTERVAL_MS) return { ok: false, code: response.status === 409 ? 'busy' : 'not_ready' };
        await sleep(RETRY_INTERVAL_MS, signal);
        continue;
      }
      if (response.ok && response.json?.ok === true && typeof response.json.reply === 'string') return { ok: true, reply: response.json.reply };
      return { ok: false, code: 'failed' };
    }
  }
}

function sleep(ms: number, signal: AbortSignal): Promise<void> {
  return new Promise((resolve) => {
    if (signal.aborted) {
      resolve();
      return;
    }
    const done = (): void => {
      clearTimeout(timer);
      signal.removeEventListener('abort', done);
      resolve();
    };
    const timer = setTimeout(done, ms);
    signal.addEventListener('abort', done, { once: true });
  });
}
