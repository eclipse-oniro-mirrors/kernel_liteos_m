// 模块内部发出的 HTTP 请求（通知、行为识别、调用 Agent）共用的小工具。
// 超时用全局的定时函数实现，测试时可以推进时间；发请求的函数可以替换，测试中不需要真的使用 fetch。
import type { FetchLike } from './types.ts';

export interface HttpResult {
  ok: boolean; // HTTP 状态为 2xx 时为 true
  status: number; // 没有收到响应时为 0
  body: string;
  /** 没有收到响应时的原因 */
  reason?: 'timeout' | 'network';
}

/** 发送一个请求，在 timeoutMs 内没有收到响应时中止 */
export async function httpRequest(url: string, init: { method: string; headers?: Record<string, string>; body?: string }, timeoutMs: number, fetchImpl: FetchLike = globalThis.fetch, signal?: AbortSignal): Promise<HttpResult> {
  const controller = new AbortController();
  const timer = setTimeout(() => controller.abort(), timeoutMs);
  timer.unref?.();
  // 外部的中止信号（例如取消一轮对话）同样中止请求
  const onAbort = (): void => controller.abort();
  signal?.addEventListener('abort', onAbort, { once: true });
  if (signal?.aborted) controller.abort();
  try {
    const response = await fetchImpl(url, { method: init.method, headers: init.headers, body: init.body, signal: controller.signal });
    const body = await response.text();
    return { ok: response.ok, status: response.status, body };
  } catch (error) {
    return controller.signal.aborted ? { ok: false, status: 0, body: '', reason: 'timeout' } : { ok: false, status: 0, body: '', reason: 'network' };
  } finally {
    clearTimeout(timer);
    signal?.removeEventListener('abort', onAbort);
  }
}

/** 发送 JSON 并解析 JSON 响应；响应不是 JSON 时返回 undefined */
export async function httpJson<T = unknown>(url: string, body: unknown, timeoutMs: number, fetchImpl: FetchLike = globalThis.fetch, signal?: AbortSignal): Promise<(HttpResult & { json?: T })> {
  const result = await httpRequest(
    url,
    { method: 'POST', headers: { 'content-type': 'application/json; charset=utf-8' }, body: JSON.stringify(body) },
    timeoutMs,
    fetchImpl,
    signal,
  );
  if (!result.ok || result.body === '') return result;
  try {
    return { ...result, json: JSON.parse(result.body) as T };
  } catch {
    return result;
  }
}
