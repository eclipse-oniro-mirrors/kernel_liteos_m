// DSL 执行引擎（含场景库）的模块入口（07 §1）：把场景库、执行器和定时器装配起来，
// 并提供主动服务引擎、统一仲裁模块需要的登记和查询接口。
//
// 模块之间不直接引用其他模块的实例：主动服务引擎和统一仲裁模块由 main.ts 创建后，通过设置方法交给本模块。
import type { HubConfig } from '../common/config.ts';
import { IdGenerator, ID_PREFIX } from '../common/ids.ts';
import type { Logger } from '../common/log.ts';
import { Notifier } from '../common/notify.ts';
import type { Directive, FetchLike, NotifyLevel, Recorder, SituationReader, TriggerRegistration } from '../common/types.ts';
import type { DeviceMeta, GroupMeta } from '../device/types.ts';
import type { GateReceipt, GateRequest } from '../gate/types.ts';
import { compileRule, compileScene, type CompileContext, type CompileResult, type CompiledScene } from './compiler.ts';
import { SceneExecutor, type ExecutorDevice, type ReceiptListener } from './executor.ts';
import { SceneLibrary, type OpResult, type SceneIndexEntry, type SceneSummary, type SubmitActor } from './library.ts';
import type { RuleDef, SceneDoc } from './schema.ts';
import { SceneScheduler } from './scheduler.ts';

/** 主动服务引擎提供给本模块的接口 */
export interface ProactiveHooks {
  setRules(rules: RuleDef[]): void;
  registerTrigger(registration: TriggerRegistration, notify: NotifyLevel): void;
  unregisterTrigger(sceneId: string): void;
}

/** 统一仲裁模块提供给本模块的接口 */
export interface GateHooks {
  request(request: GateRequest): Promise<GateReceipt>;
}

/** 本模块需要的设备接口：查询、静态检查用到的设备信息，以及执行器的控制和回读 */
export interface DslDevice extends ExecutorDevice {
  listDevices(): DeviceMeta[];
}

export interface DslModuleOptions {
  dataDir: string;
  config: HubConfig;
  logger: Logger;
  device: DslDevice;
  notifier: Notifier;
  /** 执行器发出告知时使用的请求函数，缺省为全局的 fetch */
  fetchImpl?: FetchLike;
}

export class DslModule {
  readonly log: Recorder;
  readonly library: SceneLibrary;
  readonly executor: SceneExecutor;
  readonly scheduler: SceneScheduler;
  readonly #config: HubConfig;
  readonly #device: DslDevice;
  readonly #fetch: FetchLike | undefined;
  readonly #ids = new IdGenerator();
  #proactive: ProactiveHooks | undefined;
  #gate: GateHooks | undefined;
  #situation: SituationReader | undefined;
  #memberIds: () => string[] = () => ['guest'];
  #unsubscribe: (() => void)[] = [];

  constructor(options: DslModuleOptions) {
    this.log = options.logger.scoped('dsl');
    this.#config = options.config;
    this.#fetch = options.fetchImpl;
    this.#device = options.device;
    this.library = new SceneLibrary({ dataDir: options.dataDir, log: this.log, context: () => this.compileContext() });
    this.executor = new SceneExecutor({
      library: this.library,
      device: options.device,
      notifier: new Notifier(options.config, this.log, this.#fetch),
      log: this.log,
      ids: this.#ids,
      config: options.config,
      situation: () => this.#situation,
    });
    this.scheduler = new SceneScheduler({
      library: this.library,
      log: this.log,
      onDue: (scene) => void this.#submitScheduled(scene),
    });
  }

  // ---- 装配 ----

  setProactive(hooks: ProactiveHooks): void {
    this.#proactive = hooks;
  }

  setGate(hooks: GateHooks): void {
    this.#gate = hooks;
  }

  /** 设置读取情境的函数，执行前置条件和 when 时使用 */
  setSituationReader(reader: SituationReader): void {
    this.#situation = reader;
  }

  /** 设置成员标识的来源，静态检查成员位置的信号时使用 */
  setMemberIds(source: () => string[]): void {
    this.#memberIds = source;
  }

  /** 读取场景库，订阅场景库的变化 */
  start(): void {
    this.library.load();
    this.#unsubscribe.push(
      this.library.onChange((sceneId) => this.#syncTrigger(sceneId)),
      this.library.onRulesChanged((rules) => this.#proactive?.setRules(rules)),
    );
    this.scheduler.start();
  }

  /** 主动服务引擎启动后调用：把规则信号的定义和各场景的触发方式交给它 */
  syncTriggers(): void {
    this.#proactive?.setRules(this.library.listRules());
    for (const scene of this.library.list()) this.#syncTrigger(scene.sceneId);
  }

  async stop(): Promise<void> {
    this.scheduler.stop();
    for (const unsubscribe of this.#unsubscribe) unsubscribe();
    this.#unsubscribe = [];
    this.executor.stop();
  }

  /** 生效版本变化时向主动服务引擎重新登记触发方式；场景下线或没有分段触发时注销 */
  #syncTrigger(sceneId: string): void {
    const proactive = this.#proactive;
    if (!proactive) return;
    const entry = this.library.getEntry(sceneId);
    const loaded = entry && entry.status === 'active' && entry.current > 0 ? this.library.loadDoc(sceneId, entry.current) : undefined;
    const segment = loaded?.ok ? loaded.doc.trigger.segment : undefined;
    if (!loaded?.ok || !segment) {
      proactive.unregisterTrigger(sceneId);
      return;
    }
    proactive.registerTrigger({
      sceneId,
      version: loaded.version,
      urgency: loaded.doc.urgency,
      segment,
      phase: loaded.doc.trigger.phase ?? 'enter',
      cooldownMs: this.#config.sceneCooldownMs,
    }, loaded.doc.notify);
  }

  async #submitScheduled(scene: SceneSummary): Promise<void> {
    if (!this.#gate) return;
    const parts = this.sceneRequestParts(scene.sceneId, scene.current);
    if (!parts.ok) return;
    await this.#gate.request({
      requestId: this.#ids.next(ID_PREFIX.request),
      source: 'schedule',
      sceneId: scene.sceneId,
      version: scene.current,
      urgency: parts.urgency,
      notify: parts.notify,
      commands: parts.commands,
      irreversible: parts.irreversible,
      touchesPrivacy: parts.touchesPrivacy,
      confirmed: false,
    });
  }

  // ---- 静态检查和场景库 ----

  /** 静态检查时要查的东西 */
  compileContext(): CompileContext {
    return {
      listDevices: () => this.#device.listDevices(),
      getCapability: (deviceId) => this.#device.getCapability(deviceId),
      getGroup: (groupId) => this.#device.getGroup(groupId),
      memberIds: () => this.#memberIds(),
      rules: () => new Map(this.library.listRules().map((rule) => [rule.key, rule])),
      activeScenes: () =>
        this.library
          .list()
          .filter((scene) => scene.status === 'active' && scene.current > 0)
          .map((scene) => ({ sceneId: scene.sceneId, conflictSet: scene.conflictSet })),
    };
  }

  compileScene(dslText: string): CompileResult<CompiledScene> {
    return compileScene(dslText, this.compileContext());
  }

  compileRule(ruleText: string): CompileResult<RuleDef> {
    return compileRule(ruleText, this.compileContext());
  }

  submit(dslText: string, actor: SubmitActor, activate: boolean) {
    return this.library.submit(dslText, actor, activate);
  }

  submitRule(ruleText: string) {
    return this.library.submitRule(ruleText);
  }

  activate(id: string) {
    return this.library.activate(id);
  }

  retire(id: string) {
    return this.library.retire(id);
  }

  rollback(id: string) {
    return this.library.rollback(id);
  }

  get(id: string, version?: number) {
    return this.library.get(id, version);
  }

  list(): SceneSummary[] {
    return this.library.list();
  }

  getGroup(groupId: string): GroupMeta | undefined {
    return this.#device.getGroup(groupId);
  }

  getEntry(id: string): SceneIndexEntry | undefined {
    return this.library.getEntry(id);
  }

  loadDoc(id: string, version?: number) {
    return this.library.loadDoc(id, version);
  }

  getRule(key: string): RuleDef | undefined {
    return this.library.getRule(key);
  }

  listRules(): RuleDef[] {
    return this.library.listRules();
  }

  /** 把设备组展开，列出场景设置的每一对“设备 × 功能点” */
  resolve(doc: SceneDoc): string[] {
    return this.library.resolve(doc);
  }

  /** 场景设置的设备和功能点，按设备归并 */
  expandCommands(doc: SceneDoc) {
    return this.library.expandCommands(doc);
  }

  /** 场景设置的功能点中是否有一个涉及摄像或麦克风 */
  touchesPrivacy(doc: SceneDoc): boolean {
    for (const command of this.library.expandCommands(doc)) {
      const capability = this.#device.getCapability(command.deviceId);
      if (command.points.some((point) => capability?.functionPoints.find((item) => item.name === point)?.privacy)) return true;
    }
    return false;
  }

  /** 组装仲裁请求时需要的场景信息：紧急程度、告知方式、涉及的设备和功能点、两个标记 */
  sceneRequestParts(sceneId: string, version = 0): OpResult<{ urgency: SceneDoc['urgency']; notify: SceneDoc['notify']; commands: { deviceId: string; points: string[] }[]; irreversible: boolean; touchesPrivacy: boolean; version: number }> {
    const loaded = this.library.loadDoc(sceneId, version || undefined);
    if (!loaded.ok) return loaded;
    const entry = this.library.getEntry(sceneId);
    const doc = loaded.doc;
    return {
      ok: true,
      urgency: doc.urgency,
      notify: doc.notify,
      commands: this.library.expandCommands(doc),
      irreversible: entry?.confirmRequired ?? false,
      touchesPrivacy: this.touchesPrivacy(doc),
      version: loaded.version,
    };
  }

  // ---- 执行器 ----

  /** 开始执行，不等待执行完成。返回指令编号 */
  execute(directive: Directive): string {
    return this.executor.execute(directive);
  }

  onReceipt(callback: ReceiptListener): () => void {
    return this.executor.onReceipt(callback);
  }
}
