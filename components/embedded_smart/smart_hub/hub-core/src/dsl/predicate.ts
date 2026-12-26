// 解析和判断信号谓词（07 §2.3）。
//
// 信号谓词有两种写法：
//   只写信号名，如 pm25.high。信号的值为 true 时满足。
//   信号名 比较符 值，如 room.kitchen.presence == 有人。比较符有 ==、!=、>、>=、<、<=。
import type { PropertyValue, SignalEntry } from '../common/types.ts';
import type { PredicateValue } from './schema.ts';

export type CompareOp = '==' | '!=' | '>' | '>=' | '<' | '<=';

const OPERATOR_PATTERN = /^(.*?)\s*(==|!=|>=|<=|>|<)\s*(.*)$/;

export interface Predicate {
  key: string; // 信号名
  op: CompareOp; // 只写信号名时为 ==
  value: PredicateValue; // 只写信号名时为 true
}

export type PredicateParse = { ok: true; predicate: Predicate } | { ok: false; message: string };

/** 把比较符后面的值读成布尔值、数值或字符串 */
export function parsePredicateValue(text: string): PropertyValue {
  const trimmed = text.trim();
  if (/^".*"$/.test(trimmed) || /^'.*'$/.test(trimmed)) return trimmed.slice(1, -1);
  if (trimmed === 'true') return true;
  if (trimmed === 'false') return false;
  if (/^-?\d+(?:\.\d+)?$/.test(trimmed)) return Number(trimmed);
  return trimmed;
}

/** 解析一个信号谓词 */
export function parsePredicate(raw: unknown): PredicateParse {
  if (typeof raw !== 'string' || raw.trim() === '') return { ok: false, message: '谓词必须是一个非空的字符串' };
  const text = raw.trim();
  const match = OPERATOR_PATTERN.exec(text);
  if (match) {
    const key = match[1].trim();
    if (key === '') return { ok: false, message: `谓词缺少信号名：${text}` };
    const valueText = match[3].trim();
    return { ok: true, predicate: { key, op: match[2] as CompareOp, value: parsePredicateValue(valueText) } };
  }
  if (/[=!<>]/.test(text)) return { ok: false, message: `谓词的比较符不合法：${text}` };
  return { ok: true, predicate: { key: text, op: '==', value: true } };
}

function asNumber(value: PropertyValue): number | undefined {
  if (typeof value === 'number') return value;
  if (typeof value === 'string' && /^-?\d+(?:\.\d+)?$/.test(value)) return Number(value);
  return undefined;
}

/** 宽松的相等：类型相同直接比较；布尔值与 "true"/"false" 互相等同；数值与数值形式的字符串互相等同 */
export function looseEquals(actual: PropertyValue, expected: PropertyValue): boolean {
  if (actual === expected) return true;
  if (typeof actual === 'boolean' || typeof expected === 'boolean') {
    return String(actual) === String(expected);
  }
  const left = asNumber(actual);
  const right = asNumber(expected);
  return left !== undefined && right !== undefined && left === right;
}

/** 按谓词判断一个信号的值是否满足。信号不存在时返回 false */
export function predicateSatisfied(predicate: Predicate, entry: SignalEntry | undefined): boolean {
  if (!entry) return false;
  const actual = entry.value;
  switch (predicate.op) {
    case '==':
      return looseEquals(actual, predicate.value);
    case '!=':
      return !looseEquals(actual, predicate.value);
  }
  const left = asNumber(actual);
  const right = asNumber(predicate.value);
  if (left === undefined || right === undefined) return false;
  switch (predicate.op) {
    case '>':
      return left > right;
    case '>=':
      return left >= right;
    case '<':
      return left < right;
    case '<=':
      return left <= right;
  }
  return false;
}

/** 两个谓词是否相同（用于蕴含剔除） */
export function samePredicate(a: Predicate, b: Predicate): boolean {
  return a.key === b.key && a.op === b.op && String(a.value) === String(b.value);
}

export function formatPredicate(predicate: Predicate): string {
  return predicate.op === '==' && predicate.value === true ? predicate.key : `${predicate.key} ${predicate.op} ${String(predicate.value)}`;
}
