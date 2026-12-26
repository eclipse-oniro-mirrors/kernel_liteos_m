// 入库前的静态检查（07 §4）。
//
// 格式检查和引用校验不通过时，场景不入库，并返回全部错误。
// 蕴含剔除、冲突集提取和可逆性聚合只产生标记或告警，不阻止入库。
import type { CompileError } from '../common/types.ts';
import { valueMatches } from '../device/control.ts';
import type { DeviceCapability, DeviceMeta, GroupMeta } from '../device/types.ts';
import { samePredicate, type Predicate } from './predicate.ts';
import { parseRuleDocument, parseSceneDocument, type RuleDef, type SceneDoc, type Step } from './schema.ts';

export interface CompileWarning {
  code: 'implied_gate' | 'conflict_overlap';
  field?: string;
  message: string;
  detail?: Record<string, unknown>;
}

/** 静态检查要查的东西：已登记的设备、设备组、成员，规则信号的定义，已生效场景的冲突集 */
export interface CompileContext {
  listDevices(): DeviceMeta[];
  getCapability(deviceId: string): DeviceCapability | undefined;
  getGroup(groupId: string): GroupMeta | undefined;
  /** 成员标识，含 guest */
  memberIds(): string[];
  /** 规则信号的定义 */
  rules(): Map<string, RuleDef>;
  /** 其他已生效场景的冲突集：场景标识 → “设备标识.功能点名” */
  activeScenes(): { sceneId: string; conflictSet: string[] }[];
}

export interface CompiledScene {
  doc: SceneDoc;
  /** 占用的“设备标识.功能点名”，设备组已展开 */
  conflictSet: string[];
  /** 是否为“确认后执行”的场景 */
  confirmRequired: boolean;
  /** 是否设置了会采集图像或声音的功能点 */
  touchesPrivacy: boolean;
  warnings: CompileWarning[];
}

export type CompileResult<T> = { ok: true; compiled: T } | { ok: false; errors: CompileError[] };

function error(code: string, field: string, message: string): CompileError {
  return { code, field, message };
}

/** 目标是设备还是设备组 */
export function parseTarget(target: string): { kind: 'device'; id: string } | { kind: 'group'; id: string } | undefined {
  if (target.startsWith('device.')) return { kind: 'device', id: target.slice('device.'.length) };
  if (target.startsWith('group.')) return { kind: 'group', id: target.slice('group.'.length) };
  return undefined;
}

/** 一个动作涉及的设备（设备组展开后） */
export function expandTarget(target: string, ctx: Pick<CompileContext, 'getGroup'>): string[] {
  const parsed = parseTarget(target);
  if (!parsed) return [];
  if (parsed.kind === 'device') return [parsed.id];
  return ctx.getGroup(parsed.id)?.deviceIds ?? [];
}

/** 一个信号名是否是已定义的信号：规则信号、情境表能有的信号、内置的信号 */
export function isKnownSignal(key: string, ctx: CompileContext): boolean {
  if (key === 'home.mode' || key === 'home.vulnerable') return true;
  if (/^room\.[a-z0-9_]+\.activity$/.test(key)) return true;
  const member = /^member\.(.+)\.room$/.exec(key);
  if (member) return ctx.memberIds().includes(member[1]);
  for (const meta of ctx.listDevices()) {
    const capability = ctx.getCapability(meta.deviceId);
    if (!capability) continue;
    const prefix = `device.${meta.deviceId}.`;
    if (key.startsWith(prefix)) {
      const rest = key.slice(prefix.length);
      if (capability.properties.some((property) => property.name === rest) || capability.events.some((event) => event.name === rest)) return true;
    }
    for (const property of capability.properties) {
      // 房间级设备信号，如 room.study.presence、room.study.illuminance
      if (property.signal && key === `room.${meta.room}.${property.signal}`) return true;
    }
  }
  return ctx.rules().has(key);
}

function checkSignal(predicate: Predicate, field: string, ctx: CompileContext, errors: CompileError[]): void {
  if (!isKnownSignal(predicate.key, ctx)) {
    errors.push(error('unknown_signal', field, `信号 ${predicate.key} 没有定义`));
  }
}

function checkValue(point: { name: string; min?: number; max?: number; values?: string[]; type: 'boolean' | 'number' | 'string' }, value: unknown): boolean {
  return valueMatches({ ...point, reversible: true, intrusion: 'none', privacy: false }, value);
}

/** 引用校验：target 中的设备或设备组已登记；set 中的功能点存在，值在取值范围内 */
function checkAction(target: string, set: Record<string, unknown>, field: string, ctx: CompileContext, errors: CompileError[]): { devices: string[]; points: string[] } {
  const parsed = parseTarget(target);
  if (!parsed) {
    errors.push(error('bad_step', `${field}.target`, 'target 必须写成 device.<设备标识> 或 group.<组标识>'));
    return { devices: [], points: [] };
  }
  let devices: { deviceId: string; capability?: DeviceCapability }[];
  if (parsed.kind === 'device') {
    const capability = ctx.getCapability(parsed.id);
    if (!capability) {
      errors.push(error('unknown_device', `${field}.target`, `设备 ${parsed.id} 没有登记`));
      return { devices: [], points: [] };
    }
    devices = [{ deviceId: parsed.id, capability }];
  } else {
    const group = ctx.getGroup(parsed.id);
    if (!group) {
      errors.push(error('unknown_group', `${field}.target`, `设备组 ${parsed.id} 没有登记`));
      return { devices: [], points: [] };
    }
    devices = group.deviceIds.map((deviceId) => ({ deviceId, capability: ctx.getCapability(deviceId) }));
  }
  const pointNames = Object.keys(set);
  for (const pointName of pointNames) {
    // 设备组按组内的每台设备展开：每一台设备都要有这个功能点
    const missing = devices.filter((device) => !device.capability?.functionPoints.some((point) => point.name === pointName));
    if (missing.length > 0) {
      const first = missing[0];
      errors.push(error('unknown_point', `${field}.set.${pointName}`, first.capability ? `设备 ${first.deviceId} 没有功能点 ${pointName}` : `设备组中有设备没有登记：${first.deviceId}`));
      continue;
    }
    const bad = devices.filter((device) => !checkValue(device.capability!.functionPoints.find((point) => point.name === pointName)!, set[pointName]));
    if (bad.length > 0) {
      errors.push(error('bad_value', `${field}.set.${pointName}`, `设备 ${bad[0].deviceId} 的功能点 ${pointName} 不能取这个值`));
    }
  }
  return { devices: devices.map((device) => device.deviceId), points: pointNames };
}

function collectActions(steps: Step[]): { action: { target: string; set: Record<string, unknown> }; field: string }[] {
  const out: { action: { target: string; set: Record<string, unknown> }; field: string }[] = [];
  for (const step of steps) {
    if (step.kind === 'action') out.push({ action: step.action, field: `steps[${step.index}]` });
    else if (step.kind === 'parallel') step.actions.forEach((action, i) => out.push({ action, field: `steps[${step.index}].parallel[${i}]` }));
  }
  return out;
}

/** 静态检查一份场景 DSL */
export function compileScene(dslText: string, ctx: CompileContext): CompileResult<CompiledScene> {
  const parsed = parseSceneDocument(dslText);
  if (!parsed.ok) return parsed;
  const doc = parsed.doc;
  const errors: CompileError[] = [];
  const warnings: CompileWarning[] = [];

  // 引用校验
  doc.gate.forEach((predicate, index) => checkSignal(predicate, `gate[${index}]`, ctx, errors));
  for (const step of doc.steps) {
    if (step.when) checkSignal(step.when, `steps[${step.index}].when`, ctx, errors);
  }
  const actions = collectActions(doc.steps);
  for (const { action, field } of actions) {
    checkAction(action.target, action.set, field, ctx, errors);
  }
  const segment = doc.trigger.segment;
  if (segment && !ctx.rules().has(segment)) {
    errors.push(error('unknown_signal', 'trigger.segment', `规则信号 ${segment} 没有定义`));
  }
  if (errors.length > 0) return { ok: false, errors };

  // 蕴含剔除：gate 中与触发所用规则信号的定义条件相同的谓词被剔除。
  // 只在进入分段（phase 为 enter）时剔除：退出分段时这些条件不成立，不能当作已满足。
  let gate = doc.gate;
  if (segment && (doc.trigger.phase ?? 'enter') === 'enter') {
    const conditions = ctx.rules().get(segment)?.all ?? [];
    const removed: string[] = [];
    gate = gate.filter((predicate, index) => {
      const implied = conditions.some((condition) => samePredicate(condition, predicate));
      if (implied) removed.push(`gate[${index}]`);
      return !implied;
    });
    if (removed.length > 0) {
      warnings.push({ code: 'implied_gate', field: 'gate', message: `前置条件 ${removed.join('、')} 与分段 ${segment} 的定义条件相同，已经剔除`, detail: { removed: removed.length } });
    }
  }

  // 冲突集提取：列出场景设置的每一对“设备 × 功能点”，设备组按展开后的设备计算
  const conflict = new Set<string>();
  let confirmRequired = false;
  let touchesPrivacy = false;
  for (const { action } of actions) {
    for (const deviceId of expandTarget(action.target, ctx)) {
      const capability = ctx.getCapability(deviceId);
      for (const pointName of Object.keys(action.set)) {
        conflict.add(`${deviceId}.${pointName}`);
        const point = capability?.functionPoints.find((item) => item.name === pointName);
        if (point) {
          if (!point.reversible) confirmRequired = true;
          if (point.privacy) touchesPrivacy = true;
        }
      }
    }
  }
  const conflictSet = [...conflict].sort();
  // 可逆性聚合
  for (const other of ctx.activeScenes()) {
    if (other.sceneId === doc.id) continue;
    const overlap = conflictSet.filter((key) => other.conflictSet.includes(key));
    if (overlap.length > 0) {
      warnings.push({ code: 'conflict_overlap', field: 'steps', message: `与已生效场景 ${other.sceneId} 设置了相同的功能点：${overlap.join('、')}`, detail: { sceneId: other.sceneId, keys: overlap } });
    }
  }

  return { ok: true, compiled: { doc: { ...doc, gate }, conflictSet, confirmRequired, touchesPrivacy, warnings } };
}

/** 静态检查一份规则信号的定义。已经被场景引用的规则信号不能删除，这里只负责检查格式和引用的信号 */
export function compileRule(ruleText: string, ctx: CompileContext): CompileResult<RuleDef> {
  const parsed = parseRuleDocument(ruleText);
  if (!parsed.ok) return parsed;
  const doc = parsed.doc;
  const errors: CompileError[] = [];
  // 信号名不能占用其他种类信号的写法
  if (doc.key.startsWith('device.') || doc.key.startsWith('room.') || doc.key.startsWith('member.') || doc.key === 'home.mode' || doc.key === 'home.vulnerable') {
    errors.push(error('bad_rule', 'key', `信号名 ${doc.key} 与设备信号、房间级信号、成员位置或时段的写法冲突`));
  }
  doc.all.forEach((predicate, index) => {
    const known = predicate.key === doc.key ? false : isKnownSignal(predicate.key, ctx);
    if (!known) {
      errors.push(error('unknown_signal', `all[${index}]`, predicate.key === doc.key ? '规则信号不能引用它自己' : `信号 ${predicate.key} 没有定义`));
    }
  });
  if (errors.length > 0) return { ok: false, errors };
  return { ok: true, compiled: doc };
}
