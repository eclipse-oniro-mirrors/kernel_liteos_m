// 为持续进化模块准备日志：按指定的次数生成提议、执行和反馈的记录（测试计划 4.1）。
import type { Hub } from '../../src/main.ts';
import type { PropertyValue } from '../../src/common/types.ts';

export type Feedback = 'none' | 'accepted' | 'implicit_negative' | 'explicit_negative' | 'explicit_positive';

export interface SeedOptions {
  sceneId: string;
  version?: number;
  feedback?: Feedback;
  /** 隐式负反馈时被手动改动后的值 */
  override?: { deviceId: string; point: string; value: PropertyValue };
  ts?: number;
  memberId?: string;
}

let counter = 0;

/** 写入一次场景执行的记录：一条提议、一条执行结果，以及反馈记录 */
export function seedExecution(hub: Hub, options: SeedOptions): string {
  counter += 1;
  const proposalId = `prop-seed-${counter}`;
  const requestId = `req-seed-${counter}`;
  const ts = options.ts ?? Date.now() - 60000 + counter;
  const base = { proposalId, sceneId: options.sceneId, version: options.version ?? 1 };
  hub.logger.append({ t: ts, kind: 'proposal', module: 'proactive', data: { ...base, requestId, evidence: {} } });
  hub.logger.append({ t: ts + 10, kind: 'execution', module: 'dsl', data: { requestId, sceneId: options.sceneId, status: 'succeeded', failures: [] } });
  const feedback = options.feedback ?? 'none';
  if (feedback === 'accepted') hub.logger.append({ t: ts + 20, kind: 'feedback_accepted_default', module: 'proactive', data: { proposalId, sceneId: options.sceneId } });
  if (feedback === 'implicit_negative') {
    const override = options.override ?? { deviceId: 'light.hallway', point: 'brightness', value: 90 };
    hub.logger.append({ t: ts + 20, kind: 'feedback_implicit_negative', module: 'proactive', data: { proposalId, sceneId: options.sceneId, deviceId: override.deviceId, property: override.point, prev: 50, value: override.value } });
  }
  if (feedback === 'explicit_negative' || feedback === 'explicit_positive') {
    hub.logger.append({ t: ts + 20, kind: 'feedback_explicit', module: 'proactive', memberId: options.memberId ?? 'owner', data: { proposalId, sceneId: options.sceneId, text: '评价', sentiment: feedback === 'explicit_negative' ? 'negative' : 'positive' } });
  }
  return proposalId;
}

/** 写入一条人工操作记录 */
export function seedManualOperation(hub: Hub, options: { deviceId: string; point: string; value: PropertyValue; room?: string; hour?: number; ts?: number }): void {
  const ts = options.ts ?? Date.now() - 3600 * 1000 * (new Date().getHours() - (options.hour ?? new Date().getHours()));
  hub.logger.append({ t: ts, kind: 'manual_operation', module: 'proactive', data: { deviceId: options.deviceId, property: options.point, prev: 0, value: options.value, room: options.room ?? 'living', situation: { 'room.living.presence': '有人' } } });
}
