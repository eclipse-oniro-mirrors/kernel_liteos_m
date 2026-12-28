// 设备状态库与设备事件（03 §4.2）。
import type { DeviceId, PropertyValue, Recorder } from '../common/types.ts';
import type { DeviceEvent, DeviceState, StateValue } from './types.ts';

export interface StateChange {
  name: string;
  value: PropertyValue;
  prev?: PropertyValue; // 第一次写入时没有旧值
  since: number;
  updatedAt: number;
}

/** 设备状态库：保存每台设备的最新状态 */
export class DeviceStateStore {
  readonly #states = new Map<DeviceId, DeviceState>();

  getState(deviceId: DeviceId): DeviceState | undefined {
    const state = this.#states.get(deviceId);
    return state ? { deviceId: state.deviceId, updatedAt: state.updatedAt, values: { ...state.values } } : undefined;
  }

  /**
   * 写入一次状态上报，返回取值发生变化的属性。
   * allowed 给出时，不在其中的属性被忽略。
   * 值没有变化的属性只更新 updatedAt；值变化的属性写入新值并记下旧值。
   */
  apply(deviceId: DeviceId, values: Record<string, PropertyValue>, allowed: Set<string> | undefined, now: number): StateChange[] {
    let state = this.#states.get(deviceId);
    if (!state) {
      state = { deviceId, values: {}, updatedAt: now };
      this.#states.set(deviceId, state);
    }
    const changed: StateChange[] = [];
    for (const [name, value] of Object.entries(values)) {
      if (allowed && !allowed.has(name)) continue;
      if (value === undefined || value === null || typeof value === 'object') continue;
      const current: StateValue | undefined = state.values[name];
      if (!current) {
        const entry: StateValue = { value, since: now, updatedAt: now };
        state.values[name] = entry;
        changed.push({ name, value, since: now, updatedAt: now });
      } else if (current.value !== value) {
        const entry: StateValue = { value, since: now, updatedAt: now };
        state.values[name] = entry;
        changed.push({ name, value, prev: current.value, since: now, updatedAt: now });
      } else {
        current.updatedAt = now;
      }
    }
    state.updatedAt = now;
    return changed;
  }

  /** 设备有消息但没有状态变化时，只更新最近一次上报的时间 */
  touch(deviceId: DeviceId, now: number): void {
    const state = this.#states.get(deviceId);
    if (state) state.updatedAt = now;
  }

  remove(deviceId: DeviceId): void {
    this.#states.delete(deviceId);
  }
}

export type DeviceEventHandler = (event: DeviceEvent) => void;

/** 设备事件的订阅。订阅函数抛出异常不影响其他订阅者，也不影响发出事件的模块 */
export class DeviceEventBus {
  readonly #handlers = new Set<DeviceEventHandler>();
  readonly #log: Recorder;

  constructor(log: Recorder) {
    this.#log = log;
  }

  /** 订阅设备事件，返回取消订阅的函数 */
  onEvent(callback: DeviceEventHandler): () => void {
    this.#handlers.add(callback);
    return () => {
      this.#handlers.delete(callback);
    };
  }

  emit(event: DeviceEvent): void {
    for (const handler of this.#handlers) {
      try {
        handler(event);
      } catch (error) {
        this.#log.error('处理设备事件时出错', { deviceId: event.deviceId, name: event.name, error: String((error as Error).message) });
      }
    }
  }
}
