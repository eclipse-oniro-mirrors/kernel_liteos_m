// 程序入口：读取启动参数，创建各模块，按顺序启动和停止（02 §2，开发方案 3.3）。
//
// 装配：各模块不直接引用其他模块的实例，统一由这里创建，再通过设置方法交给需要它的模块，
// 因为模块之间有双向依赖。补齐依赖：主动服务引擎启动后，调用 DSL 执行引擎的补齐方法，把规则信号的定义和各场景的触发方式交给它。
// 先登记，后监听：登记 MCP 服务器、放置技能文件和角色说明这三件事，在本地接口开始监听之前完成。
import fs from 'node:fs';
import path from 'node:path';
import type { FetchLike, LogRecord } from './common/types.ts';
import { loadConfig, type HubConfig } from './common/config.ts';
import { IdGenerator } from './common/ids.ts';
import { Logger } from './common/log.ts';
import { MemberRegistry } from './common/members.ts';
import { Notifier } from './common/notify.ts';
import type { DeviceAdapter } from './device/adapter.ts';
import { DeviceModule } from './device/device-module.ts';
import { DslModule } from './dsl/dsl-module.ts';
import { EvolutionModule } from './evolution/evolution-module.ts';
import { AgentModule } from './agent/agent-module.ts';
import { GateModule } from './gate/gate-module.ts';
import { ProactiveModule } from './proactive/proactive-module.ts';
import { startHttpServer, type HttpServer } from './http.ts';
import { SimApi } from './sim/sim-api.ts';
import { VERSION } from './version.ts';

/** 程序版本，写在 /health 的响应中 */
export { VERSION };

export interface HubOptions {
  /** 数据目录，缺省为当前目录下的 hub-data/ */
  dataDir?: string;
  /** 本地接口的监听端口，缺省为 8767；为 0 时由系统分配 */
  port?: number;
  /** OpenDesk 的配置目录。没有给出时不登记 MCP 服务器，也不放置技能文件 */
  configDir?: string;
  /** Agent 的工作目录。没有给出时不放置角色说明 */
  workdir?: string;
  /** 自带的 agent-files 和 defaults 所在的位置。缺省时在程序所在的目录下找 */
  resourceDir?: string;
  /** 覆盖配置中的几项，测试时使用 */
  configOverrides?: Partial<HubConfig>;
  /** 发 HTTP 请求时使用的函数，测试时使用 */
  fetchImpl?: FetchLike;
  /** 适配器列表，缺省只有模拟适配器 */
  adapters?: DeviceAdapter[];
  /** 持续进化模块使用的当前时间和读取日志的函数，测试时使用 */
  now?: () => number;
  readLogs?: (from: number, to: number, kinds?: string[]) => LogRecord[];
}

export interface Hub {
  dataDir: string;
  port: number;
  url: string;
  version: string;
  config: HubConfig;
  logger: Logger;
  members: MemberRegistry;
  notifier: Notifier;
  ids: IdGenerator;
  device: DeviceModule;
  dsl: DslModule;
  gate: GateModule;
  proactive: ProactiveModule;
  agent: AgentModule;
  evolution: EvolutionModule;
  /** 按启动的相反顺序停止各模块，最后把日志缓冲区写入文件 */
  stop(): Promise<void>;
}

/** 在程序所在的目录或它的上一级目录中找一个资源目录（agent-files、defaults） */
export function resolveResourceDir(scriptDir: string, name: string): string {
  const here = path.join(scriptDir, name);
  if (fs.existsSync(here)) return here;
  const up = path.join(scriptDir, '..', name);
  return fs.existsSync(up) ? up : here;
}

/** 启动参数（开发方案 5.1） */
export interface LaunchArgs {
  dataDir: string;
  port: number;
  configDir?: string;
  workdir?: string;
}

export function parseArgs(argv: string[], cwd: string = process.cwd()): LaunchArgs {
  const args: LaunchArgs = { dataDir: path.resolve(cwd, 'hub-data'), port: 8767 };
  const take = (flag: string): string | undefined => {
    const index = argv.indexOf(flag);
    if (index < 0 || index + 1 >= argv.length) return undefined;
    return argv[index + 1];
  };
  const dataDir = take('--data-dir');
  if (dataDir) args.dataDir = path.resolve(cwd, dataDir);
  const port = take('--port');
  if (port) args.port = Number(port);
  const configDir = take('--opendesk-config-dir');
  if (configDir) args.configDir = path.resolve(cwd, configDir);
  const workdir = take('--agent-workdir');
  if (workdir) args.workdir = path.resolve(cwd, workdir);
  return args;
}

/** 创建并启动中枢服务。数据目录无法写入、端口被占用这类问题以异常报告，调用方以非零的退出码结束 */
export async function createHub(options: HubOptions = {}): Promise<Hub> {
  const dataDir = path.resolve(options.dataDir ?? path.join(process.cwd(), 'hub-data'));
  fs.mkdirSync(dataDir, { recursive: true });
  fs.mkdirSync(path.join(dataDir, 'logs'), { recursive: true });
  const scriptDir = options.resourceDir ?? path.dirname(process.argv[1] ?? process.cwd());
  const agentFilesDir = resolveResourceDir(scriptDir, 'agent-files');
  const defaultsDir = resolveResourceDir(scriptDir, 'defaults');

  const logger = new Logger(path.join(dataDir, 'logs'));
  const boot = logger.scoped('hub');
  const config = loadConfig(dataDir, boot);
  if (options.configOverrides) Object.assign(config, options.configOverrides);
  const fetchImpl = options.fetchImpl;
  const members = MemberRegistry.load(dataDir, defaultsDir, boot);
  const notifier = new Notifier(config, logger.scoped('notify'), fetchImpl);
  const ids = new IdGenerator();

  // 按顺序创建模块，排在前面的模块先可用
  const device = new DeviceModule({ dataDir, defaultsDir, config, logger, adapters: options.adapters, fetchImpl });
  const dsl = new DslModule({ dataDir, config, logger, device, notifier, fetchImpl });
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
  const proactive = new ProactiveModule({ config, logger, device, members, fetchImpl });
  const port = options.port ?? 8767;
  const agent = new AgentModule({ config, logger, members, device, proactive, dsl, gate, notifier, port, ids, fetchImpl });
  const evolution = new EvolutionModule({
    dataDir,
    config,
    logger,
    dsl,
    getDevice: (deviceId) => device.getDevice(deviceId),
    getCapability: (deviceId) => device.getCapability(deviceId),
    now: options.now,
    readLogs: options.readLogs,
    requestAgent: async (text) => {
      const outcome = await agent.conversation.request(text, undefined, 'module');
      return outcome.ok ? { ok: true, reply: outcome.reply } : { ok: false, code: outcome.code };
    },
  });

  // 模块之间的装配
  dsl.setProactive(proactive);
  dsl.setGate(gate);
  dsl.setSituationReader(proactive.table.reader);
  dsl.setMemberIds(() => ['guest', ...members.list().map((member) => member.memberId)]);
  gate.setSituationProvider(proactive.table.reader);
  proactive.setGate(gate);
  proactive.setDsl(dsl);
  dsl.onReceipt((receipt) => {
    gate.onReceipt(receipt);
    proactive.handleReceipt(receipt);
    agent.handleReceipt(receipt);
  });

  let http: HttpServer | undefined;
  let sim: SimApi | undefined;
  const stop = async (): Promise<void> => {
    // 按启动的相反顺序停止：先停本地接口和定时器，再停适配器，最后把日志缓冲区写入文件
    try {
      await http?.close();
      sim?.stop();
      sim = undefined;
      await evolution.stop();
      await agent.stop();
      await proactive.stop();
      gate.reset();
      await dsl.stop();
      await device.stop();
    } finally {
      await logger.close();
    }
  };

  try {
    await device.start();
    dsl.start();
    gate.reset();
    proactive.start();
    // 补齐依赖：主动服务引擎启动后，把规则信号的定义和各场景的触发方式交给它
    dsl.syncTriggers();
    await agent.start(options.configDir, options.workdir, agentFilesDir);
    evolution.start();
    // 模拟器接口在设备启动之后订阅设备事件，启动时各设备的初始状态不算作事件
    const simApi = new SimApi({ device, proactive, version: VERSION });
    sim = simApi;
    // 先登记，后监听：上面几步完成之后，本地接口才开始监听，/health 返回就绪
    http = await startHttpServer({
      port,
      log: boot,
      handlers: {
        message: (raw) => agent.handleMessage(raw),
        cancel: () => agent.cancel(),
        mcp: (req, res) => agent.mcp.handle(req, res),
        sim: (req, res, pathname) => simApi.handle(req, res, pathname),
        version: VERSION,
      },
    });
  } catch (error) {
    await stop();
    throw error;
  }
  boot.info('中枢服务已启动', { url: http.url, dataDir });
  return {
    dataDir,
    port: http.port,
    url: http.url,
    version: VERSION,
    config,
    logger,
    members,
    notifier,
    ids,
    device,
    dsl,
    gate,
    proactive,
    agent,
    evolution,
    stop,
  };
}
