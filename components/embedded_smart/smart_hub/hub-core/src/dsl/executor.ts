// 执行器（07 §6）：接到执行指令后读取场景 DSL，检查前置条件，再按步骤执行。全程不调用大语言模型。
//
// 对设备的每次设置限时 3 秒；整个执行过程限时 10 分钟。
// 设置后等待 commandSettleMs 回读设备状态，没有生效的设备单独补发一次，仍然不一致时记为 not_effective。
import type { Directive, ExecutionReceipt, NotifyLevel, PropertyValue, ReceiptReason, ReceiptStatus, Recorder, SituationReader } from '../common/types.ts';
import type { HubConfig } from '../common/config.ts';
import { IdGenerator, ID_PREFIX } from '../common/ids.ts';
import { LOG_KIND } from '../common/log.ts';
import type { Notifier } from '../common/notify.ts';
import type { ControlResult, DeviceCapability, DeviceMeta, DeviceState, GroupMeta } from '../device/types.ts';
import { parseTarget } from './compiler.ts';
import { predicateSatisfied } from './predicate.ts';
import type { ActionStep, SceneDoc } from './schema.ts';
import type { SceneLibrary } from './library.ts';

/** 设置设备的调用超过 3 秒没有返回时，按适配器出错处理 */
export const CONTROL_TIMEOUT_MS = 3000;
/** 整个执行过程的上限 */
export const EXECUTION_TIMEOUT_MS = 10 * 60 * 1000;

/** 回读时数值的差的容差：取值范围的 2% */
export const READBACK_TOLERANCE = 0.02;

export interface ExecutorDevice {
  control(command: { deviceId: string; set: Record<string, PropertyValue> }): Promise<ControlResult>;
  getState(deviceId: string): DeviceState | undefined;
  getDevice(deviceId: string): DeviceMeta | undefined;
  getGroup(groupId: string): GroupMeta | undefined;
  getCapability(deviceId: string): DeviceCapability | undefined;
}

export interface ExecutorDeps {
  library: SceneLibrary;
  device: ExecutorDevice;
  notifier: Notifier;
  log: Recorder;
  ids: IdGenerator;
  config: HubConfig;
  /** 读取情境的函数，执行前置条件和 when 时使用；没有设置时按条件不满足处理 */
  situation: () => SituationReader | undefined;
}

type StepOutcome = { ended?: ReceiptReason };

interface Execution {
  directive: Directive;
  directiveId: string;
  sceneName?: string;
  notify?: NotifyLevel;
  failures: ExecutionReceipt['failures'];
  succeeded: Set<string>;
  attempted: number;
  cancelled: boolean;
  cancelReason?: ReceiptReason;
  wakers: Set<() => void>;
  startedAt: number;
  deadline: number;
}

export type ReceiptListener = (receipt: ExecutionReceipt) => void;

/** 一致性判断：布尔值和字符串完全相等；数值的差的绝对值不大于取值范围的 2%，没有取值范围时完全相等 */
export function valuesConsistent(expected: PropertyValue, actual: PropertyValue | undefined, range: number | undefined): boolean {
  if (actual === undefined) return false;
  if (typeof expected === 'number' && typeof actual === 'number') {
    if (range === undefined) return expected === actual;
    return Math.abs(expected - actual) <= range * READBACK_TOLERANCE;
  }
  return expected === actual;
}

export class SceneExecutor {
  readonly #deps: ExecutorDeps;
  readonly #running = new Map<string, Execution>();
  readonly #listeners = new Set<ReceiptListener>();

  constructor(deps: ExecutorDeps) {
    this.#deps = deps;
  }

  /** 订阅执行回执，每条执行指令结束时调用一次。返回取消订阅的函数 */
  onReceipt(callback: ReceiptListener): () => void {
    this.#listeners.add(callback);
    return () => {
      this.#listeners.delete(callback);
    };
  }

  isRunning(sceneId: string): boolean {
    return this.#running.has(sceneId);
  }

  /** 开始执行，不等待执行完成。执行结束后通过回执通知。返回指令编号 */
  execute(directive: Directive): string {
    const directiveId = directive.directiveId || this.#deps.ids.next(ID_PREFIX.directive);
    const now = Date.now();
    const execution: Execution = {
      directive: { ...directive, directiveId },
      directiveId,
      failures: [],
      succeeded: new Set(),
      attempted: 0,
      cancelled: false,
      wakers: new Set(),
      startedAt: now,
      deadline: now + EXECUTION_TIMEOUT_MS,
    };
    if (directive.kind === 'scene') {
      // 同一场景已有一个实例正在执行：终止旧实例，它的回执原因为 cancelled
      const previous = this.#running.get(directive.sceneId);
      if (previous) this.#cancel(previous, 'cancelled');
      this.#running.set(directive.sceneId, execution);
    }
    void this.#run(execution);
    return directiveId;
  }

  /** 停止：终止全部进行中的执行，回执原因为 cancelled */
  stop(): void {
    for (const execution of [...this.#running.values()]) this.#cancel(execution, 'cancelled');
  }

  #cancel(execution: Execution, reason: ReceiptReason): void {
    execution.cancelled = true;
    execution.cancelReason = reason;
    for (const wake of execution.wakers) wake();
  }

  async #run(execution: Execution): Promise<void> {
    const directive = execution.directive;
    let outcome: StepOutcome = {};
    try {
      if (directive.kind === 'scene') {
        const loaded = this.#deps.library.loadDoc(directive.sceneId, directive.version || undefined);
        if (!loaded.ok) {
          // 场景不存在或未生效
          const missing = loaded.code === 'scene_not_found' || loaded.code === 'version_not_found';
          this.#finish(execution, 'failed', missing ? 'scene_not_found' : 'scene_inactive');
          return;
        }
        const doc = loaded.doc;
        // 告知方式取执行指令中的 notifyOverride，没有时取场景的 notify
        execution.sceneName = doc.name;
        execution.notify = directive.notifyOverride ?? doc.notify;
        // 逐条判断 gate 中的谓词，读的是情境表
        if (!this.#gateSatisfied(doc)) {
          this.#finish(execution, 'failed', 'gate_failed');
          return;
        }
        outcome = await this.#runSteps(execution, doc);
      } else {
        // 执行一个动作，目标是这台设备，设置的是 set 中的各项
        outcome = await this.#runActions(execution, [{ target: `device.${directive.deviceId}`, set: directive.set, on_fail: 'continue' }]);
      }
    } catch (error) {
      this.#deps.log.error('执行过程中发生程序错误', { directiveId: execution.directiveId, error: String((error as Error).message) });
      this.#finish(execution, 'failed', undefined);
      return;
    }
    let status: ReceiptStatus;
    let reason: ReceiptReason | undefined;
    if (execution.cancelled) {
      status = 'failed';
      reason = execution.cancelReason;
    } else if (outcome.ended) {
      status = 'failed';
      reason = outcome.ended;
    } else if (execution.failures.length > 0) {
      // 一部分设备失败时为 partial；一个设备都没有成功时为 failed
      status = execution.succeeded.size > 0 ? 'partial' : 'failed';
      reason = 'device_failed';
    } else if (execution.attempted === 0) {
      // 没有执行到任何设备时就结束
      status = 'failed';
    } else {
      status = 'succeeded';
    }
    this.#finish(execution, status, reason);
    // 场景的全部步骤执行完后，按告知方式发出通知。执行失败时不发“已执行”
    const level = execution.notify;
    if (directive.kind === 'scene' && level && (status === 'succeeded' || status === 'partial') && !execution.cancelled) {
      void this.#deps.notifier.sendByLevel(level, `场景「${execution.sceneName ?? directive.sceneId}」已执行`);
    }
  }

  #signal(key: string) {
    return this.#deps.situation()?.({ keys: [key] })[0];
  }

  #gateSatisfied(doc: SceneDoc): boolean {
    for (const predicate of doc.gate) {
      if (!predicateSatisfied(predicate, this.#signal(predicate.key))) return false;
    }
    return true;
  }

  async #runSteps(execution: Execution, doc: SceneDoc): Promise<StepOutcome> {
    for (const step of doc.steps) {
      if (execution.cancelled) return { ended: execution.cancelReason };
      if (Date.now() >= execution.deadline) return { ended: 'timeout' };
      // 带有 when 的步骤，执行到它时判断谓词，不满足时跳过
      if (step.when && !predicateSatisfied(step.when, this.#signal(step.when.key))) continue;
      if (step.kind === 'delay') {
        const waited = await this.#sleep(step.delayMs, execution);
        if (waited !== 'ok') return { ended: waited };
        continue;
      }
      const before = execution.failures.length;
      const outcome = await this.#runActions(execution, step.kind === 'action' ? [step.action] : step.actions);
      if (outcome.ended) return outcome;
      // on_fail 为 abort 且有设备失败：不再执行后面的步骤
      const onFail = step.kind === 'action' ? step.action.on_fail : step.on_fail;
      if (onFail === 'abort' && execution.failures.length > before) return { ended: 'aborted' };
    }
    return {};
  }

  /** 执行一组同时开始的动作（并行组，或单独的一个动作）。返回提前结束的原因，没有则为空 */
  async #runActions(execution: Execution, actions: ActionStep[]): Promise<StepOutcome> {
    const jobs: { deviceId: string; set: Record<string, PropertyValue> }[] = [];
    for (const action of actions) {
      const target = parseTarget(action.target);
      if (!target) continue;
      const deviceIds = target.kind === 'device' ? [target.id] : (this.#deps.device.getGroup(target.id)?.deviceIds ?? []);
      for (const deviceId of deviceIds) jobs.push({ deviceId, set: action.set });
    }
    await Promise.all(jobs.map((job) => this.#runDevice(execution, job.deviceId, job.set)));
    if (execution.cancelled) return { ended: execution.cancelReason };
    if (Date.now() >= execution.deadline) return { ended: 'timeout' };
    return {};
  }

  async #runDevice(execution: Execution, deviceId: string, set: Record<string, PropertyValue>): Promise<void> {
    const recordFailure = (code: string): void => {
      for (const point of Object.keys(set)) execution.failures.push({ deviceId, point, code });
    };
    const first = await this.#controlWithTimeout(deviceId, set);
    execution.attempted += 1;
    if (!first.ok) {
      recordFailure(first.code);
      return;
    }
    await this.#sleep(this.#deps.config.commandSettleMs, execution);
    if (execution.cancelled || Date.now() >= execution.deadline) return;
    if (this.#readBackOk(deviceId, set)) {
      execution.succeeded.add(deviceId);
      return;
    }
    // 第一次回读不一致：对该设备单独再下发一次，再等待，再回读一次
    const second = await this.#controlWithTimeout(deviceId, set);
    if (!second.ok) {
      recordFailure(second.code);
      return;
    }
    await this.#sleep(this.#deps.config.commandSettleMs, execution);
    if (execution.cancelled || Date.now() >= execution.deadline) return;
    if (this.#readBackOk(deviceId, set)) execution.succeeded.add(deviceId);
    else recordFailure('not_effective');
  }

  /** 调用 device.control，限时 3 秒。超时或抛出异常时按适配器出错处理 */
  async #controlWithTimeout(deviceId: string, set: Record<string, PropertyValue>): Promise<ControlResult> {
    let timer: NodeJS.Timeout | undefined;
    const timeout = new Promise<ControlResult>((resolve) => {
      timer = setTimeout(() => resolve({ ok: false, code: 'adapter_error' }), CONTROL_TIMEOUT_MS);
    });
    try {
      return await Promise.race([this.#deps.device.control({ deviceId, set }), timeout]);
    } catch {
      return { ok: false, code: 'adapter_error' };
    } finally {
      if (timer !== undefined) clearTimeout(timer);
    }
  }

  /** 对下发成功的设备回读：set 中的每个功能点，用 device.getState 读取实际值 */
  #readBackOk(deviceId: string, set: Record<string, PropertyValue>): boolean {
    const state = this.#deps.device.getState(deviceId);
    const capability = this.#deps.device.getCapability(deviceId);
    for (const [point, value] of Object.entries(set)) {
      const def = capability?.functionPoints.find((item) => item.name === point);
      const range = def && typeof def.min === 'number' && typeof def.max === 'number' ? def.max - def.min : undefined;
      if (!valuesConsistent(value, state?.values[point]?.value, range)) return false;
    }
    return true;
  }

  /** 等待一段时间。中途被取消，或者到了执行的总时限时提前返回 */
  #sleep(ms: number, execution: Execution): Promise<'ok' | 'cancelled' | 'timeout'> {
    return new Promise((resolve) => {
      const remaining = execution.deadline - Date.now();
      if (remaining <= 0) {
        resolve('timeout');
        return;
      }
      const wake = (): void => {
        clearTimeout(timer);
        execution.wakers.delete(wake);
        resolve('cancelled');
      };
      const timer = setTimeout(() => {
        execution.wakers.delete(wake);
        resolve(Date.now() >= execution.deadline ? 'timeout' : 'ok');
      }, Math.min(ms, remaining));
      execution.wakers.add(wake);
    });
  }

  /** 这次执行涉及的房间 */
  #affectedRooms(directive: Directive): string[] {
    const rooms = new Set<string>();
    const roomOf = (deviceId: string): void => {
      const room = this.#deps.device.getDevice(deviceId)?.room;
      if (room) rooms.add(room);
    };
    if (directive.kind === 'device') {
      roomOf(directive.deviceId);
    } else {
      const loaded = this.#deps.library.loadDoc(directive.sceneId, directive.version || undefined);
      if (loaded.ok) for (const command of this.#deps.library.expandCommands(loaded.doc)) roomOf(command.deviceId);
    }
    return [...rooms];
  }

  #finish(execution: Execution, status: ReceiptStatus, reason: ReceiptReason | undefined): void {
    const directive = execution.directive;
    if (directive.kind === 'scene' && this.#running.get(directive.sceneId) === execution) {
      this.#running.delete(directive.sceneId);
    }
    const finishedAt = Date.now();
    const receipt: ExecutionReceipt = {
      directiveId: execution.directiveId,
      requestId: directive.requestId,
      status,
      reason,
      failures: execution.failures,
      startedAt: execution.startedAt,
      finishedAt,
    };
    this.#deps.log.log(LOG_KIND.execution, {
      directiveId: execution.directiveId,
      requestId: directive.requestId,
      source: directive.source,
      sceneId: directive.kind === 'scene' ? directive.sceneId : undefined,
      deviceId: directive.kind === 'device' ? directive.deviceId : undefined,
      rooms: this.#affectedRooms(directive),
      status,
      reason,
      failures: execution.failures,
      durationMs: finishedAt - execution.startedAt,
    }, directive.memberId);
    for (const listener of this.#listeners) {
      try {
        listener(receipt);
      } catch (error) {
        this.#deps.log.error('处理执行回执时出错', { directiveId: execution.directiveId, error: String((error as Error).message) });
      }
    }
  }
}
