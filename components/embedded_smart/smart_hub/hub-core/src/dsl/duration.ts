// 解析时长，如 2m、30s、500ms、1.5h（07 §2.3）。

const PATTERN = /^(\d+(?:\.\d+)?)\s*(ms|s|m|h)$/;

/** 延时的上限是 5 分钟，超过时按格式错误处理 */
export const MAX_DELAY_MS = 5 * 60 * 1000;

const UNIT_MS: Record<string, number> = { ms: 1, s: 1000, m: 60 * 1000, h: 60 * 60 * 1000 };

/** 解析时长，得到毫秒数。格式不对时返回 undefined */
export function parseDuration(text: unknown): number | undefined {
  if (typeof text !== 'string') return undefined;
  const match = PATTERN.exec(text.trim());
  if (!match) return undefined;
  const value = Number(match[1]) * UNIT_MS[match[2]];
  return Number.isFinite(value) && value >= 0 ? value : undefined;
}

/** 解析延时步骤的时长：必须是 0 到 5 分钟之间 */
export function parseDelay(text: unknown): number | undefined {
  const ms = parseDuration(text);
  return ms !== undefined && ms <= MAX_DELAY_MS ? ms : undefined;
}

/** 把毫秒数写成 2m、90s 这样的写法 */
export function formatDuration(ms: number): string {
  if (ms % (60 * 1000) === 0) return `${ms / 60000}m`;
  if (ms % 1000 === 0) return `${ms / 1000}s`;
  return `${ms}ms`;
}
