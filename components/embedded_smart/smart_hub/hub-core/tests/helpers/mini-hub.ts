// 测试用的小型装配：把端侧设备管理、DSL 执行引擎、统一仲裁、主动服务引擎装配在一起（不含 Agent 接入、持续进化和本地接口）。
import path from 'node:path';
import type { ExecutionReceipt, FetchLike } from '../../src/common/types.ts';
import { DEFAULT_CONFIG, type HubConfig } from '../../src/common/config.ts';
import { IdGenerator } from '../../src/common/ids.ts';
import { Logger } from '../../src/common/log.ts';
import { MemberRegistry } from '../../src/common/members.ts';
import { Notifier } from '../../src/common/notify.ts';
import { DeviceModule } from '../../src/device/device-module.ts';
import { DslModule } from '../../src/dsl/dsl-module.ts';
import { GateModule } from '../../src/gate/gate-module.ts';
import type { GateReceipt, GateRequest } from '../../src/gate/types.ts';
import { ProactiveModule } from '../../src/proactive/proactive-module.ts';
import { SimulatedAdapter, type SimulatedFile } from '../../src/device/simulated.ts';
import { DEFAULTS_DIR, makeTempDir } from './harness.ts';
import { nodeFetch } from './node-fetch.ts';

export interface MiniHubOptions {
  /** 覆盖配置中的一项或几项 */
  config?: { [K in keyof HubConfig]?: HubConfig[K] extends object ? Partial<HubConfig[K]> : HubConfig[K] };
  /** 替换模拟设备的描述文件 */
  description?: SimulatedFile;
  /** 模拟适配器重新上报全部状态的间隔 */
  refreshMs?: number;
  /** 发请求时使用的函数，缺省为基于 node:http 的实现 */
  fetch?: FetchLike;
  /** 在统一仲裁模块之前拦截请求；返回 undefined 表示按正常方式仲裁 */
  gateHook?: (request: GateRequest) => Promise<GateReceipt> | undefined;
}

export interface MiniHub {
  dir: string;
  config: HubConfig;
  logger: Logger;
  members: MemberRegistry;
  device: DeviceModule;
  simulated: SimulatedAdapter;
  dsl: DslModule;
  gate: GateModule;
  proactive: ProactiveModule;
  receipts: ExecutionReceipt[];
  gateRequests: GateRequest[];
  dispose(): Promise<void>;
}

export async function startMiniHub(options: MiniHubOptions = {}): Promise<MiniHub> {
  const dir = makeTempDir();
  const config: HubConfig = structuredClone(DEFAULT_CONFIG);
  const override = options.config ?? {};
  for (const [key, value] of Object.entries(override)) {
    const target = config as unknown as Record<string, unknown>;
    if (target[key] && typeof target[key] === 'object') Object.assign(target[key] as object, value);
    else target[key] = value;
  }
  const logger = new Logger(path.join(dir, 'logs'));
  const fetch = options.fetch ?? nodeFetch;
  const members = MemberRegistry.load(dir, DEFAULTS_DIR, logger.scoped('test'));
  const notifier = new Notifier(config, logger.scoped('test'), fetch);
  if (options.description) {
    const fs = await import('node:fs');
    fs.mkdirSync(path.join(dir, 'device'), { recursive: true });
    fs.writeFileSync(path.join(dir, 'device', 'simulated-devices.json'), JSON.stringify(options.description));
  }
  const device = new DeviceModule({
    dataDir: dir,
    defaultsDir: DEFAULTS_DIR,
    config,
    logger,
    adapters: [new SimulatedAdapter({ file: path.join(dir, 'device', 'simulated-devices.json'), defaultsDir: DEFAULTS_DIR, log: logger.scoped('device'), refreshMs: options.refreshMs })],
  });
  const dsl = new DslModule({ dataDir: dir, config, logger, device, notifier, fetchImpl: fetch });
  const ids = new IdGenerator();
  const receipts: ExecutionReceipt[] = [];
  const gateRequests: GateRequest[] = [];
  const gate = new GateModule({
    getCapability: (deviceId) => device.getCapability(deviceId),
    getDevice: (deviceId) => device.getDevice(deviceId),
    members,
    isVulnerable: () => members.isVulnerable(),
    execute: (directive) => {
      dsl.execute(directive);
    },
    log: logger.scoped('gate'),
    ids,
    config,
  });
  const proactive = new ProactiveModule({ config, logger, device, members, fetchImpl: fetch });
  dsl.setProactive(proactive);
  dsl.setGate(gate);
  dsl.setSituationReader(proactive.table.reader);
  gate.setSituationProvider(proactive.table.reader);
  proactive.setGate({
    request: async (request) => {
      gateRequests.push(request);
      const hooked = await options.gateHook?.(request);
      if (hooked) return hooked;
      return gate.request(request);
    },
  });
  proactive.setDsl(dsl);
  dsl.setMemberIds(() => ['guest', ...members.list().map((member) => member.memberId)]);
  dsl.onReceipt((receipt) => {
    receipts.push(receipt);
    gate.onReceipt(receipt);
    proactive.handleReceipt(receipt);
  });

  // 与正式的启动顺序一致：设备管理、DSL 执行引擎、仲裁、主动服务引擎
  await device.start();
  dsl.start();
  gate.reset();
  proactive.start();
  dsl.syncTriggers();

  return {
    dir,
    config,
    logger,
    members,
    device,
    simulated: device.simulated!,
    dsl,
    gate,
    proactive,
    receipts,
    gateRequests,
    async dispose() {
      await proactive.stop();
      await dsl.stop();
      await device.stop();
      await logger.close();
      const fs = await import('node:fs');
      fs.rmSync(dir, { recursive: true, force: true });
    },
  };
}

/** 测试常用的规则：玄关门开着 */
export const HALLWAY_RULE = 'key: hallway_door_open\nname: 玄关门开着\nall:\n  - device.door.hallway.open == true\n';
/** 测试常用的场景：门磁打开后打开玄关灯 */
export const HALLWAY_SCENE = 'id: rule.hallway.light_on\nname: 门开灯亮\ntrigger:\n  segment: hallway_door_open\nsteps:\n  - target: device.light.hallway\n    set: { switch: true }\n';
