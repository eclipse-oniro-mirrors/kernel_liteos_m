// 主动服务引擎的模块入口（04 §1）：订阅设备事件和执行回执，维护情境表，计算规则信号，匹配场景并生成提议，
// 请求行为识别，管理反馈窗口，启动定时检查。
import type { ExecutionReceipt, FetchLike, NotifyLevel, PropertyValue, Recorder, SignalEntry, TriggerRegistration } from '../common/types.ts';
import { IdGenerator } from '../common/ids.ts';
import type { HubConfig } from '../common/config.ts';
import type { Logger } from '../common/log.ts';
import type { Frame } from '../device/adapter.ts';
import type { DeviceCapability, DeviceEvent, DeviceMeta, DeviceState } from '../device/types.ts';
import type { RuleDef } from '../dsl/schema.ts';
import type { GateReceipt, GateRequest } from '../gate/types.ts';
import { Evaluator } from './evaluator.ts';
import { FeedbackTracker, type Sentiment } from './feedback.ts';
import { applyDeviceEvent, writeProperty } from './mapping.ts';
import { Perception } from './perception.ts';
import { Proposer } from './proposal.ts';
import { RuleEngine } from './rules.ts';
import { SituationTable } from './signals.ts';

/** 每隔 60 秒做一次定时检查 */
export const TICK_INTERVAL_MS = 60000;
/** 成员位置的有效期 */
export const MEMBER_ROOM_TTL = 60 * 60 * 1000;

/** 本模块需要的设备接口 */
export interface ProactiveDevice {
  onEvent(callback: (event: DeviceEvent) => void): () => void;
  getDevice(deviceId: string): DeviceMeta | undefined;
  getCapability(deviceId: string): DeviceCapability | undefined;
  getState(deviceId: string): DeviceState | undefined;
  getFrame(roomId: string): Frame | null;
  listDevices(filter?: { room?: string }): DeviceMeta[];
}

/** 统一仲裁模块提供给本模块的接口 */
export interface ProactiveGate {
  request(request: GateRequest): Promise<GateReceipt>;
}

/** DSL 执行引擎提供给本模块的接口 */
export interface ProactiveDsl {
  sceneRequestParts(sceneId: string, version: number): { ok: true; notify: NotifyLevel; commands: { deviceId: string; points: string[] }[]; irreversible: boolean; touchesPrivacy: boolean } | { ok: false; code: string };
}

export interface ProactiveOptions {
  config: HubConfig;
  logger: Logger;
  device: ProactiveDevice;
  members: { isVulnerable(): boolean };
  fetchImpl?: FetchLike;
}

interface TrackedProposal {
  proposalId: string;
  sceneId: string;
  version: number;
  notify: NotifyLevel;
  targets: string[];
}

/** 时段：晨 06:00 到 09:00，日 09:00 到 18:00，晚 18:00 到 22:00，夜 22:00 到 06:00 */
export function timeOfDay(localHour: number): string {
  if (localHour >= 6 && localHour < 9) return '晨';
  if (localHour >= 9 && localHour < 18) return '日';
  if (localHour >= 18 && localHour < 22) return '晚';
  return '夜';
}

export class ProactiveModule {
  readonly log: Recorder;
  readonly table: SituationTable;
  readonly engine: RuleEngine;
  readonly evaluator: Evaluator;
  readonly perception: Perception;
  readonly feedback: FeedbackTracker;
  readonly #config: HubConfig;
  readonly #device: ProactiveDevice;
  readonly #members: { isVulnerable(): boolean };
  readonly #ids = new IdGenerator();
  #gate: ProactiveGate | undefined;
  #dsl: ProactiveDsl | undefined;
  readonly proposer: Proposer;
  readonly #proposals = new Map<string, TrackedProposal & { requestId: string }>();
  #timer: NodeJS.Timeout | undefined;
  #unsubscribe: (() => void) | undefined;

  constructor(options: ProactiveOptions) {
    this.log = options.logger.scoped('proactive');
    this.#config = options.config;
    this.#device = options.device;
    this.#members = options.members;
    this.table = new SituationTable(this.log);
    this.engine = new RuleEngine(this.log);
    this.feedback = new FeedbackTracker({ log: this.log, getDeviceRoom: (deviceId) => this.#device.getDevice(deviceId)?.room });
    const sceneParts = (sceneId: string, version: number) => this.#dsl?.sceneRequestParts(sceneId, version) ?? { ok: false as const, code: 'no_dsl' as const };
    this.evaluator = new Evaluator({
      engine: this.engine,
      table: this.table,
      log: this.log,
      sceneCooldownMs: () => this.#config.sceneCooldownMs,
      requestPerception: (room) => this.perception.requestPerception(room),
      propose: (sceneId, registration) => {
        void this.proposer.propose(sceneId, registration);
      },
    });
    this.perception = new Perception({
      config: options.config,
      log: this.log,
      table: this.table,
      fetchImpl: options.fetchImpl,
      getFrame: (room) => this.#device.getFrame(room),
      onActivity: (signalKey) => {
        this.evaluator.evaluate([signalKey]);
      },
    });
    this.proposer = new Proposer({
      engine: this.engine,
      table: this.table,
      log: this.log,
      ids: this.#ids,
      sceneParts,
      gate: { request: (request) => (this.#gate ? this.#gate.request(request) : Promise.reject(new Error('统一仲裁模块没有设置'))) },
      onRescheduled: (sceneId, notBefore) => this.evaluator.setNotBefore(sceneId, notBefore),
      track: (requestId, proposal) => {
        const parts = sceneParts(proposal.sceneId, proposal.version);
        this.#proposals.set(requestId, { ...proposal, requestId, targets: parts.ok ? parts.commands.map((command) => command.deviceId) : [] });
      },
    });
  }

  setGate(gate: ProactiveGate): void {
    this.#gate = gate;
  }

  setDsl(dsl: ProactiveDsl): void {
    this.#dsl = dsl;
  }

  /** 订阅设备事件，写入家中情况的信号，启动定时检查 */
  start(): void {
    this.#unsubscribe = this.#device.onEvent((event) => this.handleDeviceEvent(event));
    this.#seedFromDevices();
    this.table.set('home.vulnerable', this.#members.isVulnerable(), { source: 'profile' });
    this.#writeMode();
    this.#timer = setInterval(() => this.tick(), TICK_INTERVAL_MS);
    this.#timer.unref?.();
  }

  /** 启动时按设备状态库建立来源是设备的信号，不必等到设备下一次上报 */
  #seedFromDevices(): void {
    const deps = { table: this.table, roomHasPresence: (room: string) => this.#roomHasPresence(room) };
    for (const meta of this.#device.listDevices()) {
      const capability = this.#device.getCapability(meta.deviceId);
      const state = this.#device.getState(meta.deviceId);
      if (!capability || !state) continue;
      for (const property of capability.properties) {
        const record = state.values[property.name];
        if (record) writeProperty(deps, meta, property, record.value, record.since, record.updatedAt);
      }
    }
  }

  /** 引擎重启时情境表清空，由设备上报重新建立；规则信号的定义和场景的触发方式由场景库重新登记 */
  stop(): void {
    if (this.#timer !== undefined) clearInterval(this.#timer);
    this.#timer = undefined;
    this.#unsubscribe?.();
    this.#unsubscribe = undefined;
    this.table.clear();
  }

  // ---- DSL 执行引擎调用的接口 ----

  /** 场景库中的规则信号定义发生变化时调用，替换模块保存的全部定义 */
  setRules(rules: RuleDef[]): void {
    this.engine.setRules(rules);
  }

  /** 登记一个生效场景的触发方式。同一场景重复登记时，替换原来的登记 */
  registerTrigger(registration: TriggerRegistration, notify: NotifyLevel): void {
    this.evaluator.registerTrigger(registration, notify);
  }

  /** 注销一个场景的触发方式 */
  unregisterTrigger(sceneId: string): void {
    this.evaluator.unregisterTrigger(sceneId);
  }

  // ---- Agent 接入和统一仲裁模块调用的接口 ----

  /** 返回信号数组。不带 keys 时返回全部 */
  snapshot(keys?: string[]): SignalEntry[] {
    return this.table.snapshot(keys ? { keys } : {});
  }

  /** 一轮对话开始时，写入该成员的位置。有效期 60 分钟 */
  setMemberRoom(memberId: string, room: string): void {
    if (!memberId || !room) return;
    const key = `member.${memberId}.room`;
    this.table.set(key, room, { source: 'identity', ttl: MEMBER_ROOM_TTL, context: { room, memberId } });
    this.evaluator.evaluate([key]);
  }

  /** 记录一条显式反馈。memberId 是给出评价的成员 */
  recordExplicitFeedback(memberId: string, text: string, sentiment: Sentiment, room?: string): void {
    this.feedback.onExplicitFeedback(memberId, text, sentiment, room);
  }

  /** 模拟器直接写入一个信号：来源记为 simulator，写入后重新评估受影响的规则信号 */
  writeSimulatedSignal(key: string, value: PropertyValue, ttlMs?: number): { changed: boolean; prev?: PropertyValue } {
    const outcome = this.table.set(key, value, { source: 'simulator', ttl: ttlMs });
    if (outcome.changed) this.evaluator.evaluate([key]);
    return outcome;
  }

  /** 模拟器删除一个信号：删除后重新评估受影响的规则信号。信号不存在时返回 false */
  deleteSimulatedSignal(key: string): boolean {
    if (!this.table.get(key)) return false;
    this.table.delete(key);
    this.evaluator.evaluate([key]);
    return true;
  }

  // ---- 内部处理 ----

  /** 设备事件到达：按写入规则写情境表，处理反馈窗口，然后做触发评估 */
  handleDeviceEvent(event: DeviceEvent): void {
    applyDeviceEvent(event, {
      table: this.table,
      log: this.log,
      getDevice: (deviceId) => this.#device.getDevice(deviceId),
      getCapability: (deviceId) => this.#device.getCapability(deviceId),
      getPropertyValue: (deviceId, property) => this.#device.getState(deviceId)?.values[property],
      roomHasPresence: (room) => this.#roomHasPresence(room),
    });
    this.feedback.onDeviceEvent(event);
    const changed = [`device.${event.deviceId}.${event.name}`];
    const property = event.kind === 'state' ? this.#device.getCapability(event.deviceId)?.properties.find((item) => item.name === event.name) : undefined;
    if (property?.signal) changed.push(`room.${this.#device.getDevice(event.deviceId)?.room}.${property.signal}`);
    this.evaluator.evaluate(changed);
  }

  /** 房间内只要有一台设备的 presence 为 true，就是有人 */
  #roomHasPresence(room: string): boolean {
    for (const meta of this.#device.listDevices({ room })) {
      const capability = this.#device.getCapability(meta.deviceId);
      const presence = capability?.properties.find((property) => property.signal === 'presence');
      if (!presence) continue;
      if (this.#device.getState(meta.deviceId)?.values[presence.name]?.value === true) return true;
    }
    return false;
  }

  /** 执行回执到达：来源是主动服务的提议，并且执行成功时打开反馈窗口 */
  handleReceipt(receipt: ExecutionReceipt): void {
    const proposal = this.#proposals.get(receipt.requestId);
    if (!proposal) return;
    this.#proposals.delete(receipt.requestId);
    if (receipt.status === 'succeeded' || receipt.status === 'partial') {
      this.feedback.open({ proposalId: proposal.proposalId, sceneId: proposal.sceneId, version: proposal.version }, proposal.targets);
    }
  }

  /** 按本地时间写入时段 */
  #writeMode(now = Date.now()): void {
    this.table.set('home.mode', timeOfDay(new Date(now).getHours()), { source: 'clock', now });
  }

  /** 每 60 秒执行一次 */
  tick(now = Date.now()): void {
    // 1. 按设备状态库刷新来源是设备的信号的确认时间；状态库中已经没有对应属性的信号删除
    for (const entry of this.table.deviceEntries()) {
      if (!entry.origin) continue;
      const record = this.#device.getState(entry.origin.deviceId)?.values[entry.origin.property];
      if (!record) {
        this.table.delete(entry.key);
        continue;
      }
      this.table.set(entry.key, entry.value, { source: 'device', ttl: entry.ttl, origin: entry.origin, context: entry.context, since: entry.since, now: Math.max(entry.updatedAt, record.updatedAt) });
    }
    // 2. 本地时间进入新的时段时，写入 home.mode
    this.#writeMode(now);
    // 3. 重算全部规则信号，使保持时间已满的规则信号生效
    this.evaluator.evaluate(undefined, now);
    // 4. 关闭到期的反馈窗口
    this.feedback.closeExpired(now);
  }

}
