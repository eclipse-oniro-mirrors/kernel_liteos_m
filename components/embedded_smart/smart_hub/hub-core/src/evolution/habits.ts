// 发现习惯模式（08 §4.6）：读取最近 14 天类型为 manual_operation 的日志，按“设备标识、功能点名、改变后的值、操作发生的小时”分组。
// 数值型的值先按功能点的取值范围分成 10 个区间，用区间中点代表。
import type { LogRecord, PropertyValue, Recorder } from '../common/types.ts';
import { LOG_KIND } from '../common/log.ts';
import type { DeviceCapability, DeviceMeta } from '../device/types.ts';
import { parseTarget } from '../dsl/compiler.ts';
import type { DslModule } from '../dsl/dsl-module.ts';
import type { HabitPattern } from './profiles.ts';

/** 出现次数不少于这个值才算一个习惯模式 */
export const MIN_HABIT_COUNT = 5;
/** 每天最多请求起草的习惯模式数 */
export const DAILY_REQUEST_LIMIT = 3;
/** 已经请求过起草的习惯模式，这么多天内不再重复请求 */
const REQUEST_INTERVAL_MS = 14 * 24 * 60 * 60 * 1000;

export interface HabitDeps {
  dsl: DslModule;
  getDevice(deviceId: string): DeviceMeta | undefined;
  getCapability(deviceId: string): DeviceCapability | undefined;
  log: Recorder;
  now?: () => number;
}

/** 数值所在的区间：按功能点的取值范围分成 10 个区间。返回区间的中点 */
function bucket(value: number, def: { min?: number; max?: number } | undefined): number {
  if (!def || typeof def.min !== 'number' || typeof def.max !== 'number' || def.max <= def.min) return value;
  const width = (def.max - def.min) / 10;
  const index = Math.min(9, Math.max(0, Math.floor((value - def.min) / width)));
  return Math.round((def.min + (index + 0.5) * width) * 100) / 100;
}

/** 已生效场景对每台设备设置的功能点和值，按与习惯模式相同的区间归并 */
export function activeSceneSettings(deps: HabitDeps, now: number): { deviceId: string; point: string; bucket: number | PropertyValue }[] {
  const settings: { deviceId: string; point: string; bucket: number | PropertyValue }[] = [];
  for (const scene of deps.dsl.list()) {
    if (scene.status !== 'active' || scene.current === 0) continue;
    const loaded = deps.dsl.loadDoc(scene.sceneId, scene.current);
    if (!loaded.ok) continue;
    for (const step of loaded.doc.steps) {
      const actions = step.kind === 'action' ? [step.action] : step.kind === 'parallel' ? step.actions : [];
      for (const action of actions) {
        const target = parseTarget(action.target);
        if (!target) continue;
        const devices = target.kind === 'device' ? [target.id] : (deps.dsl.getGroup(target.id)?.deviceIds ?? []);
        for (const deviceId of devices) {
          for (const [point, value] of Object.entries(action.set)) {
            settings.push({ deviceId, point, bucket: typeof value === 'number' ? bucket(value, deps.getCapability(deviceId)?.functionPoints.find((item) => item.name === point)) : value });
          }
        }
      }
    }
  }
  void now;
  return settings;
}

/** 找出最近 14 天的习惯模式，每个带上是否已被某个生效场景覆盖 */
export function findHabits(records: LogRecord[], deps: HabitDeps, now: number): HabitPattern[] {
  const groups = new Map<string, { deviceId: string; room: string; point: string; bucket: number | PropertyValue; hour: number; situation: Record<string, PropertyValue>; count: number }>();
  for (const record of records) {
    if (record.kind !== LOG_KIND.manualOperation) continue;
    const data = record.data as { deviceId?: string; property?: string; value?: unknown; room?: string; situation?: Record<string, PropertyValue> };
    const { deviceId, property: point } = data;
    if (typeof deviceId !== 'string' || typeof point !== 'string') continue;
    const value = data.value;
    if (typeof value !== 'number' && typeof value !== 'boolean' && typeof value !== 'string') continue;
    const def = deps.getCapability(deviceId)?.functionPoints.find((item) => item.name === point);
    const represented = typeof value === 'number' ? bucket(value, def) : value;
    const hour = new Date(record.t).getHours();
    const key = `${deviceId}|${point}|${String(represented)}|${hour}`;
    const group = groups.get(key) ?? { deviceId, room: data.room ?? deps.getDevice(deviceId)?.room ?? '', point, bucket: represented, hour, situation: data.situation ?? {}, count: 0 };
    group.count += 1;
    groups.set(key, group);
  }
  const settings = activeSceneSettings(deps, now);
  return [...groups.values()]
    .filter((group) => group.count >= MIN_HABIT_COUNT)
    .map((group) => {
      // 已被覆盖：某个生效场景对同一台设备设置了同一个功能点，并且设置的值落在同一个区间内
      const covered = settings.some((setting) => setting.deviceId === group.deviceId && setting.point === group.point && String(setting.bucket) === String(group.bucket));
      return { deviceId: group.deviceId, room: group.room, point: group.point, value: group.bucket, hour: group.hour, situation: group.situation, count: group.count, ...(covered ? { covered: true } : {}) };
    })
    .sort((a, b) => b.count - a.count);
  }

export type FoundHabit = HabitPattern & { covered?: boolean };

/** 请求 Agent 起草场景时发送的话（08 §4.6） */
export function habitPrompt(habit: FoundHabit, deviceName: string): string {
  const signals = Object.entries(habit.situation)
    .map(([key, value]) => `${key}=${String(value)}`)
    .join('，');
  return [
    '发现一个反复出现的人工操作，请为它起草一个场景，保存为草稿，不要直接生效。',
    `设备：${deviceName}（${habit.deviceId}），房间：${habit.room}`,
    `操作：把 ${habit.point} 设为 ${String(habit.value)}`,
    `出现时间：${habit.hour} 点前后，最近 14 天出现 ${habit.count} 次`,
    `操作时房间的信号：${signals || '（没有记录）'}`,
  ].join('\n');
}

/** 从没有被覆盖的习惯模式中选出今天要请求起草的：按出现次数从多到少，最多 3 个，最近请求过的不再请求 */
export function selectToRequest(habits: FoundHabit[], alreadyRequestedToday: number, now: number): FoundHabit[] {
  const room = Math.max(0, DAILY_REQUEST_LIMIT - alreadyRequestedToday);
  return habits.filter((habit) => !habit.covered && !(habit.requestedAt !== undefined && now - habit.requestedAt < REQUEST_INTERVAL_MS)).slice(0, room);
}
