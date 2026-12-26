// 控制工具：校验设置值、下发指令、标记执行来源（03 §4.3）。
// 校验顺序：设备不存在 → 离线 → 功能点不存在 → 值不合法。校验通过后才交给适配器。
// 待回传标记用来判断状态变化的来源：指令下发后，有效期内该设备的属性变化记为 hub 引起。
import type { Recorder } from '../common/types.ts';
import { LOG_KIND } from '../common/log.ts';
import type { HubConfig } from '../common/config.ts';
import type { DeviceAdapter } from './adapter.ts';
import type { DeviceRegistry } from './registry.ts';
import type { ControlCode, ControlResult, DeviceCommand, FunctionPointDef } from './types.ts';
import type { PropertyValue } from '../common/types.ts';

/** 待回传标记的有效期比等待设备生效的时间多 3 秒 */
export const SETTLE_GRACE_MS = 3000;

/** 值是否符合功能点的定义：类型一致；数值在 min 到 max 之间；字符串在 values 之中 */
export function valueMatches(point: FunctionPointDef, value: unknown): value is PropertyValue {
  if (value === null || value === undefined) return false;
  switch (point.type) {
    case 'boolean':
      return typeof value === 'boolean';
    case 'number':
      return typeof value === 'number' && Number.isFinite(value) && (point.min === undefined || value >= point.min) && (point.max === undefined || value <= point.max);
    case 'string':
      return typeof value === 'string' && (point.values === undefined || point.values.includes(value));
    default:
      return false;
  }
}

export interface ControlDeps {
  registry: DeviceRegistry;
  /** 按适配器标识找到适配器；适配器没有启动时返回 undefined */
  adapterFor: (adapterId: string) => DeviceAdapter | undefined;
  config: HubConfig;
  log: Recorder;
}

export class DeviceControl {
  readonly #deps: ControlDeps;
  /** 设备标识 → 待回传标记的到期时间 */
  readonly #pending = new Map<string, number>();

  constructor(deps: ControlDeps) {
    this.#deps = deps;
  }

  hasPending(deviceId: string, now: number): boolean {
    const until = this.#pending.get(deviceId);
    if (until === undefined) return false;
    if (now > until) {
      this.#pending.delete(deviceId);
      return false;
    }
    return true;
  }

  /** 设备上报了属性变化之后清除待回传标记 */
  clearPending(deviceId: string): void {
    this.#pending.delete(deviceId);
  }

  /** 只做校验，不下发。返回不通过的原因，通过时返回 null */
  validate(command: DeviceCommand, now: number): ControlCode | null {
    if (!command || typeof command.deviceId !== 'string') return 'unknown_device';
    const meta = this.#deps.registry.getDevice(command.deviceId);
    if (!meta) return 'unknown_device';
    if (!meta.online) return 'offline';
    const capability = this.#deps.registry.getCapability(command.deviceId);
    const points = new Map((capability?.functionPoints ?? []).map((point) => [point.name, point]));
    const set = command.set;
    if (!set || typeof set !== 'object' || Object.keys(set).length === 0) return 'bad_value';
    for (const [name, value] of Object.entries(set)) {
      const point = points.get(name);
      if (!point) return 'unknown_point';
      if (!valueMatches(point, value)) return 'bad_value';
    }
    void now;
    return null;
  }

  async control(command: DeviceCommand): Promise<ControlResult> {
    const now = Date.now();
    const code = this.validate(command, now);
    const finish = (result: ControlResult): ControlResult => {
      this.#deps.log.log(LOG_KIND.deviceControl, { deviceId: command?.deviceId, set: command?.set, ok: result.ok, code: result.code, origin: 'hub' });
      return result;
    };
    if (code) return finish({ ok: false, code });

    const meta = this.#deps.registry.getDevice(command.deviceId)!;
    const adapter = this.#deps.adapterFor(meta.adapter);
    if (!adapter) return finish({ ok: false, code: 'adapter_error' });

    // 为该设备登记待回传标记，有效期到 now + commandSettleMs + 3000
    this.#pending.set(command.deviceId, now + this.#deps.config.commandSettleMs + SETTLE_GRACE_MS);
    try {
      await adapter.send(command.deviceId, { ...command.set });
    } catch (error) {
      this.#pending.delete(command.deviceId);
      this.#deps.log.warn('适配器发送指令时出错', { deviceId: command.deviceId, adapter: meta.adapter, error: String((error as Error).message) });
      return finish({ ok: false, code: 'adapter_error' });
    }
    return finish({ ok: true, code: 'sent' });
  }
}
