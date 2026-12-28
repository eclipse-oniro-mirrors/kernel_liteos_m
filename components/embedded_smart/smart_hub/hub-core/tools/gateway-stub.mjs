// hub-app 的 8766 接口的替身，在电脑上联调时使用（开发方案 5.6 列出了它要模仿的行为）。
//
// 用法：
//   node tools/gateway-stub.mjs [--port 8766] [--workdir 目录] [--opendesk http://127.0.0.1:4096] [--record 记录文件]
//
// 两种工作方式：
//   没有 --opendesk：收到 /message 后固定回复“好的（来自网关替身）”，用来单独调试中枢服务
//   有 --opendesk：把 /message 转给真实的 OpenDesk（与 hub-app 的做法相同），在电脑上做端到端联调
//
// 接口与 hub-app 相同：GET /health、POST /message（请求体 { text }）、POST /cancel。
// startGatewayProxy() 也可以在其他程序中调用（tests/e2e 使用它）。
import fs from 'node:fs';
import http from 'node:http';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

/**
 * 启动网关替身。
 * @param {{ port?: number, workdir?: string, opendesk?: string, recordFile?: string, log?: (line: string) => void }} options
 *   port 缺省为 8766；workdir 是 Agent 的工作目录；opendesk 是上游 OpenDesk 的地址，没有时固定回复
 */
export async function startGatewayProxy(options = {}) {
  const port = options.port ?? 8766;
  const workdir = options.workdir ?? '';
  const opendesk = options.opendesk ?? '';
  const recordFile = options.recordFile ?? '';
  const log = options.log ?? ((line) => console.log(line));
  let sessionId = '';
  let busy = false;

  const note = (text) => {
    const line = `${new Date().toISOString()} ${text}`;
    log(line);
    if (recordFile) fs.appendFileSync(recordFile, line + '\n');
  };

  const readBody = (req) =>
    new Promise((resolve, reject) => {
      const chunks = [];
      req.on('data', (chunk) => chunks.push(chunk));
      req.on('end', () => resolve(Buffer.concat(chunks).toString('utf8')));
      req.on('error', reject);
    });

  const json = (res, status, body) => {
    res.writeHead(status, { 'content-type': 'application/json; charset=utf-8' });
    res.end(JSON.stringify(body));
  };

  /** 调用上游 OpenDesk：请求头中带上 Agent 的工作目录，与 hub-app 相同 */
  const upstream = async (method, path, body) => {
    const response = await fetch(`${opendesk.replace(/\/$/, '')}${path}`, {
      method,
      headers: { 'content-type': 'application/json', ...(workdir ? { 'x-opencode-directory': workdir } : {}) },
      body: body === undefined ? undefined : JSON.stringify(body),
      signal: AbortSignal.timeout(600000),
    });
    const text = await response.text();
    let parsed = null;
    try {
      parsed = JSON.parse(text);
    } catch {
      // 不是 JSON
    }
    return { status: response.status, json: parsed, text };
  };

  const callUpstream = async (method, path, body) => {
    if (!sessionId) {
      const created = await upstream('POST', '/session', {});
      if (!created.json || !created.json.id) throw new Error(`Agent 服务没有返回会话编号（HTTP ${created.status}）`);
      sessionId = created.json.id;
    }
    return upstream(method, path, body);
  };

  const server = http.createServer(async (req, res) => {
    const url = new URL(req.url, 'http://127.0.0.1');
    try {
      if (req.method === 'GET' && url.pathname === '/health') {
        if (opendesk) {
          const health = await fetch(`${opendesk.replace(/\/$/, '')}/global/health`, { signal: AbortSignal.timeout(2000) }).catch(() => undefined);
          json(res, 200, { ok: health?.ok ?? false, state: health?.ok ? 'ready' : 'starting', busy, stub: true });
        } else {
          json(res, 200, { ok: true, state: 'ready', busy, stub: true });
        }
        return;
      }
      if (req.method === 'POST' && url.pathname === '/cancel') {
        note('cancel');
        if (opendesk && sessionId && busy) await callUpstream('POST', `/session/${sessionId}/abort`, '').catch(() => undefined);
        busy = false;
        json(res, 200, { ok: true });
        return;
      }
      if (req.method === 'POST' && url.pathname === '/message') {
        const body = JSON.parse((await readBody(req)) || '{}');
        const text = String(body.text ?? '');
        note(`message ${JSON.stringify(text)}`);
        if (busy) {
          // Agent 正在处理上一条消息
          json(res, 409, { ok: false, error: 'Agent 正在处理上一条消息' });
          return;
        }
        if (opendesk) {
          // 与 hub-app 相同：把这一轮交给上游，等整轮结束，取出最终回答
          busy = true;
          try {
            // 刚创建的会话可能还不能立即接收消息（上游返回 404），稍等后重试几次
            let message = await callUpstream('POST', `/session/${sessionId}/message`, { parts: [{ type: 'text', text }] });
            for (let attempt = 0; message.status === 404 && attempt < 5; attempt += 1) {
              await new Promise((resolve) => setTimeout(resolve, 1000));
              message = await callUpstream('POST', `/session/${sessionId}/message`, { parts: [{ type: 'text', text }] });
            }
            if (!message.json || message.json.error !== undefined) {
              json(res, 502, { ok: false, error: `Agent 回答出错：${message.json?.error ?? message.status}` });
              return;
            }
            let reply = '';
            for (const part of message.json.parts ?? []) {
              if (part.type === 'text' && typeof part.text === 'string') reply += part.text;
            }
            note(`reply ${JSON.stringify(reply.slice(0, 200))}`);
            json(res, 200, { ok: true, reply: reply.length > 0 ? reply : '（Agent 没有返回文字内容）' });
          } catch (error) {
            json(res, 502, { ok: false, error: `Agent 回答出错：${error.message}` });
          } finally {
            busy = false;
          }
          return;
        }
        json(res, 200, { ok: true, reply: '好的（来自网关替身）' });
        return;
      }
      json(res, 404, { ok: false, error: '接口不存在' });
    } catch (error) {
      json(res, 502, { ok: false, error: error.message });
    }
  });
  await new Promise((resolve) => server.listen(port, '127.0.0.1', resolve));
  const actual = server.address().port;
  note(`网关替身已启动 http://127.0.0.1:${actual}${opendesk ? `，转发到 OpenDesk ${opendesk}` : '（固定回复）'}`);
  return {
    url: `http://127.0.0.1:${actual}`,
    close: () =>
      new Promise((resolve) => {
        server.closeAllConnections?.();
        server.close(() => resolve());
      }),
  };
}

const isMain = process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url);
if (isMain) {
  const args = process.argv.slice(2);
  const opt = (name, fallback) => {
    const index = args.indexOf(name);
    return index >= 0 && args[index + 1] !== undefined ? args[index + 1] : fallback;
  };
  await startGatewayProxy({ port: Number(opt('--port', '8766')), workdir: opt('--workdir', ''), opendesk: opt('--opendesk', ''), recordFile: opt('--record', '') });
}
