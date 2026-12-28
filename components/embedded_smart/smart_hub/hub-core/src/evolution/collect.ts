// 读取日志，整理每次场景执行的反馈结果（08 §4.1），并按场景和版本统计（08 §4.2）。
import type { LogRecord, MemberId, PropertyValue } from '../common/types.ts';
import { LOG_KIND } from '../common/log.ts';

export type Outcome = 'accepted' | 'implicit_negative' | 'explicit_negative' | 'explicit_positive' | 'unknown';

/** 一次场景执行的反馈结果 */
export interface SceneSample {
  proposalId: string;
  sceneId: string;
  version: number;
  ts: number;
  memberId?: MemberId; // 给出显式反馈的成员
  outcome: Outcome;
  overrides: { deviceId: string; point: string; value: PropertyValue }[]; // 被手动改动后的值
}

/** 一个场景在某个版本上的统计 */
export interface SceneStats {
  sceneId: string;
  version: number;
  executions: number; // 有反馈结果的执行次数
  negative: number; // 被手动改动或得到差评的次数
  accepted: number; // 默认接受的次数
  unknown: number; // 执行成功但没有任何反馈记录的次数
  overrides: Record<string, PropertyValue[]>; // 键为“设备标识.功能点名”，值为用户改动后的值
}

export const FEEDBACK_KINDS = [LOG_KIND.proposal, LOG_KIND.execution, LOG_KIND.feedbackImplicitNegative, LOG_KIND.feedbackExplicit, LOG_KIND.feedbackAcceptedDefault];

interface Data extends Record<string, unknown> {}

/**
 * 以每次提议为单位整理反馈结果：
 *   有 feedback_implicit_negative 记录 → implicit_negative，overrides 取记录中改动后的值
 *   有 feedback_explicit 记录，倾向为 negative → explicit_negative；为 positive → explicit_positive
 *   只有 feedback_accepted_default 记录 → accepted
 *   执行成功，但没有任何反馈记录 → unknown
 * 没有执行、或者没有执行成功的提议不作为样本。
 */
export function collectSamples(records: LogRecord[]): SceneSample[] {
  const proposals = new Map<string, { sceneId: string; version: number; ts: number }>();
  /** 仲裁请求的编号 → 提议编号。执行回执按请求编号对应到提议 */
  const byRequest = new Map<string, string>();
  const executed = new Set<string>();
  const overrides = new Map<string, SceneSample['overrides']>();
  const feedback = new Map<string, { sentiment: 'positive' | 'negative'; memberId?: MemberId }>();
  const accepted = new Set<string>();
  for (const record of records) {
    const data = record.data as Data;
    const proposalId = typeof data.proposalId === 'string' ? data.proposalId : '';
    switch (record.kind) {
      case LOG_KIND.proposal:
        if (typeof data.sceneId === 'string' && proposalId) {
          proposals.set(proposalId, { sceneId: data.sceneId, version: typeof data.version === 'number' ? data.version : 0, ts: record.t });
          if (typeof data.requestId === 'string') byRequest.set(data.requestId, proposalId);
        }
        break;
      case LOG_KIND.execution:
        if (typeof data.requestId === 'string' && (data.status === 'succeeded' || data.status === 'partial')) executed.add(data.requestId);
        break;
      case LOG_KIND.feedbackImplicitNegative: {
        const list = overrides.get(proposalId) ?? [];
        if (typeof data.deviceId === 'string' && typeof data.property === 'string') list.push({ deviceId: data.deviceId, point: data.property, value: data.value as PropertyValue });
        overrides.set(proposalId, list);
        break;
      }
      case LOG_KIND.feedbackExplicit:
        if ((data.sentiment === 'positive' || data.sentiment === 'negative') && proposalId) feedback.set(proposalId, { sentiment: data.sentiment, memberId: record.memberId });
        break;
      case LOG_KIND.feedbackAcceptedDefault:
        accepted.add(proposalId);
        break;
      default:
        break;
    }
  }
  const samples: SceneSample[] = [];
  for (const [proposalId, proposal] of proposals) {
    let outcome: Outcome;
    if (overrides.has(proposalId)) outcome = 'implicit_negative';
    else if (feedback.has(proposalId)) outcome = feedback.get(proposalId)!.sentiment === 'negative' ? 'explicit_negative' : 'explicit_positive';
    else if (accepted.has(proposalId)) outcome = 'accepted';
    else continue; // 执行成功但没有任何反馈记录的样本，下面按请求编号补上
    samples.push({ proposalId, ...proposal, memberId: feedback.get(proposalId)?.memberId, outcome, overrides: overrides.get(proposalId) ?? [] });
  }
  for (const [requestId, proposalId] of byRequest) {
    if (!executed.has(requestId)) continue;
    if (samples.some((sample) => sample.proposalId === proposalId)) continue;
    samples.push({ proposalId, ...proposals.get(proposalId)!, outcome: 'unknown', overrides: [] });
  }
  return samples.sort((a, b) => a.ts - b.ts);
}

/** 按场景和版本统计 */
export function summarize(samples: SceneSample[]): Map<string, SceneStats> {
  const stats = new Map<string, SceneStats>();
  for (const sample of samples) {
    const key = `${sample.sceneId}@${sample.version}`;
    const entry = stats.get(key) ?? { sceneId: sample.sceneId, version: sample.version, executions: 0, negative: 0, accepted: 0, unknown: 0, overrides: {} };
    if (sample.outcome === 'unknown') entry.unknown += 1;
    else entry.executions += 1;
    if (sample.outcome === 'implicit_negative' || sample.outcome === 'explicit_negative') entry.negative += 1;
    if (sample.outcome === 'accepted') entry.accepted += 1;
    for (const override of sample.overrides) {
      (entry.overrides[`${override.deviceId}.${override.point}`] ??= []).push(override.value);
    }
    stats.set(key, entry);
  }
  return stats;
}

/** 把各个版本的统计合并成按场景的统计 */
export function mergeByScene(stats: Map<string, SceneStats>): Map<string, SceneStats> {
  const merged = new Map<string, SceneStats>();
  for (const entry of stats.values()) {
    const target = merged.get(entry.sceneId) ?? { sceneId: entry.sceneId, version: 0, executions: 0, negative: 0, accepted: 0, unknown: 0, overrides: {} };
    target.executions += entry.executions;
    target.negative += entry.negative;
    target.accepted += entry.accepted;
    target.unknown += entry.unknown;
    for (const [key, values] of Object.entries(entry.overrides)) (target.overrides[key] ??= []).push(...values);
    merged.set(entry.sceneId, target);
  }
  return merged;
}
