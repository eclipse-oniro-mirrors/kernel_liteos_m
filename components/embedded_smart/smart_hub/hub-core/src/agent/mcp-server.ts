// MCP 服务（05 §1、§4）：在 /mcp 上提供 MCP 协议的服务，把工具调用转给 ToolHost。
// 使用 OpenDesk 也在使用的官方 SDK 的服务端部分。有会话：每个会话一个传输对象；工具的处理本身不保存会话状态。
//
// 会话的管理方式：会话建立之后一直保留，直到客户端用 DELETE 请求结束它，或者服务停止；不因为空闲而关闭。
// 原因：Agent（OpenDesk）只在启动时初始化一次会话，之后一直用同一个会话编号调用工具，不会重新初始化。
// 会话一旦被关闭，之后再收到带有这个编号的请求时，SDK 只会返回 400（Server not initialized），Agent 调用工具会一直失败，
// 直到中枢服务和 Agent 都重新启动（OPHE-8 验收发现的缺陷）。家里的中枢大部分时间处于空闲，所以不能按空闲时间回收会话。
import http from 'node:http';
import { randomUUID } from 'node:crypto';
import { Server } from '@modelcontextprotocol/sdk/server/index.js';
import { StreamableHTTPServerTransport } from '@modelcontextprotocol/sdk/server/streamableHttp.js';
import { CallToolRequestSchema, ErrorCode, ListToolsRequestSchema, McpError } from '@modelcontextprotocol/sdk/types.js';
import type { Recorder } from '../common/types.ts';
import { IdGenerator } from '../common/ids.ts';
import type { JsonSchema, ToolContext, ToolDefinition, ToolHost } from './tools.ts';

/** /mcp 请求体的大小上限。saveScene 的参数里是一段场景 DSL，所以比本地接口其他请求的上限大 */
export const MCP_BODY_LIMIT = 1024 * 1024;

type Args = Record<string, unknown>;

function isPlainObject(value: unknown): value is Record<string, unknown> {
  return typeof value === 'object' && value !== null && !Array.isArray(value);
}

function typeMatches(type: string, value: unknown): boolean {
  switch (type) {
    case 'string':
      return typeof value === 'string';
    case 'number':
      return typeof value === 'number' && Number.isFinite(value);
    case 'boolean':
      return typeof value === 'boolean';
    case 'object':
      return isPlainObject(value);
    case 'array':
      return Array.isArray(value);
    default:
      return false;
  }
}

/**
 * 按工具参数的 JSON Schema 校验参数。只使用最常见的写法：对象、属性、类型、取值列表、必填项、数组。
 * 返回不符合定义的地方；全部符合时返回空数组。
 */
export function validateArgs(schema: JsonSchema, value: unknown, path = ''): string[] {
  const errors: string[] = [];
  const label = path || '参数';
  if (schema.type) {
    const types = Array.isArray(schema.type) ? (schema.type as string[]) : [schema.type as string];
    if (!types.some((type) => typeMatches(type, value))) {
      errors.push(`${label} 应为 ${types.join(' 或 ')}`);
      return errors;
    }
  }
  if (Array.isArray(schema.enum) && !schema.enum.includes(value)) errors.push(`${label} 只能是 ${(schema.enum as unknown[]).join('、')} 之一`);
  if (isPlainObject(value)) {
    const properties = (schema.properties as Record<string, JsonSchema> | undefined) ?? {};
    for (const [key, child] of Object.entries(value)) {
      const childPath = path ? `${path}.${key}` : key;
      if (Object.hasOwn(properties, key)) errors.push(...validateArgs(properties[key], child, childPath));
      else if (schema.additionalProperties === false) errors.push(`多了一个没有定义的参数 ${childPath}`);
      else if (isPlainObject(schema.additionalProperties)) errors.push(...validateArgs(schema.additionalProperties as JsonSchema, child, childPath));
    }
    for (const key of (schema.required as string[] | undefined) ?? []) {
      if (!Object.hasOwn(value, key)) errors.push(`缺少必填的参数 ${path ? `${path}.${key}` : key}`);
    }
  }
  if (Array.isArray(value) && isPlainObject(schema.items)) {
    value.forEach((item, index) => errors.push(...validateArgs(schema.items as JsonSchema, item, `${path}[${index}]`)));
  }
  return errors;
}

/** 去掉 OpenDesk 可能在参数中附带的 description 字段，其余部分必须符合工具参数的定义 */
export function checkToolArgs(definition: ToolDefinition, raw: unknown): { ok: true; args: Args } | { ok: false; message: string } {
  if (!isPlainObject(raw)) return { ok: false, message: '参数必须是一个对象' };
  const args: Args = {};
  for (const [key, value] of Object.entries(raw)) {
    // OpenDesk 会在参数中附带一个 description 字段，说明这次调用的目的。收到时忽略它
    if (key === 'description' && typeof value === 'string') continue;
    args[key] = value;
  }
  const errors = validateArgs(definition.inputSchema, args);
  return errors.length === 0 ? { ok: true, args } : { ok: false, message: `参数不符合定义：${errors.join('；')}` };
}

interface Session {
  transport: StreamableHTTPServerTransport;
}

export interface McpEndpointDeps {
  host: ToolHost;
  /** 每次工具调用时的上下文：当前对话的成员 */
  context: () => ToolContext;
  log: Recorder;
  ids: IdGenerator;
}

export class McpEndpoint {
  readonly #deps: McpEndpointDeps;
  readonly #sessions = new Map<string, Session>();

  constructor(deps: McpEndpointDeps) {
    this.#deps = deps;
  }

  /** 停止：关闭全部会话 */
  async stop(): Promise<void> {
    const sessions = [...this.#sessions.values()];
    this.#sessions.clear();
    await Promise.allSettled(sessions.map((session) => session.transport.close()));
  }

  sessionCount(): number {
    return this.#sessions.size;
  }

  /** 新建一个会话：每个会话一个服务端和一个传输对象 */
  #createSession(): Session {
    const deps = this.#deps;
    const server = new Server({ name: 'hub-core', version: '0.1.0' }, { capabilities: { tools: {} } });
    server.setRequestHandler(ListToolsRequestSchema, async () => ({ tools: deps.host.definitions().map((tool) => ({ name: tool.name, description: tool.description, inputSchema: tool.inputSchema })) }));
    server.setRequestHandler(CallToolRequestSchema, async (request) => {
      const name = request.params.name;
      if (!deps.host.has(name)) throw new McpError(ErrorCode.InvalidParams, `Unknown tool: ${name}`);
      const definition = deps.host.definitions().find((tool) => tool.name === name)!;
      const checked = checkToolArgs(definition, request.params.arguments ?? {});
      if (!checked.ok) {
        // 参数不符合定义：返回校验错误信息，Agent 修正参数后重新调用
        return { isError: true, content: [{ type: 'text', text: JSON.stringify({ ok: false, code: 'invalid_params', message: checked.message }) }] };
      }
      let outcome;
      try {
        outcome = await deps.host.invoke(name, checked.args, deps.context());
      } catch (error) {
        deps.log.error('工具处理时发生程序错误', { tool: name, error: String((error as Error).message) });
        outcome = { ok: false, code: 'internal_error', message: '工具处理时出错' };
      }
      return { content: [{ type: 'text', text: JSON.stringify(outcome) }] };
    });
    const session: Session = { transport: undefined as unknown as StreamableHTTPServerTransport };
    session.transport = new StreamableHTTPServerTransport({
      sessionIdGenerator: () => randomUUID(),
      enableJsonResponse: true,
      onsessioninitialized: (sessionId) => {
        this.#sessions.set(sessionId, session);
      },
    });
    session.transport.onclose = () => {
      for (const [id, item] of this.#sessions) if (item === session) this.#sessions.delete(id);
    };
    void server.connect(session.transport);
    return session;
  }

  /** 处理一个发到 /mcp 的 HTTP 请求 */
  async handle(req: http.IncomingMessage, res: http.ServerResponse): Promise<void> {
    const header = req.headers['mcp-session-id'];
    const sessionId = Array.isArray(header) ? header[0] : header;
    let session = sessionId ? this.#sessions.get(sessionId) : undefined;
    if (!session) {
      if (req.method !== 'POST') {
        res.writeHead(sessionId ? 404 : 400).end();
        return;
      }
      // 没有会话编号，或者这个编号的会话已经不存在（客户端已经结束它，或者服务重新启动过）的 POST：
      // 多半是初始化请求，新建一个会话来处理。其他请求会被 SDK 以 400 拒绝；这个会话没有登记，不会被持有
      session = this.#createSession();
    }
    let parsed: unknown;
    if (req.method === 'POST') {
      const body = await readBody(req, MCP_BODY_LIMIT);
      if (body === undefined) {
        res.writeHead(413).end();
        return;
      }
      parsed = body.length > 0 ? JSON.parse(body.toString('utf8')) : undefined;
    }
    await session.transport.handleRequest(req, res, parsed);
  }
}

function readBody(req: http.IncomingMessage, limit: number): Promise<Buffer | undefined> {
  return new Promise((resolve, reject) => {
    const chunks: Buffer[] = [];
    let size = 0;
    req.on('data', (chunk: Buffer) => {
      size += chunk.length;
      if (size > limit) {
        resolve(undefined);
        req.destroy();
        return;
      }
      chunks.push(chunk);
    });
    req.on('end', () => resolve(Buffer.concat(chunks)));
    req.on('error', reject);
  });
}
