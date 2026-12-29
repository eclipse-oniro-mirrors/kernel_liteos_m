/**
 * 本地接口：中枢内的其他模块（语音唤醒、主动服务等）都通过这几个接口使用 Agent。
 *
 *   GET  /health                          Agent 是否就绪
 *   POST /message   {text}                发送一句话，等 Agent 回答完毕后返回 {ok, reply}
 *   POST /message   {text, stream: true}  同上，但边执行边推送过程，见下文
 *   POST /cancel                          中止当前这次回答
 *   POST /permission {id, reply}          回答 Agent 的许可请求：reply 为 once、always、reject
 *   POST /question   {id, answers | reject} 回答 Agent 的提问：answers 是每个问题选中的选项；reject 表示不回答
 *
 * 另有两个查询 OneConnect 设备的只读接口，路径都以 /oneconnect/ 开头，由 oneconnect/OneConnectRoutes.ets 处理：
 *   GET  /oneconnect/devices              已接入的设备和各自的在线状态
 *   GET  /oneconnect/events?since=<序号>   序号之后的设备上报（有人经过、唤醒上报）
 *
 * 接口只监听 127.0.0.1:8766。请求被转给上游 OpenDesk 自带的 HTTP 服务（127.0.0.1:4096）。
 *
 * 流式回答的响应是一串事件，每个事件一行 data: {...}，按发生的先后排列：
 *   status     {status}                   这一轮的状态：busy、retry（带 attempt、message）、aborted、idle
 *   reasoning  {delta}                    思考内容，每次一小段
 *   tool       {tool, callId, status, title, input, output, error, sessionId}
 *                                          一次工具调用的状态变化：pending、running、completed、error
 *   delta      {delta, messageId}         回答文字，每次一小段；messageId 区分它属于哪一条消息
 *   permission / question                 Agent 请求许可、向用户提问，等待调用方用 /permission、/question 回答
 *   ping                                  没有内容，上游每来一次心跳就转发一条，用来确认调用方还在
 *   error      {message}
 *   done       {ok, reply, error, messageId, events}   最后一个事件，随后连接关闭
 *
 * 过程来自上游的事件流（GET /event）。壳子与上游之间一直保持一条事件流连接，Agent 回答期间的
 * 工具调用、思考、逐段文字都从这条连接到达，再转给调用方；最终回答仍以"等待整轮结束"的接口为准。
 *
 * 许可请求和提问必须有人回答，否则 Agent 会停下来等（上游最多等 5 分钟）。只有流式回答的调用方
 * 能收到它们；其余情况（非流式的 /message、调用方中途断开）没有人能回答，壳子直接替它拒绝。
 */
import { socket } from '@kit.NetworkKit';
import { http } from '@kit.NetworkKit';
import { util } from '@kit.ArkTS';
import { hilog } from '@kit.PerformanceAnalysisKit';
import { BusinessError } from '@kit.BasicServicesKit';
import { AGENT_BASE_URL, AGENT_PORT } from './AgentProcess';
import { DeviceService } from '../oneconnect/DeviceService';
import type { OneConnectReply } from '../oneconnect/OneConnectRoutes';
import { handleOneConnectRequest } from '../oneconnect/OneConnectRoutes';

const TAG = 'HubGateway';
const DOMAIN = 0x1201;
/** 本地接口的监听端口 */
export const GATEWAY_PORT = 8766;
/** 单个请求体的大小上限 */
const MAX_REQUEST_BYTES = 64 * 1024;
/** 一次回答可能包含多次模型调用，等待上限放宽到 5 分钟 */
const UPSTREAM_READ_TIMEOUT_MS = 300000;
/** 事件流断开后的最长重连间隔（秒） */
const EVENT_RECONNECT_MAX_S = 30;
/**
 * 上游每 10 秒发一次心跳。连接刚建立的头几秒里订阅不一定已经生效，
 * 收到第一次心跳才能确定这一轮的过程事件不会漏，所以流式请求最多等这么久
 */
const EVENT_READY_TIMEOUT_MS = 15000;
/** 回答已经出来之后，留给剩余过程事件到达的时间 */
const EVENT_DRAIN_MS = 1000;
/**
 * 保险措施：上游如果对新建会话后发来的第一句话返回 404（会话还没有准备好），稍等后重发。
 * 只对新建会话后的第一句话重试，最多的重试次数和每次的间隔如下；其余情况下的 404 照旧报告给调用方
 */
const FRESH_SESSION_RETRIES = 5;
const FRESH_SESSION_RETRY_DELAY_MS = 1000;
/** 发给上游事件流的请求 */
const EVENT_REQUEST = `GET /event HTTP/1.1\r\nHost: 127.0.0.1:${AGENT_PORT}\r\n` +
  'Accept: text/event-stream\r\n\r\n';
/** 流式响应的响应头。没有内容长度，连接关闭时响应结束 */
const STREAM_HEAD = 'HTTP/1.1 200 OK\r\n' +
  'Content-Type: text/event-stream; charset=utf-8\r\n' +
  'Cache-Control: no-cache\r\n' +
  'Connection: close\r\n\r\n';

/** POST /message 的请求体 */
interface MessageBody {
  text?: string;
  stream?: boolean;
}

interface TextPart {
  type: string;
  text: string;
}

/** 发给上游的消息格式 */
interface MessageRequest {
  parts: TextPart[];
}

interface UpstreamSession {
  id: string;
}

interface UpstreamPart {
  type?: string;
  text?: string;
}

interface UpstreamMessageInfo {
  id?: string;
}

interface UpstreamMessage {
  info?: UpstreamMessageInfo;
  parts?: UpstreamPart[];
  error?: string;
}

/** 上游事件流里的一条事件，只列出本接口用到的字段 */
interface BusEvent {
  type?: string;
  properties?: EventProperties;
}

interface EventProperties {
  id?: string;
  /** 许可请求、提问被回答后，上游发来的事件用它指明是哪一条 */
  requestID?: string;
  sessionID?: string;
  status?: EventStatus;
  part?: EventPart;
  info?: EventMessageInfo;
  messageID?: string;
  partID?: string;
  field?: string;
  delta?: string;
  error?: string;
  /** 许可请求的内容 */
  permission?: string;
  patterns?: string[];
  metadata?: Record<string, string>;
  /** Agent 向用户提的问题 */
  questions?: EventQuestion[];
}

interface EventQuestion {
  question?: string;
  header?: string;
  multiple?: boolean;
  options?: EventQuestionOption[];
}

interface EventQuestionOption {
  label?: string;
  description?: string;
}

/** POST /permission 的请求体 */
interface PermissionBody {
  id?: string;
  reply?: string;
}

/** 发给上游的许可回答 */
interface PermissionReply {
  reply: string;
  message?: string;
}

/** POST /question 的请求体 */
interface QuestionBody {
  id?: string;
  /** 每个问题的回答：一组选项名称；为空或带 reject 时表示不回答 */
  answers?: string[][];
  reject?: boolean;
}

/** 发给上游的提问回答 */
interface QuestionReply {
  answers: string[][];
}

interface EventMessageInfo {
  id?: string;
  role?: string;
}

interface EventStatus {
  type?: string;
  attempt?: number;
  message?: string;
}

interface EventPart {
  id?: string;
  messageID?: string;
  type?: string;
  text?: string;
  callID?: string;
  tool?: string;
  state?: ToolState;
}

interface ToolState {
  status?: string;
  input?: Record<string, Object>;
  title?: string;
  output?: string;
  error?: string;
}

interface HealthBody {
  ok: boolean;
  state: string;
  busy: boolean;
}

interface ReplyBody {
  ok: boolean;
  reply: string;
}

interface ErrorBody {
  ok: boolean;
  error: string;
}

/** 推送给调用方的一条过程事件；用不到的字段不输出 */
class StreamEvent {
  type: string = '';
  status?: string;
  attempt?: number;
  message?: string;
  delta?: string;
  messageId?: string;
  tool?: string;
  callId?: string;
  title?: string;
  input?: string;
  output?: string;
  error?: string;
  sessionId?: string;
  /** permission、question 事件的原始内容 */
  properties?: EventProperties;
  ok?: boolean;
  reply?: string;
  events?: number;
}

/** 上游对一句话的最终回答 */
class TurnResult {
  reply: string = '';
  messageId: string = '';
}

function sleep(ms: number): Promise<void> {
  return new Promise<void>((resolve: (value: void) => void): void => {
    setTimeout((): void => {
      resolve();
    }, ms);
  });
}

/** 在字节数组里查找一个字节序列，返回起始位置；找不到返回 -1 */
function findBytes(data: Uint8Array, pattern: number[], from: number): number {
  const last: number = data.length - pattern.length;
  for (let i = Math.max(from, 0); i <= last; i++) {
    let matched: boolean = true;
    for (let j = 0; j < pattern.length; j++) {
      if (data[i + j] !== pattern[j]) {
        matched = false;
        break;
      }
    }
    if (matched) {
      return i;
    }
  }
  return -1;
}

function concatBytes(head: Uint8Array, tail: Uint8Array): Uint8Array {
  const merged: Uint8Array = new Uint8Array(head.length + tail.length);
  merged.set(head, 0);
  merged.set(tail, head.length);
  return merged;
}

/** 字节转文字。只用于响应头、分块长度这类纯 ASCII 的内容 */
function bytesToText(data: Uint8Array): string {
  let text: string = '';
  for (let i = 0; i < data.length; i++) {
    text += String.fromCharCode(data[i]);
  }
  return text;
}

/**
 * 上游事件流的数据解析。上游的响应是分块传输的，每个分块里又可能有多个事件、或者只有半个事件，
 * 这里把两者都还原：取出完整的事件，没收到完整的部分留到下一次。
 */
class EventStreamParser {
  private headerDone: boolean = false;
  private chunked: boolean = false;
  /** 收到但还没解析的字节 */
  private raw: Uint8Array = new Uint8Array(0);
  /** 已经从分块里取出、但还没按事件切开的数据 */
  private body: Uint8Array = new Uint8Array(0);
  private decoder: util.TextDecoder = new util.TextDecoder('utf-8');

  /** 送入新收到的字节，返回其中已经完整的事件（JSON 文本） */
  push(data: Uint8Array): string[] {
    this.raw = concatBytes(this.raw, data);
    if (!this.headerDone && !this.readHeader()) {
      return [];
    }
    this.body = concatBytes(this.body, this.takeBody());
    return this.takeEvents();
  }

  /** 响应头已经完整时返回 true */
  private readHeader(): boolean {
    const headerEnd: number = findBytes(this.raw, [13, 10, 13, 10], 0);
    if (headerEnd < 0) {
      return false;
    }
    const head: string = bytesToText(this.raw.slice(0, headerEnd)).toLowerCase();
    this.chunked = head.indexOf('transfer-encoding: chunked') >= 0;
    this.raw = this.raw.slice(headerEnd + 4);
    this.headerDone = true;
    return true;
  }

  /** 取出响应正文中的数据。分块格式：一行十六进制长度、回车换行、该长度的数据、回车换行，反复；长度为 0 表示结束 */
  private takeBody(): Uint8Array {
    if (!this.chunked) {
      const all: Uint8Array = this.raw;
      this.raw = new Uint8Array(0);
      return all;
    }
    let out: Uint8Array = new Uint8Array(0);
    let pos: number = 0;
    while (true) {
      const lineEnd: number = findBytes(this.raw, [13, 10], pos);
      if (lineEnd < 0) {
        break;
      }
      const size: number = Number.parseInt(bytesToText(this.raw.slice(pos, lineEnd)), 16);
      if (!(size > 0)) {
        pos = this.raw.length;
        break;
      }
      const end: number = lineEnd + 2 + size + 2;
      if (this.raw.length < end) {
        break;
      }
      out = concatBytes(out, this.raw.slice(lineEnd + 2, lineEnd + 2 + size));
      pos = end;
    }
    this.raw = this.raw.slice(pos);
    return out;
  }

  /** 取出已经完整的事件。一个事件以空行结束，内容在以 data: 开头的行里 */
  private takeEvents(): string[] {
    const events: string[] = [];
    while (true) {
      const frameEnd: number = findBytes(this.body, [10, 10], 0);
      if (frameEnd < 0) {
        break;
      }
      // 等一个事件完整了再转成文字，中文不会被从中间切开
      const frame: string = this.decoder.decodeToString(this.body.slice(0, frameEnd));
      this.body = this.body.slice(frameEnd + 2);
      const lines: string[] = frame.split('\n');
      let payload: string = '';
      for (const line of lines) {
        if (line.startsWith('data:')) {
          payload += line.slice(5).trim();
        }
      }
      if (payload.length > 0) {
        events.push(payload);
      }
    }
    return events;
  }
}

/**
 * 与上游事件流的连接。用原始 TCP 而不是 HTTP 接口，是因为这条连接要一直保持、数据到了就要立刻交出来。
 * 断开后自动重连；上游重启后由外部调用 reconnect() 立即重连。
 */
class UpstreamEventStream {
  private client: socket.TCPSocket | undefined = undefined;
  private parser: EventStreamParser | undefined = undefined;
  private stopped: boolean = false;
  /** 连续重连的次数，决定下一次重连前等待多久 */
  private retries: number = 0;
  /** 待执行的重连定时器；没有时为 -1 */
  private timer: number = -1;
  /** 本次连接上收到的心跳数 */
  private heartbeats: number = 0;
  /** 收到一条过程事件 */
  onEvent: (raw: string) => void = (): void => {
  };

  /** 建立连接；之后断了会自动重连，直到 close() */
  open(): void {
    this.stopped = false;
    this.reopen();
  }

  close(): void {
    this.stopped = true;
    this.cancelReconnect();
    this.dropClient();
  }

  /** 上游刚重启：丢掉旧连接，立即重新连接 */
  reconnect(): void {
    if (this.stopped) {
      return;
    }
    this.cancelReconnect();
    this.retries = 0;
    this.reopen();
  }

  /** 是否已经能收到过程事件。收到第一次心跳才算，原因见 EVENT_READY_TIMEOUT_MS 的说明 */
  isReady(): boolean {
    return this.client !== undefined && this.heartbeats > 0;
  }

  /** 等到能收到过程事件为止；超时返回 false */
  async waitReady(timeoutMs: number): Promise<boolean> {
    const deadline: number = Date.now() + timeoutMs;
    while (!this.isReady()) {
      if (Date.now() >= deadline) {
        return false;
      }
      await sleep(100);
    }
    return true;
  }

  private reopen(): void {
    this.connect().catch((e: Error): void => {
      hilog.error(DOMAIN, TAG, `事件流连接异常：${e.message}`);
    });
  }

  private async connect(): Promise<void> {
    if (this.stopped) {
      return;
    }
    // 任何时刻只保留一条连接：两条连接收到的数据会混在一起，事件就全部作废
    this.dropClient();
    const client: socket.TCPSocket = socket.constructTCPSocketInstance();
    this.client = client;
    this.parser = new EventStreamParser();
    this.heartbeats = 0;
    client.on('message', (info: socket.SocketMessageInfo): void => {
      this.onData(info);
    });
    client.on('close', (): void => {
      this.onDropped(client, '连接被关闭');
    });
    client.on('error', (err: BusinessError): void => {
      this.onDropped(client, `连接出错 ${err.code}`);
    });
    const peer: socket.NetAddress = { address: '127.0.0.1', port: AGENT_PORT, family: 1 };
    const target: socket.TCPConnectOptions = { address: peer, timeout: 5000 };
    try {
      await client.connect(target);
      await client.send({ data: EVENT_REQUEST });
    } catch (e) {
      this.onDropped(client, `连接失败：${(e as Error).message}`);
    }
  }

  /** 关闭当前连接，不重连 */
  private dropClient(): void {
    const client: socket.TCPSocket | undefined = this.client;
    this.client = undefined;
    this.heartbeats = 0;
    if (client !== undefined) {
      this.release(client);
      client.close().catch((): void => {
      });
    }
  }

  private release(client: socket.TCPSocket): void {
    try {
      client.off('message');
      client.off('close');
      client.off('error');
    } catch (e) {
      // 连接可能已经断开
    }
  }

  /** 连接断开：当前连接作废，稍后重连 */
  private onDropped(client: socket.TCPSocket, reason: string): void {
    if (this.client !== client) {
      return;
    }
    this.dropClient();
    if (this.stopped) {
      return;
    }
    this.retries = Math.min(this.retries + 1, EVENT_RECONNECT_MAX_S);
    hilog.warn(DOMAIN, TAG, `过程事件流断开（${reason}），${this.retries} 秒后重连`);
    // 只保留这一个待执行的重连；之前排定的重连要取消，否则会多连出一条连接
    this.cancelReconnect();
    this.timer = setTimeout((): void => {
      this.timer = -1;
      this.reopen();
    }, this.retries * 1000);
  }

  private cancelReconnect(): void {
    if (this.timer >= 0) {
      clearTimeout(this.timer);
      this.timer = -1;
    }
  }

  private onData(info: socket.SocketMessageInfo): void {
    const parser: EventStreamParser | undefined = this.parser;
    if (parser === undefined || this.client === undefined) {
      return;
    }
    const events: string[] = parser.push(new Uint8Array(info.message));
    for (const raw of events) {
      if (raw.indexOf('"server.heartbeat"') >= 0) {
        this.heartbeats++;
        if (this.heartbeats === 1) {
          this.retries = 0;
          hilog.info(DOMAIN, TAG, '已接上上游的过程事件流');
        }
        // 心跳也交出去：壳子借它定期确认调用方还在，不在了就不再替它等着
        this.onEvent(raw);
        continue;
      }
      if (raw.indexOf('"server.connected"') >= 0) {
        continue;
      }
      this.onEvent(raw);
    }
  }
}

/**
 * 一轮对话的过程收集：把上游事件整理成给调用方的事件。
 * 上游会重复发同一条工具状态，增量事件里也不带"这是思考还是回答"，
 * 这两件事在这里处理，调用方拿到的就是干净的、不重复的过程。
 */
class TurnTracker {
  /** 已经发过的工具状态，键为 消息编号:调用编号:状态 */
  private sentTools: Set<string> = new Set<string>();
  /** 每个工具调用最近一次发出时的参数，键为调用编号 */
  private sentInputs: Map<string, string> = new Map<string, string>();
  /** 每条消息是用户说的还是 Agent 说的，键为消息编号 */
  private roles: Map<string, string> = new Map<string, string>();
  /** 每个部件的种类（文字、思考、工具）。上游的增量事件不带种类，靠这里记住 */
  private partTypes: Map<string, string> = new Map<string, string>();
  /** 每个文字部件已经发给调用方的内容 */
  private sentText: Map<string, string> = new Map<string, string>();
  /** 已经发给调用方的事件数 */
  count: number = 0;
  /** 是否收到"本轮结束" */
  idle: boolean = false;
  /** 还在等回答的许可请求和提问：编号 → 种类（permission、question） */
  pending: Map<string, string> = new Map<string, string>();
  private sessionId: string;
  private sink: (event: StreamEvent) => void;

  constructor(sessionId: string, sink: (event: StreamEvent) => void) {
    this.sessionId = sessionId;
    this.sink = sink;
  }

  /** 等到"本轮结束"的事件到达；超时就不再等 */
  async waitIdle(timeoutMs: number): Promise<void> {
    const deadline: number = Date.now() + timeoutMs;
    while (!this.idle && Date.now() < deadline) {
      await sleep(20);
    }
  }

  onEvent(raw: string): void {
    let event: BusEvent;
    try {
      event = JSON.parse(raw) as BusEvent;
    } catch (e) {
      return;
    }
    const props: EventProperties | undefined = event.properties;
    const type: string = event.type ?? '';
    if (props === undefined) {
      return;
    }
    // 子任务的工具调用也属于这一轮的过程，照常转发；思考和回答文字只取主会话的
    const own: boolean = props.sessionID === undefined || props.sessionID === this.sessionId;
    if (type === 'session.status' && own) {
      this.onStatus(props);
    } else if (type === 'message.updated' && own && props.info !== undefined) {
      this.roles.set(props.info.id ?? '', props.info.role ?? '');
    } else if (type === 'message.part.updated' && props.part !== undefined) {
      this.onPart(props.part, own, props.sessionID ?? '');
    } else if (type === 'message.part.delta' && own) {
      this.onDelta(props);
    } else if (type === 'session.error' && own) {
      const failed: StreamEvent = new StreamEvent();
      failed.type = 'error';
      failed.message = props.error ?? 'Agent 回答出错';
      this.send(failed);
    } else if (type === 'session.aborted' && own) {
      this.idle = true;
      this.sendStatus('aborted');
    } else if (type === 'permission.asked' || type === 'question.asked') {
      const kind: string = type === 'permission.asked' ? 'permission' : 'question';
      const asked: StreamEvent = new StreamEvent();
      asked.type = kind;
      asked.properties = props;
      this.send(asked);
      this.pending.set(props.id ?? '', kind);
    } else if (type === 'permission.replied' || type === 'question.replied' || type === 'question.rejected') {
      this.settled(props.requestID ?? props.id ?? '');
    } else if (type === 'server.heartbeat') {
      // 不计入事件数：它只是说明双方都还在
      const ping: StreamEvent = new StreamEvent();
      ping.type = 'ping';
      this.sink(ping);
    }
  }

  /** 一条许可请求或提问已经有了回答 */
  settled(id: string): void {
    this.pending.delete(id);
  }

  private sendStatus(status: string): void {
    const event: StreamEvent = new StreamEvent();
    event.type = 'status';
    event.status = status;
    this.send(event);
  }

  private onStatus(props: EventProperties): void {
    const status: EventStatus | undefined = props.status;
    const kind: string = status?.type ?? '';
    if (kind === 'busy' || kind === 'idle') {
      this.idle = kind === 'idle';
      this.sendStatus(kind);
    } else if (kind === 'retry') {
      const event: StreamEvent = new StreamEvent();
      event.type = 'status';
      event.status = 'retry';
      event.attempt = status?.attempt;
      event.message = status?.message;
      this.send(event);
    }
  }

  private onPart(part: EventPart, own: boolean, sessionId: string): void {
    const partId: string = part.id ?? '';
    const kind: string = part.type ?? '';
    if (own && partId.length > 0) {
      this.partTypes.set(partId, kind);
    }
    if (kind === 'tool') {
      this.onTool(part, partId, sessionId);
      return;
    }
    if (!own || (kind !== 'text' && kind !== 'reasoning')) {
      return;
    }
    // 用户那句话的回显不是 Agent 的输出，不推送
    if (this.roles.get(part.messageID ?? '') === 'user') {
      return;
    }
    // 这类事件带的是到目前为止的完整内容，只补发比上次多出来的部分
    const text: string = part.text ?? '';
    const previous: string = this.sentText.get(partId) ?? '';
    if (text.length > previous.length && text.startsWith(previous)) {
      this.sendText(kind, partId, part.messageID ?? '', text.slice(previous.length));
    }
  }

  private onTool(part: EventPart, partId: string, sessionId: string): void {
    const state: ToolState | undefined = part.state;
    const status: string = state?.status ?? '';
    if (status.length === 0) {
      return;
    }
    const callId: string = part.callID ?? partId;
    const key: string = `${part.messageID ?? ''}:${callId}:${status}`;
    if (this.sentTools.has(key)) {
      return;
    }
    this.sentTools.add(key);
    const event: StreamEvent = new StreamEvent();
    event.type = 'tool';
    event.tool = part.tool ?? '';
    event.callId = callId;
    event.status = status;
    event.title = state?.title;
    event.output = state?.output;
    event.error = state?.error;
    event.sessionId = sessionId;
    // 刚开始时参数还没生成完（是空的），所以参数有变化时就再发一次
    const input: string = state?.input === undefined ? '' : JSON.stringify(state.input);
    if (input.length > 0 && input !== '{}' && input !== this.sentInputs.get(callId)) {
      this.sentInputs.set(callId, input);
      event.input = input;
    }
    this.send(event);
  }

  private onDelta(props: EventProperties): void {
    const partId: string = props.partID ?? '';
    const kind: string = this.partTypes.get(partId) ?? 'text';
    if (props.field === 'text' && (kind === 'text' || kind === 'reasoning')) {
      this.sendText(kind, partId, props.messageID ?? '', props.delta ?? '');
    }
  }

  private sendText(kind: string, partId: string, messageId: string, delta: string): void {
    if (delta.length === 0) {
      return;
    }
    this.sentText.set(partId, (this.sentText.get(partId) ?? '') + delta);
    const event: StreamEvent = new StreamEvent();
    event.type = kind === 'reasoning' ? 'reasoning' : 'delta';
    event.delta = delta;
    event.messageId = messageId;
    this.send(event);
  }

  /** 发出一条内容已经填写完整的事件 */
  private send(event: StreamEvent): void {
    this.count++;
    this.sink(event);
  }
}

/** 已解析完成的一次 HTTP 请求 */
class HttpRequest {
  method: string = '';
  path: string = '';
  /** 查询串：路径中问号之后的部分，没有时是空字符串 */
  query: string = '';
  body: string = '';
}

/** 一条连接上的状态 */
class ClientState {
  client: socket.TCPSocketConnection;
  /** 已收到但尚未处理完的数据 */
  data: Uint8Array = new Uint8Array(0);
  handled: boolean = false;
  /** 写出已经失败（调用方断开），不再尝试发送 */
  broken: boolean = false;
  /** 第一次写出失败时调用一次，用来通知别处"调用方已经不在了" */
  onBroken: () => void = (): void => {
  };
  /** 依次执行的写出操作，保证内容按顺序发出 */
  pending: Promise<void> = Promise.resolve();

  constructor(client: socket.TCPSocketConnection) {
    this.client = client;
  }
}

/** 带 HTTP 状态码的接口错误 */
export class GatewayError extends Error {
  readonly status: number;
  /** 引起这个错误时上游返回的状态码；错误不是上游的响应引起时为 0 */
  readonly upstreamStatus: number;

  constructor(message: string, status: number, upstreamStatus: number = 0) {
    super(message);
    this.status = status;
    this.upstreamStatus = upstreamStatus;
  }
}

export class AgentGateway {
  private server: socket.TCPSocketServer | undefined = undefined;
  private clients: Map<socket.TCPSocketConnection, ClientState> =
    new Map<socket.TCPSocketConnection, ClientState>();
  /** 与上游之间的事件流连接 */
  private events: UpstreamEventStream | undefined = undefined;
  /** 当前这一轮的过程收集；没有进行中的流式请求时为空 */
  private turn: TurnTracker | undefined = undefined;
  private encoder: util.TextEncoder = new util.TextEncoder();
  /** Agent 会话的工作目录，与运行时文件分开存放 */
  private workspaceDir: string = '';
  /** 上游的会话编号；上游进程重启后作废 */
  private sessionId: string = '';
  /** 会话是本轮对话刚创建的，还没有一句话在上面成功过 */
  private sessionFresh: boolean = false;
  private busy: boolean = false;
  /** 流式回答期间调用方是否还在接收事件；它收不到时，许可请求和提问就没人能回答 */
  private listening: boolean = false;
  /** 以下两个取值函数由 AgentHub 提供 */
  isReady: () => boolean = (): boolean => false;
  stateText: () => string = (): string => 'idle';

  setWorkspace(dir: string): void {
    this.workspaceDir = dir;
  }

  isListening(): boolean {
    return this.server !== undefined;
  }

  isBusy(): boolean {
    return this.busy;
  }

  /** 开始监听。Agent 还在启动时也可以调用，此时 /health 报告的状态是未就绪 */
  async start(): Promise<void> {
    const server: socket.TCPSocketServer = socket.constructTCPSocketServerInstance();
    await server.listen({ address: '127.0.0.1', port: GATEWAY_PORT, family: 1 });
    server.on('connect', (client: socket.TCPSocketConnection): void => {
      this.onConnect(client);
    });
    this.server = server;
    hilog.info(DOMAIN, TAG, `本地接口已监听 127.0.0.1:${GATEWAY_PORT}`);
    // Agent 可能还没启动，事件流连接不上时会自己重试
    const events: UpstreamEventStream = new UpstreamEventStream();
    events.onEvent = (raw: string): void => {
      this.onUpstreamEvent(raw);
    };
    this.events = events;
    events.open();
  }

  stop(): void {
    const server: socket.TCPSocketServer | undefined = this.server;
    this.server = undefined;
    const events: UpstreamEventStream | undefined = this.events;
    this.events = undefined;
    events?.close();
    this.turn = undefined;
    this.clients.forEach((_state: ClientState, client: socket.TCPSocketConnection): void => {
      this.closeClient(client);
    });
    if (server) {
      server.off('connect');
      server.close().catch((): void => {
      });
    }
  }

  /** 上游进程重启后，原来的会话编号和事件流连接都不再有效 */
  resetSession(): void {
    this.sessionId = '';
    this.sessionFresh = false;
    this.turn = undefined;
    const events: UpstreamEventStream | undefined = this.events;
    if (events !== undefined) {
      events.reconnect();
    }
  }

  /** 发送一句话并等待回答；同一时间只处理一条消息 */
  async message(text: string): Promise<string> {
    this.claimTurn();
    try {
      await this.ensureSession();
      const result: TurnResult = await this.sendAndWait(text);
      return result.reply;
    } finally {
      this.busy = false;
    }
  }

  /**
   * 流式发送一句话：过程事件经 emit 推送，最后推送 done。
   * 回答开始之后的失败也写在 done 里，因为此时响应头已经发出，不能再改成普通的错误响应。
   * 调用前需要先 claimTurn()。
   */
  async messageStream(text: string, emit: (event: StreamEvent) => void): Promise<void> {
    const done: StreamEvent = new StreamEvent();
    done.type = 'done';
    done.ok = false;
    try {
      const tracker: TurnTracker = new TurnTracker(this.sessionId, emit);
      this.turn = tracker;
      const events: UpstreamEventStream | undefined = this.events;
      if (events === undefined || !(await events.waitReady(EVENT_READY_TIMEOUT_MS))) {
        hilog.warn(DOMAIN, TAG, '没有接上上游的过程事件流，这一轮只有最终回答');
      }
      try {
        const result: TurnResult = await this.sendAndWait(text);
        // 回答已经出来，稍等剩余的过程事件到达
        await tracker.waitIdle(EVENT_DRAIN_MS);
        done.ok = true;
        done.reply = result.reply;
        done.messageId = result.messageId;
      } catch (e) {
        done.error = (e as Error).message;
      }
      done.events = tracker.count;
    } catch (e) {
      done.error = (e as Error).message;
    }
    emit(done);
    this.turn = undefined;
    this.listening = false;
    this.busy = false;
  }

  /** 中止当前这次回答 */
  async cancel(): Promise<void> {
    if (this.sessionId.length === 0 || !this.busy) {
      return;
    }
    // 上游不读取这个请求的请求体，但请求体不能是空字符串：
    // 板子上系统的 HTTP 客户端会把空请求体当作参数错误，请求发不出去，这一轮也就中止不了
    await this.callUpstream(http.RequestMethod.POST, `/session/${this.sessionId}/abort`, '{}');
  }

  /** 开始一轮对话；上一轮还没结束时拒绝 */
  private claimTurn(): void {
    if (this.busy) {
      throw new GatewayError('Agent 正在处理上一条消息', 409);
    }
    if (!this.isReady()) {
      throw new GatewayError('Agent 尚未就绪', 503);
    }
    this.busy = true;
  }

  /** 没有可用的上游会话时创建一个 */
  private async ensureSession(): Promise<void> {
    if (this.sessionId.length > 0) {
      return;
    }
    const created = JSON.parse(await this.callUpstream(http.RequestMethod.POST, '/session', '{}')) as UpstreamSession;
    if (!created.id) {
      throw new GatewayError('Agent 服务没有返回会话编号', 502);
    }
    this.sessionId = created.id;
    this.sessionFresh = true;
  }

  /** 把一句话交给上游，等整轮结束，取出最终回答 */
  private async sendAndWait(text: string): Promise<TurnResult> {
    const part: TextPart = { type: 'text', text: text };
    const parts: TextPart[] = [part];
    const request: MessageRequest = { parts: parts };
    const raw = await this.sendMessage(request);
    this.sessionFresh = false;
    const message = JSON.parse(raw) as UpstreamMessage;
    const result: TurnResult = new TurnResult();
    if (message.error !== undefined) {
      throw new GatewayError(`Agent 回答出错：${message.error}`, 502);
    }
    const replyParts: UpstreamPart[] = message.parts ?? [];
    let reply = '';
    for (const item of replyParts) {
      if (item.type === 'text' && item.text !== undefined) {
        reply += item.text;
      }
    }
    result.reply = reply.length > 0 ? reply : '（Agent 没有返回文字内容）';
    result.messageId = message.info?.id ?? '';
    return result;
  }

  /**
   * 把一句话发给上游会话，返回响应正文。
   * 上游对新建会话后的第一句话返回 404 时稍等后重发，超过次数再把错误报告给调用方。
   */
  private async sendMessage(request: MessageRequest): Promise<string> {
    const body = JSON.stringify(request);
    for (let attempt = 0; ; attempt++) {
      try {
        return await this.callUpstream(http.RequestMethod.POST, `/session/${this.sessionId}/message`, body);
      } catch (e) {
        const error: GatewayError | undefined = e instanceof GatewayError ? e : undefined;
        if (!this.sessionFresh || error === undefined || error.upstreamStatus !== 404 ||
          attempt >= FRESH_SESSION_RETRIES) {
          if (this.sessionFresh && error !== undefined && error.upstreamStatus === 404) {
            // 这个会话始终收不到消息：丢弃它，下一次对话重新创建会话
            this.sessionId = '';
            this.sessionFresh = false;
          }
          throw e as Error;
        }
        hilog.warn(DOMAIN, TAG, `新建的会话还不能接收消息（上游返回 404），${Math.round(FRESH_SESSION_RETRY_DELAY_MS / 1000)} 秒后重发`);
        await sleep(FRESH_SESSION_RETRY_DELAY_MS);
      }
    }
  }

  private onUpstreamEvent(raw: string): void {
    const turn: TurnTracker | undefined = this.turn;
    if (turn !== undefined && this.listening) {
      turn.onEvent(raw);
      return;
    }
    // 没有调用方在接收过程事件，也就没有人能回答许可请求和提问：直接拒绝，免得 Agent 一直等
    const event: BusEvent | undefined = this.parseEvent(raw);
    const props: EventProperties | undefined = event?.properties;
    const id: string = props?.id ?? '';
    if (props === undefined || id.length === 0) {
      return;
    }
    if (event?.type === 'permission.asked') {
      hilog.warn(DOMAIN, TAG, '没有调用方能回答，已拒绝 Agent 的许可请求');
      this.rejectPermission(id, '当前没有可以回答许可请求的调用方');
    } else if (event?.type === 'question.asked') {
      hilog.warn(DOMAIN, TAG, '没有调用方能回答，已拒绝 Agent 的提问');
      this.rejectQuestion(id);
    }
    turn?.settled(id);
  }

  private parseEvent(raw: string): BusEvent | undefined {
    try {
      return JSON.parse(raw) as BusEvent;
    } catch (e) {
      return undefined;
    }
  }

  /** 调用方中途断开：它还没回答的许可请求和提问不能再等它 */
  private rejectPending(): void {
    const turn: TurnTracker | undefined = this.turn;
    if (turn === undefined) {
      return;
    }
    const ids: string[] = [];
    turn.pending.forEach((_kind: string, id: string): void => {
      ids.push(id);
    });
    if (ids.length === 0) {
      return;
    }
    hilog.info(DOMAIN, TAG, `调用方已经断开，已替它拒绝 ${ids.length} 条未回答的许可请求或提问`);
    for (const id of ids) {
      const kind: string = turn.pending.get(id) ?? '';
      turn.settled(id);
      if (kind === 'permission') {
        this.rejectPermission(id, '调用方已经断开');
      } else {
        this.rejectQuestion(id);
      }
    }
  }

  private rejectPermission(id: string, reason: string): void {
    const reply: PermissionReply = { reply: 'reject', message: reason };
    this.sendReply(`/permission/${id}/reply`, JSON.stringify(reply))
      .catch((e: Error): void => {
        hilog.warn(DOMAIN, TAG, `拒绝许可请求失败：${e.message}`);
      });
  }

  private rejectQuestion(id: string): void {
    this.sendReply(`/question/${id}/reject`, '')
      .catch((e: Error): void => {
        hilog.warn(DOMAIN, TAG, `拒绝提问失败：${e.message}`);
      });
  }

  /** 调用方回答 Agent 的许可请求 */
  private async answerPermission(body: string): Promise<void> {
    const parsed: PermissionBody = this.parseBody(body) as PermissionBody;
    const id: string = parsed.id ?? '';
    const reply: string = parsed.reply ?? '';
    if (id.length === 0 || (reply !== 'once' && reply !== 'always' && reply !== 'reject')) {
      throw new GatewayError('需要 id，以及 reply（once、always、reject 之一）', 400);
    }
    const message: PermissionReply = { reply: reply };
    await this.sendReply(`/permission/${id}/reply`, JSON.stringify(message));
    this.turn?.settled(id);
  }

  /** 调用方回答 Agent 的提问 */
  private async answerQuestion(body: string): Promise<void> {
    const parsed: QuestionBody = this.parseBody(body) as QuestionBody;
    const id: string = parsed.id ?? '';
    if (id.length === 0) {
      throw new GatewayError('需要 id', 400);
    }
    if (parsed.reject === true) {
      await this.sendReply(`/question/${id}/reject`, '');
    } else {
      const answers: string[][] = parsed.answers ?? [];
      if (answers.length === 0) {
        throw new GatewayError('需要 answers，或者用 reject 表示不回答', 400);
      }
      const message: QuestionReply = { answers: answers };
      await this.sendReply(`/question/${id}/reply`, JSON.stringify(message));
    }
    this.turn?.settled(id);
  }

  /** 把一条回答转给上游；请求已经失效（例如超时）时给出明确的说明 */
  private async sendReply(path: string, body: string): Promise<void> {
    try {
      await this.callUpstream(http.RequestMethod.POST, path, body);
    } catch (e) {
      const message: string = (e as Error).message;
      throw new GatewayError(message.indexOf('404') >= 0 ? '这条请求已经失效（可能已经超时）' : message,
        message.indexOf('404') >= 0 ? 404 : 502);
    }
  }

  /** 解析请求体；内容不是合法 JSON 时按请求错误处理 */
  private parseBody(body: string): Object {
    let parsed: Object;
    try {
      parsed = JSON.parse(body) as Object;
    } catch (e) {
      throw new GatewayError('请求内容不是合法的 JSON', 400);
    }
    return parsed;
  }

  private onConnect(client: socket.TCPSocketConnection): void {
    const state: ClientState = new ClientState(client);
    this.clients.set(client, state);
    client.on('message', (info: socket.SocketMessageInfo): void => {
      if (state.handled) {
        return;
      }
      state.data = this.append(state.data, new Uint8Array(info.message));
      const request = this.parseRequest(state.data);
      if (request === undefined) {
        if (state.data.length > MAX_REQUEST_BYTES) {
          state.handled = true;
          this.respond(state, 413, '{"ok":false,"error":"请求过大"}');
        }
        return;
      }
      // 一条连接只处理一个请求，处理期间收到的其余数据不再理会
      state.handled = true;
      this.handleRequest(state, request).catch((e: Error): void => {
        hilog.error(DOMAIN, TAG, `处理请求出错：${e.message}`);
      });
    });
    client.on('close', (): void => {
      this.clients.delete(client);
    });
    client.on('error', (): void => {
      this.closeClient(client);
    });
  }

  private closeClient(client: socket.TCPSocketConnection): void {
    this.clients.delete(client);
    try {
      client.off('message');
      client.off('close');
      client.off('error');
    } catch (e) {
      // 连接可能已经断开
    }
    client.close().catch((): void => {
    });
  }

  private append(head: Uint8Array, tail: Uint8Array): Uint8Array {
    const merged = new Uint8Array(head.length + tail.length);
    merged.set(head, 0);
    merged.set(tail, head.length);
    return merged;
  }

  /** 从已收到的数据中解析出一个完整请求；数据还没收全时返回 undefined */
  private parseRequest(buffer: Uint8Array): HttpRequest | undefined {
    // 请求头以空行结束；这里按字节查找，不受中文内容影响
    const headerEnd: number = findBytes(buffer, [13, 10, 13, 10], 0);
    if (headerEnd < 0) {
      return undefined;
    }
    let head = '';
    for (let i = 0; i < headerEnd; i++) {
      head += String.fromCharCode(buffer[i]);
    }
    const lines: string[] = head.split('\r\n');
    const requestLine: string[] = lines[0].split(' ');
    let contentLength = 0;
    for (let i = 1; i < lines.length; i++) {
      const separator = lines[i].indexOf(':');
      if (separator < 0) {
        continue;
      }
      if (lines[i].slice(0, separator).trim().toLowerCase() === 'content-length') {
        contentLength = Number(lines[i].slice(separator + 1).trim());
      }
    }
    const bodyStart = headerEnd + 4;
    if (buffer.length < bodyStart + contentLength) {
      return undefined;
    }
    const request = new HttpRequest();
    request.method = requestLine.length > 0 ? requestLine[0] : '';
    request.path = requestLine.length > 1 ? requestLine[1].split('?')[0] : '';
    request.query = requestLine.length > 1 ? (requestLine[1].split('?')[1] ?? '') : '';
    request.body = new util.TextDecoder('utf-8').decodeToString(buffer.slice(bodyStart, bodyStart + contentLength));
    return request;
  }

  private async handleRequest(state: ClientState, request: HttpRequest): Promise<void> {
    let status = 200;
    let payload = '';
    try {
      if (request.method === 'GET' && request.path === '/health') {
        const body: HealthBody = { ok: this.isReady(), state: this.stateText(), busy: this.busy };
        payload = JSON.stringify(body);
      } else if (request.method === 'POST' && request.path === '/message') {
        const body: MessageBody = this.parseMessageBody(request.body);
        if (body.stream === true) {
          await this.handleStreamRequest(state, body.text ?? '');
          return;
        }
        const reply = await this.message(body.text ?? '');
        const replyBody: ReplyBody = { ok: true, reply: reply };
        payload = JSON.stringify(replyBody);
      } else if (request.method === 'POST' && request.path === '/cancel') {
        await this.cancel();
        payload = '{"ok":true}';
      } else if (request.method === 'POST' && request.path === '/permission') {
        await this.answerPermission(request.body);
        payload = '{"ok":true}';
      } else if (request.method === 'POST' && request.path === '/question') {
        await this.answerQuestion(request.body);
        payload = '{"ok":true}';
      } else if (request.path.startsWith('/oneconnect/')) {
        // OneConnect 设备的两个查询由 OneConnectRoutes 处理，数据来自设备管理服务
        const reply: OneConnectReply = handleOneConnectRequest(DeviceService.getInstance(), request.method, request.path, request.query);
        status = reply.status;
        payload = reply.body;
      } else {
        throw new GatewayError('接口不存在', 404);
      }
    } catch (e) {
      status = e instanceof GatewayError ? e.status : 502;
      const body: ErrorBody = { ok: false, error: (e as Error).message };
      payload = JSON.stringify(body);
    }
    this.respond(state, status, payload);
  }

  /**
   * 流式回答：先写响应头，再把过程事件逐条写出，最后关闭连接。
   * 不满足条件时（正忙、未就绪、建立会话失败）和普通接口一样用 JSON 报告错误，所以这些检查都在写响应头之前。
   */
  private async handleStreamRequest(state: ClientState, text: string): Promise<void> {
    if (this.busy) {
      throw new GatewayError('Agent 正在处理上一条消息', 409);
    }
    await this.ensureSession();
    this.claimTurn();
    state.onBroken = (): void => {
      this.listening = false;
      this.rejectPending();
    };
    // 从这里开始调用方会收到许可请求和提问，它们等的就是这位调用方的回答
    this.listening = true;
    this.write(state, this.encoder.encodeInto(STREAM_HEAD));
    await this.messageStream(text, (event: StreamEvent): void => {
      this.writeStreamEvent(state, event);
    });
    await state.pending;
    this.closeClient(state.client);
  }

  /** 解析 POST /message 的请求体；内容不是合法 JSON 或没有文字时按请求错误处理 */
  private parseMessageBody(body: string): MessageBody {
    let parsed: MessageBody;
    try {
      parsed = JSON.parse(body) as MessageBody;
    } catch (e) {
      throw new GatewayError('请求内容不是合法的 JSON', 400);
    }
    const text: string = parsed.text ?? '';
    if (text.trim().length === 0) {
      throw new GatewayError('请求内容为空', 400);
    }
    return parsed;
  }

  /** 向上游服务发送一次请求并返回响应正文 */
  private async callUpstream(method: http.RequestMethod, path: string, body: string): Promise<string> {
    const header: Record<string, string> = {
      'content-type': 'application/json',
      'x-opencode-directory': this.workspaceDir
    };
    const options: http.HttpRequestOptions = {
      method: method,
      header: header,
      extraData: body,
      expectDataType: http.HttpDataType.STRING,
      connectTimeout: 5000,
      readTimeout: UPSTREAM_READ_TIMEOUT_MS
    };
    const client = http.createHttp();
    try {
      const response = await client.request(`${AGENT_BASE_URL}${path}`, options);
      const text: string = response.result as string;
      if (response.responseCode >= 400) {
        throw new GatewayError(`Agent 服务返回 ${response.responseCode}：${text.slice(0, 200)}`, 502,
          response.responseCode);
      }
      return text;
    } finally {
      client.destroy();
    }
  }

  /** 回复并关闭连接。长度按 UTF-8 字节数计算，中文内容才能被调用方正确读取 */
  private respond(state: ClientState, status: number, payload: string): void {
    const body: Uint8Array = this.encoder.encodeInto(payload);
    const head: Uint8Array = this.encoder.encodeInto(
      `HTTP/1.1 ${status} ${status === 200 ? 'OK' : 'ERROR'}\r\n` +
      'Content-Type: application/json; charset=utf-8\r\n' +
      `Content-Length: ${body.length}\r\n` +
      'Connection: close\r\n\r\n');
    const out = new Uint8Array(head.length + body.length);
    out.set(head, 0);
    out.set(body, head.length);
    this.write(state, out);
    state.pending.then((): void => {
      this.closeClient(state.client);
    });
  }

  /** 写出一条过程事件 */
  private writeStreamEvent(state: ClientState, event: StreamEvent): void {
    this.write(state, this.encoder.encodeInto(`data: ${JSON.stringify(event)}\n\n`));
  }

  /** 向调用方写出一段内容；前面的内容发出之后才开始发送这一段 */
  private write(state: ClientState, chunk: Uint8Array): void {
    if (state.broken) {
      return;
    }
    state.pending = state.pending
      .then((): Promise<void> => state.client.send({ data: chunk.buffer as ArrayBuffer }))
      .catch((): void => {
        if (!state.broken) {
          state.broken = true;
          state.onBroken();
        }
        this.closeClient(state.client);
      });
  }
}
