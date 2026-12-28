// 本地接口（02 §1.1、开发方案 5.2）：/message、/cancel、/health 三个接口，并把 /mcp 转给 MCP 服务。
// 只监听 127.0.0.1。请求体的大小上限是 64 KB，与 hub-app 相同（/mcp 的上限见 mcp-server.ts）。
import http from 'node:http';
import type { AddressInfo } from 'node:net';
import type { Recorder } from './common/types.ts';

export const BODY_LIMIT = 64 * 1024;

export interface HttpHandlers {
  /** 入口设备提交一句话和身份信息 */
  message(raw: unknown): Promise<{ ok: boolean; reply?: string; error?: string }>;
  /** 取消正在处理的那一轮对话 */
  cancel(): Promise<unknown>;
  /** MCP 协议的入口 */
  mcp(req: http.IncomingMessage, res: http.ServerResponse): Promise<void>;
  /** 测试模拟器接口，处理 /sim 开头的请求 */
  sim?(req: http.IncomingMessage, res: http.ServerResponse, pathname: string): Promise<void>;
  version: string;
}

export interface HttpServer {
  port: number;
  url: string;
  close(): Promise<void>;
}

function sendJson(res: http.ServerResponse, status: number, body: unknown): void {
  res.writeHead(status, { 'content-type': 'application/json; charset=utf-8' });
  res.end(JSON.stringify(body));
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

/** 启动本地接口。端口被占用时拒绝，由调用方以非零的退出码结束 */
export function startHttpServer(options: { port: number; handlers: HttpHandlers; log: Recorder }): Promise<HttpServer> {
  const { handlers, log } = options;
  const server = http.createServer(async (req, res) => {
    const url = new URL(req.url ?? '/', 'http://127.0.0.1');
    try {
      if (url.pathname === '/mcp') {
        await handlers.mcp(req, res);
        return;
      }
      if (handlers.sim && (url.pathname === '/sim' || url.pathname.startsWith('/sim/'))) {
        await handlers.sim(req, res, url.pathname);
        return;
      }
      if (req.method === 'GET' && url.pathname === '/health') {
        sendJson(res, 200, { ok: true, version: handlers.version });
        return;
      }
      if (req.method === 'POST' && url.pathname === '/cancel') {
        await readBody(req, BODY_LIMIT);
        await handlers.cancel();
        // 没有进行中的对话时它不做任何事，照样返回成功
        sendJson(res, 200, { ok: true });
        return;
      }
      if (req.method === 'POST' && url.pathname === '/message') {
        const body = await readBody(req, BODY_LIMIT);
        if (body === undefined) {
          sendJson(res, 413, { ok: false, error: '请求体过大' });
          return;
        }
        let raw: unknown;
        try {
          raw = body.length > 0 ? JSON.parse(body.toString('utf8')) : undefined;
        } catch {
          raw = undefined;
        }
        // 请求不是合法的 JSON，或者没有文字时，返回 HTTP 400
        if (typeof raw !== 'object' || raw === null || Array.isArray(raw) || typeof (raw as { text?: unknown }).text !== 'string' || (raw as { text: string }).text.trim() === '') {
          sendJson(res, 400, { ok: false, error: '请求不是合法的 JSON，或者没有文字' });
          return;
        }
        // 失败的响应也返回 HTTP 200，原因写在 error 中，入口设备只需要解析响应体
        sendJson(res, 200, await handlers.message(raw));
        return;
      }
      sendJson(res, 404, { ok: false, error: '接口不存在' });
    } catch (error) {
      log.error('处理本地接口的请求时出错', { path: url.pathname, error: String((error as Error).message) });
      if (!res.headersSent) sendJson(res, 500, { ok: false, error: '服务内部错误' });
      else res.end();
    }
  });
  server.on('clientError', (error, socket) => {
    log.warn('本地接口收到无法解析的请求', { error: (error as NodeJS.ErrnoException).code ?? error.message });
    socket.end('HTTP/1.1 400 Bad Request\r\n\r\n');
  });
  return new Promise<HttpServer>((resolve, reject) => {
    server.once('error', reject);
    server.listen(options.port, '127.0.0.1', () => {
      server.off('error', reject);
      const port = (server.address() as AddressInfo).port;
      resolve({
        port,
        url: `http://127.0.0.1:${port}`,
        close: () =>
          new Promise<void>((done) => {
            server.closeAllConnections?.();
            server.close(() => done());
          }),
      });
    });
  });
}
