// 场景 DSL 和规则信号的结构（07 §2）：把 YAML 解析出来的内容检查并整理成有类型的数据。
// 这里只检查格式；设备、功能点、信号是否存在，由 compiler.ts 检查。
import { parse as parseYaml } from 'yaml';
import type { NotifyLevel, PropertyValue, Urgency } from '../common/types.ts';
import type { CompileError } from '../common/types.ts';
import { parseDelay, parseDuration } from './duration.ts';
import { parsePredicate, type Predicate } from './predicate.ts';

/** 场景 DSL 文本的大小上限和步骤数量的上限（开发方案 8） */
export const MAX_DSL_BYTES = 64 * 1024;
export const MAX_STEPS = 100;

export type PredicateValue = PropertyValue;

export interface ActionStep {
  target: string; // device.<设备标识> 或 group.<组标识>
  set: Record<string, PropertyValue>; // 功能点名和要设置的值
  on_fail: 'continue' | 'abort'; // continue（缺省）：记下失败的设备，继续执行；abort：不再执行后面的步骤
}

export interface ParallelStep {
  parallel: ActionStep[]; // 组内的各个动作同时开始
  when?: Predicate;
  on_fail: 'continue' | 'abort';
}

export interface DelayStep {
  delay: string; // 原来的写法，如 3m
  delayMs: number;
  when?: Predicate;
}

export type Step = { kind: 'action'; index: number; action: ActionStep; when?: Predicate } | { kind: 'parallel'; index: number; actions: ActionStep[]; on_fail: 'continue' | 'abort'; when?: Predicate } | { kind: 'delay'; index: number; delayMs: number; when?: Predicate };

export interface SceneTrigger {
  intents?: string[]; // 用户说出其中一句话时执行
  schedule?: string[]; // 每天到达这些时刻时执行
  segment?: string; // 进入或退出这个分段时执行
  phase?: 'enter' | 'exit'; // 缺省为 enter
}

export interface SceneDoc {
  id: string;
  name: string;
  urgency: Urgency;
  notify: NotifyLevel;
  trigger: SceneTrigger;
  gate: Predicate[]; // 执行前必须全部满足
  steps: Step[];
}

/** 规则信号的定义（07 §2.5） */
export interface RuleDef {
  key: string; // 信号名
  name: string;
  all: Predicate[]; // 全部满足时，这个信号的值为 true
  hold: string; // 条件需要保持的时长，原来的写法；缺省为 0
  holdMs: number;
}

export type ParseResult<T> = { ok: true; doc: T } | { ok: false; errors: CompileError[] };

const ID_PATTERN = /^rule\.[a-z0-9_]+\.[a-z0-9_]+$/;
const RULE_KEY_PATTERN = /^[a-z][a-z0-9_]*(\.[a-z0-9_]+)*$/;
const TIME_PATTERN = /^([01]\d|2[0-3]):[0-5]\d$/;
const URGENCIES: Urgency[] = ['safety', 'comfort', 'convenience'];
const NOTIFY_LEVELS: NotifyLevel[] = ['none', 'passive', 'push', 'voice'];

function isPlainObject(value: unknown): value is Record<string, unknown> {
  return typeof value === 'object' && value !== null && !Array.isArray(value);
}

export function isPropertyValue(value: unknown): value is PropertyValue {
  const type = typeof value;
  return (type === 'boolean' || type === 'string' || (type === 'number' && Number.isFinite(value))) && value !== null;
}

/** 解析 YAML 文本。解析失败或结果不是对象时返回 bad_yaml */
export function parseYamlObject(text: string, what: string): { ok: true; raw: Record<string, unknown> } | { ok: false; errors: CompileError[] } {
  if (Buffer.byteLength(text, 'utf8') > MAX_DSL_BYTES) {
    return { ok: false, errors: [{ code: 'bad_yaml', field: '', message: `${what}的文本超过 ${MAX_DSL_BYTES / 1024} KB` }] };
  }
  let raw: unknown;
  try {
    raw = parseYaml(text);
  } catch (error) {
    return { ok: false, errors: [{ code: 'bad_yaml', field: '', message: `无法解析为 YAML：${(error as Error).message}` }] };
  }
  if (!isPlainObject(raw)) {
    return { ok: false, errors: [{ code: 'bad_yaml', field: '', message: `${what}的内容必须是一个对象` }] };
  }
  return { ok: true, raw };
}

function parseStringList(value: unknown, field: string, errors: CompileError[], check?: (item: string) => boolean): string[] | undefined {
  if (!Array.isArray(value) || value.length === 0 || !value.every((item) => typeof item === 'string' && item.trim() !== '' && (!check || check(item)))) {
    errors.push({ code: 'bad_trigger', field, message: `${field} 必须是非空的字符串列表` });
    return undefined;
  }
  return (value as string[]).map((item) => item.trim());
}

function parseOnFail(value: unknown, field: string, errors: CompileError[]): 'continue' | 'abort' {
  if (value === undefined) return 'continue';
  if (value === 'continue' || value === 'abort') return value;
  errors.push({ code: 'bad_step', field, message: `${field} 只能是 continue 或 abort` });
  return 'continue';
}

function parseWhen(value: unknown, field: string, errors: CompileError[]): Predicate | undefined {
  if (value === undefined) return undefined;
  const parsed = parsePredicate(value);
  if (!parsed.ok) {
    errors.push({ code: 'bad_predicate', field, message: parsed.message });
    return undefined;
  }
  return parsed.predicate;
}

/** 解析一个动作：target 和 set，可以带 on_fail */
function parseAction(raw: unknown, field: string, errors: CompileError[]): ActionStep | undefined {
  if (!isPlainObject(raw)) {
    errors.push({ code: 'bad_step', field, message: '动作必须是一个对象' });
    return undefined;
  }
  let ok = true;
  if (typeof raw.target !== 'string' || raw.target.trim() === '') {
    errors.push({ code: 'bad_step', field: `${field}.target`, message: '动作缺少 target' });
    ok = false;
  }
  const set: Record<string, PropertyValue> = {};
  if (!isPlainObject(raw.set) || Object.keys(raw.set).length === 0) {
    errors.push({ code: 'bad_step', field: `${field}.set`, message: '动作的 set 必须是非空的对象' });
    ok = false;
  } else {
    for (const [point, value] of Object.entries(raw.set)) {
      if (isPropertyValue(value)) set[point] = value;
      else {
        errors.push({ code: 'bad_step', field: `${field}.set.${point}`, message: '设置值必须是布尔值、数值或字符串' });
        ok = false;
      }
    }
  }
  const on_fail = parseOnFail(raw.on_fail, `${field}.on_fail`, errors);
  if (!ok) return undefined;
  return { target: (raw.target as string).trim(), set, on_fail };
}

function parseStep(raw: unknown, index: number, errors: CompileError[]): Step | undefined {
  const field = `steps[${index}]`;
  if (!isPlainObject(raw)) {
    errors.push({ code: 'bad_step', field, message: '每一步都必须是动作、并行组或延时之一' });
    return undefined;
  }
  const when = parseWhen(raw.when, `${field}.when`, errors);
  if (raw.delay !== undefined) {
    const delayMs = parseDelay(raw.delay);
    if (delayMs === undefined) {
      errors.push({ code: 'bad_step', field: `${field}.delay`, message: '延时的格式不对，或者超过了 5 分钟' });
      return undefined;
    }
    const step: Step = { kind: 'delay', index, delayMs };
    if (when) step.when = when;
    return step;
  }
  if (raw.parallel !== undefined) {
    if (!Array.isArray(raw.parallel) || raw.parallel.length === 0) {
      errors.push({ code: 'bad_step', field: `${field}.parallel`, message: 'parallel 必须是非空的动作列表' });
      return undefined;
    }
    const actions: ActionStep[] = [];
    raw.parallel.forEach((item, actionIndex) => {
      const action = parseAction(item, `${field}.parallel[${actionIndex}]`, errors);
      if (action) actions.push(action);
    });
    const on_fail = parseOnFail(raw.on_fail, `${field}.on_fail`, errors);
    if (errors.some((error) => error.field.startsWith(`${field}.parallel`) || error.field === `${field}.when`)) return undefined;
    const step: Step = { kind: 'parallel', index, actions, on_fail };
    if (when) step.when = when;
    return step;
  }
  if (raw.target !== undefined) {
    const action = parseAction(raw, field, errors);
    if (!action) return undefined;
    const step: Step = { kind: 'action', index, action };
    if (when) step.when = when;
    return step;
  }
  errors.push({ code: 'bad_step', field, message: '每一步都必须是动作（target 和 set）、并行组（parallel）或延时（delay）之一' });
  return undefined;
}

/** 把场景 DSL 解析结果整理成 SceneDoc，并做格式检查（07 §4 的第一项） */
export function parseSceneDocument(text: string): ParseResult<SceneDoc> {
  const parsed = parseYamlObject(text, '场景');
  if (!parsed.ok) return parsed;
  const raw = parsed.raw;
  const errors: CompileError[] = [];

  const id = raw.id;
  if (typeof id !== 'string' || !ID_PATTERN.test(id)) {
    errors.push({ code: 'bad_id', field: 'id', message: 'id 必须写成 rule.<区域>.<名>，区域和名只用小写字母、数字和下划线' });
  }
  const name = raw.name;
  if (typeof name !== 'string' || name.trim() === '') {
    errors.push({ code: 'bad_name', field: 'name', message: '缺少名称 name' });
  }
  let urgency: Urgency = 'convenience';
  if (raw.urgency !== undefined) {
    if (URGENCIES.includes(raw.urgency as Urgency)) urgency = raw.urgency as Urgency;
    else errors.push({ code: 'bad_value', field: 'urgency', message: 'urgency 只能是 safety、comfort 或 convenience' });
  }
  let notify: NotifyLevel = 'passive';
  if (raw.notify !== undefined) {
    if (NOTIFY_LEVELS.includes(raw.notify as NotifyLevel)) notify = raw.notify as NotifyLevel;
    else errors.push({ code: 'bad_value', field: 'notify', message: 'notify 只能是 none、passive、push 或 voice' });
  }

  // trigger：至少写了一种触发方式
  let trigger: SceneTrigger = {};
  const rawTrigger = raw.trigger;
  if (!isPlainObject(rawTrigger)) {
    errors.push({ code: 'bad_trigger', field: 'trigger', message: '缺少触发方式 trigger' });
  } else {
    const before = errors.length;
    let count = 0;
    if (rawTrigger.intents !== undefined) {
      const intents = parseStringList(rawTrigger.intents, 'trigger.intents', errors);
      if (intents) {
        trigger.intents = intents;
        count += 1;
      }
    }
    if (rawTrigger.schedule !== undefined) {
      const schedule = parseStringList(rawTrigger.schedule, 'trigger.schedule', errors, (item) => TIME_PATTERN.test(item));
      if (schedule) {
        trigger.schedule = schedule;
        count += 1;
      }
    }
    if (rawTrigger.segment !== undefined) {
      if (typeof rawTrigger.segment === 'string' && RULE_KEY_PATTERN.test(rawTrigger.segment.trim())) {
        trigger.segment = rawTrigger.segment.trim();
        count += 1;
      } else {
        errors.push({ code: 'bad_trigger', field: 'trigger.segment', message: 'segment 必须是规则信号的名字' });
      }
    }
    if (rawTrigger.phase !== undefined) {
      if (rawTrigger.phase === 'enter' || rawTrigger.phase === 'exit') trigger.phase = rawTrigger.phase;
      else errors.push({ code: 'bad_trigger', field: 'trigger.phase', message: 'phase 只能是 enter 或 exit' });
    }
    if (count === 0 && errors.length === before) {
      errors.push({ code: 'bad_trigger', field: 'trigger', message: '触发方式至少要写 intents、schedule、segment 中的一种' });
    }
  }

  // gate：信号谓词的列表
  const gate: Predicate[] = [];
  if (raw.gate !== undefined) {
    if (Array.isArray(raw.gate)) {
      raw.gate.forEach((item, index) => {
        const result = parsePredicate(item);
        if (result.ok) gate.push(result.predicate);
        else errors.push({ code: 'bad_predicate', field: `gate[${index}]`, message: result.message });
      });
    } else {
      errors.push({ code: 'bad_predicate', field: 'gate', message: 'gate 必须是信号谓词的列表' });
    }
  }

  // steps：不为空，每一步都是规定的三种之一
  const steps: Step[] = [];
  if (!Array.isArray(raw.steps) || raw.steps.length === 0) {
    errors.push({ code: 'bad_step', field: 'steps', message: 'steps 不能为空' });
  } else if (raw.steps.length > MAX_STEPS) {
    errors.push({ code: 'bad_step', field: 'steps', message: `步骤不能超过 ${MAX_STEPS} 个` });
  } else {
    raw.steps.forEach((item, index) => {
      const step = parseStep(item, index, errors);
      if (step) steps.push(step);
    });
  }

  if (errors.length > 0 || typeof id !== 'string' || typeof name !== 'string') return { ok: false, errors };
  return { ok: true, doc: { id, name: name.trim(), urgency, notify, trigger, gate, steps } };
}

/** 把规则信号的定义解析并整理成 RuleDef */
export function parseRuleDocument(text: string): ParseResult<RuleDef> {
  const parsed = parseYamlObject(text, '规则信号');
  if (!parsed.ok) return parsed;
  const raw = parsed.raw;
  const errors: CompileError[] = [];
  const key = raw.key;
  if (typeof key !== 'string' || !RULE_KEY_PATTERN.test(key.trim())) {
    errors.push({ code: 'bad_rule', field: 'key', message: '缺少信号名 key，或者 key 只能用小写字母、数字、下划线和点' });
  }
  const name = raw.name;
  if (typeof name !== 'string' || name.trim() === '') {
    errors.push({ code: 'bad_rule', field: 'name', message: '缺少名称 name' });
  }
  const all: Predicate[] = [];
  if (!Array.isArray(raw.all) || raw.all.length === 0) {
    errors.push({ code: 'bad_rule', field: 'all', message: 'all 必须是条件（信号谓词）的非空列表' });
  } else {
    raw.all.forEach((item, index) => {
      const result = parsePredicate(item);
      if (result.ok) all.push(result.predicate);
      else errors.push({ code: 'bad_predicate', field: `all[${index}]`, message: result.message });
    });
  }
  let hold = '0s';
  let holdMs = 0;
  if (raw.hold !== undefined) {
    const parsedHold = parseDuration(raw.hold);
    if (parsedHold === undefined) errors.push({ code: 'bad_rule', field: 'hold', message: 'hold 的格式不对，应写成 2m、30s 这样' });
    else {
      holdMs = parsedHold;
      hold = typeof raw.hold === 'string' ? raw.hold.trim() : String(raw.hold);
    }
  }
  if (errors.length > 0 || typeof key !== 'string' || typeof name !== 'string') return { ok: false, errors };
  return { ok: true, doc: { key: key.trim(), name: name.trim(), all, hold, holdMs } };
}
