// T0 技术验证用：只提供一个 hello 工具的 MCP 服务，地址与正式的中枢服务相同（/mcp）。
// 用法：node tools/hello-mcp.mjs [--port 8767] [--log 请求记录文件]
// 每收到一个 MCP 请求，就在标准输出和 --log 指定的文件中记一行，用来核对 Agent 是否连接、列出并调用了工具。
import http from 'node:http';
import fs from 'node:fs';
import { randomUUID } from 'node:crypto';
import { Server } from '@modelcontextprotocol/sdk/server/index.js';
import { StreamableHTTPServerTransport } from '@modelcontextprotocol/sdk/server/streamableHttp.js';
import { CallToolRequestSchema, ListToolsRequestSchema, McpError, ErrorCode } from '@modelcontextprotocol/sdk/types.js';

const args = process.argv.slice(2);
const opt = (name, fallback) => {
  const i = args.indexOf(name);
  return i >= 0 && args[i + 1] !== undefined ? args[i + 1] : fallback;
};
const port = Number(opt('--port', '8767'));
const logFile = opt('--log', '');

function note(message) {
  const line = `${new Date().toISOString()} ${message}`;
  console.log(line);
  if (logFile) fs.appendFileSync(logFile, line + '\n');
}

function toolDefinition() {
  return {
    name: 'hello',
    description: '技术验证用的工具：原样返回一句问候，并回显传入的名字。',
    inputSchema: {
      type: 'object',
      properties: { name: { type: 'string', description: '要问候的名字' } },
      required: ['name'],
      additionalProperties: false,
    },
  };
}

// 有会话的 MCP 服务：每个会话一个传输对象。本服务不保存会话状态。
const sessions = new Map();

function createSession() {
  const server = new Server({ name: 'hub-core-t0', version: '0.1.0' }, { capabilities: { tools: {} } });
  server.setRequestHandler(ListToolsRequestSchema, async () => ({ tools: [toolDefinition()] }));
  server.setRequestHandler(CallToolRequestSchema, async (request) => {
    note(`tools/call ${request.params.name} ${JSON.stringify(request.params.arguments ?? {})}`);
    if (request.params.name !== 'hello') {
      throw new McpError(ErrorCode.InvalidParams, `Unknown tool: ${request.params.name}`);
    }
    const name = String(request.params.arguments?.name ?? '');
    return { content: [{ type: 'text', text: JSON.stringify({ ok: true, greeting: `你好，${name}！中枢服务的 MCP 连接正常。` }) }] };
  });
  const session = { transport: undefined, registered: false };
  session.transport = new StreamableHTTPServerTransport({
    sessionIdGenerator: () => randomUUID(),
    enableJsonResponse: true,
    // SDK 1.32.x 通过构造参数回告会话编号
    onsessioninitialized: (sessionId) => {
      session.registered = true;
      sessions.set(sessionId, session);
      note(`session initialized ${sessionId} sessions=${sessions.size}`);
    },
  });
  session.transport.onclose = () => {
    for (const [id, item] of sessions) if (item === session) sessions.delete(id);
  };
  server.connect(session.transport);
  return session;
}

function readBody(req, limit) {
  return new Promise((resolve, reject) => {
    const chunks = [];
    let size = 0;
    req.on('data', (chunk) => {
      size += chunk.length;
      if (size > limit) {
        reject(new Error('body too large'));
        req.destroy();
        return;
      }
      chunks.push(chunk);
    });
    req.on('end', () => resolve(Buffer.concat(chunks)));
    req.on('error', reject);
  });
}

const httpServer = http.createServer(async (req, res) => {
  const url = new URL(req.url, 'http://127.0.0.1');
  if (url.pathname === '/health') {
    res.writeHead(200, { 'content-type': 'application/json; charset=utf-8' });
    res.end(JSON.stringify({ ok: true, version: 't0-hello' }));
    return;
  }
  if (url.pathname !== '/mcp') {
    res.writeHead(404).end();
    return;
  }
  try {
    const header = req.headers['mcp-session-id'];
    const sessionId = Array.isArray(header) ? header[0] : header;
    let session;
    if (sessionId) {
      session = sessions.get(sessionId);
      if (!session) {
        // 会话已不存在：按协议返回 404，客户端会重新初始化
        res.writeHead(404).end();
        return;
      }
    } else {
      if (req.method !== 'POST') {
        res.writeHead(400).end();
        return;
      }
      session = createSession();
    }
    let parsed;
    if (req.method === 'POST') {
      const body = await readBody(req, 1024 * 1024);
      parsed = body.length ? JSON.parse(body.toString('utf8')) : undefined;
      const method = parsed && parsed.method;
      if (method && method !== 'tools/call') note(`${method} session=${sessionId ?? 'new'}`);
    }
    await session.transport.handleRequest(req, res, parsed);
    // 没有成为会话的传输对象（例如不带会话编号的非初始化请求）用完即关
    if (!session.registered) await session.transport.close();
  } catch (error) {
    note(`request failed: ${error.message}`);
    if (!res.headersSent) res.writeHead(500).end();
  }
});

httpServer.listen(port, '127.0.0.1', () => {
  note(`hello MCP 服务已启动 http://127.0.0.1:${port}/mcp`);
});
