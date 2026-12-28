// 通知发送（02 §9）。voice 向 voice.url 发送 HTTP POST，请求体为 { text }；push 向 push.url 发送同样的请求。
// 地址没有配置、发送失败或超时（3 秒）时，通知丢弃，写入一条 notify_failed 日志，返回 { ok: false }。通知不影响调用方的其他处理。
import type { FetchLike, NotifyLevel, Recorder } from './types.ts';
import { LOG_KIND } from './log.ts';
import type { HubConfig } from './config.ts';
import { httpJson } from './http-client.ts';

export type NotifyChannel = 'tts' | 'app'; // 语音播报、手机 App 提示

export interface Notification {
  text: string;
  channel: NotifyChannel;
}

export type NotifyResult = { ok: true } | { ok: false; code: 'not_configured' | 'http_error' | 'timeout' | 'failed' };

export const NOTIFY_TIMEOUT_MS = 3000;

export class Notifier {
  readonly #config: HubConfig;
  readonly #log: Recorder;
  readonly #fetch: FetchLike;

  constructor(config: HubConfig, log: Recorder, fetchImpl: FetchLike = globalThis.fetch) {
    this.#config = config;
    this.#log = log;
    this.#fetch = fetchImpl;
  }

  async send(notification: Notification): Promise<{ ok: boolean }> {
    const url = notification.channel === 'tts' ? this.#config.voice.url : this.#config.push.url;
    let result: NotifyResult;
    if (!url) {
      result = { ok: false, code: 'not_configured' };
    } else {
      const response = await httpJson(url, { text: notification.text }, NOTIFY_TIMEOUT_MS, this.#fetch);
      if (response.ok) return { ok: true };
      result = { ok: false, code: response.reason === 'timeout' ? 'timeout' : response.reason === 'network' ? 'failed' : 'http_error' };
    }
    this.#log.log(LOG_KIND.notifyFailed, { text: notification.text, channel: notification.channel, reason: result.code });
    return { ok: false };
  }

  /** 按告知方式发送：push 经 app 渠道，voice 经 tts 渠道；none 和 passive 不发送 */
  sendByLevel(level: NotifyLevel, text: string): Promise<{ ok: boolean }> {
    if (level === 'push') return this.send({ text, channel: 'app' });
    if (level === 'voice') return this.send({ text, channel: 'tts' });
    return Promise.resolve({ ok: true });
  }
}
