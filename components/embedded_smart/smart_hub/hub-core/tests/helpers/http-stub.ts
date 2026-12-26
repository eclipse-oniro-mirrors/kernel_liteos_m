// 测试用的本机 HTTP 替身：行为识别服务、通知服务、hub-app 的 8766 接口都用它代替（测试计划 4.2）。
// 它记录收到的请求，行为由测试指定。
import http from 'node:http';
import type { IncomingHttpHeaders } from 'node:http';

export interface RecordedRequest {
  method: string;
  url: string;
  headers: IncomingHttpHeaders;
  body: string;
  /** 请求体按 JSON 解析后的内容，不是 JSON 时为 undefined */
  json?: unknown;
  at: number;
}

export type StubHandler = (request: RecordedRequest, res: http.ServerResponse) => void | Promise<void>;

export interface Stub {
  url: string;
  port: number;
  close(): Promise<void>;
  readonly requests: readonly RecordedRequest[];
}

/** 启动一个替身服务，监听 127.0.0.1 的随机端口 */
export async function startStub(handler: StubHandler): Promise<Stub> {
  const requests: RecordedRequest[] = [];
  const server = http.createServer((req, res) => {
    const chunks: Buffer[] = [];
    req.on('data', (chunk: Buffer) => chunks.push(chunk));
    req.on('end', () => {
      const body = Buffer.concat(chunks).toString('utf8');
      let json: unknown;
      try {
        json = body ? JSON.parse(body) : undefined;
      } catch {
        json = undefined;
      }
      const recorded: RecordedRequest = { method: req.method ?? '', url: req.url ?? '', headers: req.headers, body, json, at: Date.now() };
      requests.push(recorded);
      Promise.resolve(handler(recorded, res)).catch(() => {
        if (!res.headersSent) res.writeHead(500);
        res.end();
      });
    });
  });
  await new Promise<void>((resolve) => server.listen(0, '127.0.0.1', () => resolve()));
  const address = server.address() as { port: number };
  return {
    url: `http://127.0.0.1:${address.port}`,
    port: address.port,
    requests,
    close: () => new Promise<void>((resolve) => {
      server.closeAllConnections?.();
      server.close(() => resolve());
    }),
  };
}

export function replyJson(res: http.ServerResponse, status: number, body: unknown): void {
  res.writeHead(status, { 'content-type': 'application/json; charset=utf-8' });
  res.end(JSON.stringify(body));
}

/** 一个总是返回固定内容的替身 */
export async function startJsonStub(status: number, body: unknown): Promise<Stub> {
  return startStub((_request, res) => replyJson(res, status, body));
}

/** 一个不响应的替身：收到请求后什么都不回 */
export async function startHangingStub(): Promise<Stub> {
  return startStub(() => undefined);
}
