// 显式反馈的记录（05 §10）。用户对中枢执行过的动作做出评价时，Agent 调用 recordFeedback。
// 工具调用主动服务引擎的 recordExplicitFeedback，成员标识取当前对话的成员。
import type { ProactiveModule } from '../proactive/proactive-module.ts';
import type { ToolOutcome } from './intents.ts';

export function recordFeedback(proactive: ProactiveModule, memberId: string, text: unknown, sentiment: unknown, room: unknown): ToolOutcome {
  if (typeof text !== 'string' || text.trim() === '') return { ok: false, code: 'invalid_params', message: 'text 是用户的原话' };
  if (sentiment !== 'positive' && sentiment !== 'negative') return { ok: false, code: 'invalid_params', message: 'sentiment 只能是 positive 或 negative' };
  proactive.recordExplicitFeedback(memberId, text, sentiment, typeof room === 'string' && room ? room : undefined);
  return { ok: true, message: '已记录反馈' };
}
