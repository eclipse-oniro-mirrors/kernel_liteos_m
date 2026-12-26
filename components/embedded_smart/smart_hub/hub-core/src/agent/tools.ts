// 16 个工具的名称、参数和处理（05 §4）。Agent 看到的工具名是 smarthub__<工具名>。
// 每个工具的参数用 JSON Schema 描述，并且不接受未定义的参数；结果是一段 JSON 文本。
// 工具的参数里没有成员标识：处理时取当前对话的成员。
import type { ExecutionReceipt, PropertyValue } from '../common/types.ts';
import type { Logger } from '../common/log.ts';
import { LOG_KIND } from '../common/log.ts';
import type { HubConfig } from '../common/config.ts';
import { IdGenerator, ID_PREFIX } from '../common/ids.ts';
import type { Notifier } from '../common/notify.ts';
import type { DeviceModule } from '../device/device-module.ts';
import type { DslModule } from '../dsl/dsl-module.ts';
import type { GateModule } from '../gate/gate-module.ts';
import type { GateReceipt, GateRequest } from '../gate/types.ts';
import type { ProactiveModule } from '../proactive/proactive-module.ts';
import { describeExecution, explainGateReceipt, flagsForCommands, type ActionResultStore, type ToolOutcome } from './intents.ts';
import type { SceneAuthor } from './scene-author.ts';
import type { recordFeedback } from './feedback.ts';

export interface JsonSchema {
  [key: string]: unknown;
}

export interface ToolDefinition {
  name: string;
  description: string;
  inputSchema: JsonSchema;
}

/** 一次工具调用的上下文 */
export interface ToolContext {
  /** 当前对话的成员；没有进行中的对话时为 guest */
  memberId: string;
}

export interface ToolHostDeps {
  device: DeviceModule;
  proactive: ProactiveModule;
  dsl: DslModule;
  gate: GateModule;
  notifier: Notifier;
  logger: Logger;
  sceneAuthor: SceneAuthor;
  results: ActionResultStore;
  ids: IdGenerator;
  config: HubConfig;
  recordFeedback: typeof recordFeedback;
  /** 等待某个请求的执行回执，最多等待 ms 毫秒 */
  waitForReceipt: (requestId: string, ms: number) => Promise<ExecutionReceipt | undefined>;
}

const str = (description: string): JsonSchema => ({ type: 'string', description });
const bool = (description: string): JsonSchema => ({ type: 'boolean', description });
const strArray = (description: string): JsonSchema => ({ type: 'array', items: { type: 'string' }, description });
const obj = (properties: Record<string, JsonSchema>, required: string[] = []): JsonSchema => ({ type: 'object', properties, ...(required.length > 0 ? { required } : {}), additionalProperties: false });

/** 16 个工具的定义 */
export function toolDefinitions(): ToolDefinition[] {
  return [
    { name: 'listDevices', description: '列出设备，以及每台设备可读取的属性和可设置的功能点（含取值范围）。可按房间、类型过滤', inputSchema: obj({ room: str('房间标识，只列出这个房间的设备'), type: str('设备类型，如 light、ac') }) },
    { name: 'listGroups', description: '列出设备组及其包含的设备', inputSchema: obj({}) },
    { name: 'getDeviceState', description: '查询设备的当前状态', inputSchema: obj({ deviceIds: strArray('设备标识的列表') }, ['deviceIds']) },
    { name: 'getSituation', description: '查询情境表中的信号（含上下文），如 room.study.presence、room.study.activity、home.mode', inputSchema: obj({ keys: strArray('信号名的列表；不给出时返回全部信号') }) },
    { name: 'controlDevice', description: '设置一台设备的功能点。不可逆或可能打扰到人时，需要用户确认后带上 confirmed 重新调用', inputSchema: obj({ deviceId: str('设备标识'), set: { type: 'object', description: '要设置的功能点和值', additionalProperties: { type: ['boolean', 'number', 'string'] } }, confirmed: bool('用户已确认执行') }, ['deviceId', 'set']) },
    { name: 'runScene', description: '执行一个已生效的场景', inputSchema: obj({ sceneId: str('场景标识'), confirmed: bool('用户已确认执行') }, ['sceneId']) },
    { name: 'getActionResult', description: '查询一次设备控制或场景执行的最终结果', inputSchema: obj({ requestId: str('执行结果尚未返回时，工具给出的请求编号') }, ['requestId']) },
    { name: 'listScenes', description: '列出场景：标识、名称、状态、触发方式、紧急程度和告知方式', inputSchema: obj({}) },
    { name: 'getScene', description: '读取场景 DSL 的文本', inputSchema: obj({ sceneId: str('场景标识') }, ['sceneId']) },
    { name: 'saveScene', description: '提交场景 DSL（写法见 scene-dsl 技能）。confirmed 表示用户已同意记住这个场景并直接生效，否则保存为草稿', inputSchema: obj({ dsl: str('场景 DSL 的 YAML 文本'), confirmed: bool('用户已同意记住这个场景') }, ['dsl']) },
    { name: 'saveRule', description: '提交一个规则信号的定义（YAML 文本）', inputSchema: obj({ rule: str('规则信号的定义，含 key、name、all，可带 hold') }, ['rule']) },
    { name: 'activateScene', description: '让草稿状态的场景生效', inputSchema: obj({ sceneId: str('场景标识') }, ['sceneId']) },
    { name: 'retireScene', description: '下线一个场景，或放弃一个草稿', inputSchema: obj({ sceneId: str('场景标识') }, ['sceneId']) },
    { name: 'getRecentActions', description: '返回最近 24 小时中枢执行过的动作（提议、仲裁结果、执行结果），用来解释中枢做过什么', inputSchema: obj({ room: str('房间标识，只看与这个房间有关的记录'), limit: { type: 'number', description: '最多返回的条数，默认 20' } }) },
    { name: 'notify', description: '发出通知，不经过仲裁。channel 为 tts（语音播报）或 app（手机提示）', inputSchema: obj({ text: str('通知的文字'), channel: { type: 'string', enum: ['tts', 'app'], description: 'tts 语音播报，app 手机提示' } }, ['text', 'channel']) },
    { name: 'recordFeedback', description: '记录用户对中枢动作的评价', inputSchema: obj({ text: str('用户的原话'), sentiment: { type: 'string', enum: ['positive', 'negative'], description: '评价的倾向' }, room: str('评价针对的房间，能确定时填写') }, ['text', 'sentiment']) },
  ];
}

type Args = Record<string, unknown>;

export class ToolHost {
  readonly #deps: ToolHostDeps;
  readonly #definitions: ToolDefinition[];
  readonly #handlers: Record<string, (args: Args, ctx: ToolContext) => Promise<ToolOutcome> | ToolOutcome>;

  constructor(deps: ToolHostDeps) {
    this.#deps = deps;
    this.#definitions = toolDefinitions();
    const d = deps;
    this.#handlers = {
      listDevices: (args) => ({
        ok: true,
        message: '设备列表',
        devices: d.device.listDevices(args.room ? { room: String(args.room) } : args.type ? { type: String(args.type) } : undefined).map((meta) => {
          const capability = d.device.getCapability(meta.deviceId);
          return {
            deviceId: meta.deviceId,
            name: meta.name,
            type: meta.type,
            room: meta.room,
            online: meta.online,
            properties: capability?.properties ?? [],
            functionPoints: capability?.functionPoints ?? [],
          };
        }),
      }),
      listGroups: () => ({ ok: true, message: '设备组列表', groups: d.device.listGroups() }),
      getDeviceState: (args) => ({
        ok: true,
        message: '设备状态',
        states: (args.deviceIds as string[]).map((deviceId) => {
          const meta = d.device.getDevice(deviceId);
          const values: Record<string, PropertyValue> = {};
          for (const [name, entry] of Object.entries(d.device.getState(deviceId)?.values ?? {})) values[name] = entry.value;
          return { deviceId, name: meta?.name, online: meta?.online ?? false, values };
        }),
      }),
      getSituation: (args) => ({
        ok: true,
        message: '情境表中的信号',
        signals: d.proactive.snapshot(args.keys as string[] | undefined).map((entry) => ({ key: entry.key, value: entry.value, source: entry.source, since: entry.since, updatedAt: entry.updatedAt, confidence: entry.confidence, ...(entry.context ? { context: entry.context } : {}) })),
      }),
      controlDevice: (args, ctx) => this.#control(String(args.deviceId), args.set as Record<string, PropertyValue>, args.confirmed === true, ctx),
      runScene: (args, ctx) => this.#runScene(String(args.sceneId), args.confirmed === true, ctx),
      getActionResult: (args) => {
        const result = d.results.lookup(String(args.requestId));
        if (!result) return { ok: false, code: 'not_found', message: '没有找到这次执行' };
        if (result.status === 'running' || !result.receipt) return { ok: true, code: 'running', message: '仍在执行', requestId: result.requestId };
        return { ok: true, message: describeExecution(result.receipt, this.#deviceName()), requestId: result.requestId, execution: compactReceipt(result.receipt) };
      },
      listScenes: () => d.sceneAuthor.listScenes(),
      getScene: (args) => d.sceneAuthor.getScene(String(args.sceneId)),
      saveScene: (args) => d.sceneAuthor.saveScene(args.dsl, args.confirmed),
      saveRule: (args) => d.sceneAuthor.saveRule(args.rule),
      activateScene: (args) => d.sceneAuthor.activateScene(String(args.sceneId)),
      retireScene: (args) => d.sceneAuthor.retireScene(String(args.sceneId)),
      getRecentActions: (args) => this.#recentActions(args.room ? String(args.room) : undefined, typeof args.limit === 'number' && args.limit > 0 ? Math.floor(args.limit) : 20),
      notify: async (args) => {
        // 通知直接发送，不经过统一仲裁模块
        const result = await d.notifier.send({ text: String(args.text), channel: args.channel as 'tts' | 'app' });
        return result.ok ? { ok: true, message: '通知已发出' } : { ok: false, code: 'notify_failed', message: '通知没有发出' };
      },
      recordFeedback: (args, ctx) => d.recordFeedback(d.proactive, ctx.memberId, args.text, args.sentiment, args.room),
    };
  }

  definitions(): ToolDefinition[] {
    return this.#definitions;
  }

  has(name: string): boolean {
    return Object.hasOwn(this.#handlers, name);
  }

  #deviceName(): (deviceId: string) => string {
    return (deviceId) => this.#deps.device.getDevice(deviceId)?.name ?? deviceId;
  }

  /** controlDevice：source 为 agent，紧急程度为 convenience，不告知 */
  async #control(deviceId: string, set: Record<string, PropertyValue>, confirmed: boolean, ctx: ToolContext): Promise<ToolOutcome> {
    if (typeof set !== 'object' || set === null || Array.isArray(set) || Object.keys(set).length === 0) return { ok: false, code: 'invalid_params', message: 'set 要写出要设置的功能点和值' };
    const commands = [{ deviceId, points: Object.keys(set), set: { ...set } }];
    const request: GateRequest = {
      requestId: this.#deps.ids.next(ID_PREFIX.request),
      source: 'agent',
      memberId: ctx.memberId,
      urgency: 'convenience',
      notify: 'none',
      commands,
      confirmed,
      ...flagsForCommands(commands, (id) => this.#deps.device.getCapability(id)),
    };
    return this.#throughGate(request, undefined);
  }

  /** runScene：紧急程度、告知方式取自场景，设备、功能点和两个标记也取自场景 */
  async #runScene(sceneId: string, confirmed: boolean, ctx: ToolContext): Promise<ToolOutcome> {
    const got = this.#deps.dsl.get(sceneId);
    if (!got.ok) return { ok: false, code: got.code === 'scene_not_found' ? 'scene_not_found' : 'scene_inactive', message: got.code === 'scene_not_found' ? '场景不存在' : '场景尚未生效' };
    if (got.status !== 'active') return { ok: false, code: 'scene_inactive', message: '场景尚未生效' };
    const parts = this.#deps.dsl.sceneRequestParts(sceneId, got.version);
    if (!parts.ok) return { ok: false, code: parts.code, message: '场景尚未生效' };
    const request: GateRequest = {
      requestId: this.#deps.ids.next(ID_PREFIX.request),
      source: 'agent',
      memberId: ctx.memberId,
      sceneId,
      version: parts.version,
      urgency: parts.urgency,
      notify: parts.notify,
      commands: parts.commands,
      irreversible: parts.irreversible,
      touchesPrivacy: parts.touchesPrivacy,
      confirmed,
    };
    return this.#throughGate(request, parts.version);
  }

  /** 提交仲裁：放行后等待执行结果，最多等待 actionWaitMs */
  async #throughGate(request: GateRequest, _version: number | undefined): Promise<ToolOutcome> {
    let receipt: GateReceipt;
    try {
      receipt = await this.#deps.gate.request(request);
    } catch (error) {
      this.#deps.logger.scoped('agent').error('调用统一仲裁模块时出错', { requestId: request.requestId, error: String((error as Error).message) });
      return { ok: false, code: 'gate_error', message: '暂时无法执行' };
    }
    const why = explainGateReceipt(receipt);
    if (why) return { ok: false, code: receipt.decision, reason: receipt.reason, message: why.message, needsUser: why.needsUser };
    this.#deps.results.mark(request.requestId);
    const execution = await this.#deps.waitForReceipt(request.requestId, this.#deps.config.actionWaitMs);
    if (!execution) return { ok: true, code: 'started', message: '已开始执行，结果尚未返回。稍后用 requestId 调用 getActionResult 查询', requestId: request.requestId };
    const text = describeExecution(execution, this.#deviceName());
    return { ok: true, message: receipt.decision === 'downgrade' ? `${text}（告知方式已降低）` : text, requestId: request.requestId, execution: compactReceipt(execution) };
  }

  /** 最近 24 小时类型为 proposal、gate_receipt、execution 的日志记录，按时间倒序 */
  #recentActions(room: string | undefined, limit: number): ToolOutcome {
    const now = Date.now();
    const records = this.#deps.logger.read(now - 24 * 60 * 60 * 1000, now, [LOG_KIND.proposal, LOG_KIND.gateReceipt, LOG_KIND.execution]);
    const related = (data: Record<string, unknown>): boolean => {
      if (!room) return true;
      // 触发依据中带有该房间的房间级信号（room.<房间>.<量>），或者涉及的房间中有这个房间
      if (Object.keys((data.evidence as Record<string, unknown> | undefined) ?? {}).some((key) => key.startsWith(`room.${room}.`))) return true;
      return Array.isArray(data.rooms) && data.rooms.includes(room);
    };
    const actions = records
      .filter((record) => related(record.data))
      .sort((a, b) => b.t - a.t)
      .slice(0, limit)
      .map((record) => ({ t: record.t, kind: record.kind, ...record.data }));
    return { ok: true, message: `最近 24 小时有 ${actions.length} 条记录`, actions };
  }

  /** 调用一个工具。参数已经由 MCP 服务校验过 */
  async invoke(name: string, args: Args, ctx: ToolContext): Promise<ToolOutcome> {
    const handler = this.#handlers[name];
    if (!handler) return { ok: false, code: 'unknown_tool', message: `没有这个工具：${name}` };
    return handler(args, ctx);
  }
}

export function compactReceipt(receipt: ExecutionReceipt): Record<string, unknown> {
  return { status: receipt.status, reason: receipt.reason, failures: receipt.failures, durationMs: receipt.finishedAt - receipt.startedAt };
}

