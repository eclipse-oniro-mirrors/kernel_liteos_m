#!/usr/bin/env node
// SmartHome 测试模拟器：提供模拟器网页，并把 /api/* 的请求代理到 hub-core 的 /sim/* 接口。
// 只监听 127.0.0.1，不需要安装依赖。
import http from 'node:http';
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const here = path.dirname(fileURLToPath(import.meta.url));
const publicDir = path.join(here, 'public');
const PROXY_BODY_LIMIT = 1024 * 1024;

const MIME = {
  '.html': 'text/html; charset=utf-8',
  '.js': 'text/javascript; charset=utf-8',
  '.css': 'text/css; charset=utf-8',
  '.json': 'application/json; charset=utf-8',
  '.svg': 'image/svg+xml',
  '.png': 'image/png',
  '.ico': 'image/x-icon',
};

function usage() {
  console.log(
    [
      'SmartHome 测试模拟器',
      '',
      '用法：node server.mjs [--port 8780] [--hub http://127.0.0.1:8767]',
      '',
      '  --port <端口>   模拟器网页的端口，缺省 8780',
      '  --hub <地址>    中枢服务（hub-core）的地址，缺省取环境变量 HUB_URL，没有时为 http://127.0.0.1:8767',
      '',
      '模拟器把 /api/* 转发到 <hub>/sim/*。网页上的所有操作都通过中枢服务生效。',
    ].join('\n'),
  );
}

function parseArgs(argv) {
  const options = { port: 8780, hub: process.env.HUB_URL || 'http://127.0.0.1:8767' };
  for (let i = 0; i < argv.length; i += 1) {
    const arg = argv[i];
    if (arg === '--help' || arg === '-h') {
      usage();
      process.exit(0);
    }
    if (arg === '--port') {
      const value = Number(argv[i + 1]);
      if (!Number.isInteger(value) || value < 1 || value > 65535) throw new Error(`--port 应为 1 到 65535 的整数：${argv[i + 1] ?? ''}`);
      options.port = value;
      i += 1;
      continue;
    }
    if (arg === '--hub') {
      options.hub = argv[i + 1] ?? '';
      i += 1;
      continue;
    }
    throw new Error(`未知的参数：${arg}`);
  }
  options.hub = options.hub.replace(/\/+$/, '');
  try {
    const url = new URL(options.hub);
    if (url.protocol !== 'http:' && url.protocol !== 'https:') throw new Error('bad protocol');
  } catch {
    throw new Error(`--hub 应为 http 或 https 地址：${options.hub}`);
  }
  return options;
}

function sendJson(res, status, body) {
  res.writeHead(status, { 'content-type': 'application/json; charset=utf-8' });
  res.end(JSON.stringify(body));
}

function readBody(req, limit) {
  return new Promise((resolve, reject) => {
    const chunks = [];
    let size = 0;
    req.on('data', (chunk) => {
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

async function proxy(req, res, target, hubUrl, timeoutMs = 15000) {
  const init = { method: req.method, headers: {} };
  if (req.method !== 'GET' && req.method !== 'HEAD') {
    const body = await readBody(req, PROXY_BODY_LIMIT);
    if (body === undefined) {
      sendJson(res, 413, { ok: false, code: 'body_too_large', message: '请求体过大' });
      return;
    }
    init.body = body;
    init.headers['content-type'] = req.headers['content-type'] ?? 'application/json';
  }
  try {
    const response = await fetch(target, { ...init, signal: AbortSignal.timeout(timeoutMs) });
    const buffer = Buffer.from(await response.arrayBuffer());
    res.writeHead(response.status, { 'content-type': response.headers.get('content-type') ?? 'application/json; charset=utf-8' });
    res.end(buffer);
  } catch (error) {
    const reason = error?.name === 'TimeoutError' ? '请求超时' : error?.cause?.code ?? error?.message ?? String(error);
    sendJson(res, 502, {
      ok: false,
      code: 'hub_unreachable',
      message: `无法连接中枢服务 ${hubUrl}（${reason}）。请确认 hub-core 已启动，且 --hub 指向它的地址。`,
    });
  }
}

function serveStatic(req, res, pathname) {
  let rel;
  try {
    rel = decodeURIComponent(pathname);
  } catch {
    res.writeHead(400, { 'content-type': 'text/plain; charset=utf-8' });
    res.end('400 Bad Request');
    return;
  }
  if (rel === '/') rel = '/index.html';
  const file = path.normalize(path.join(publicDir, rel));
  if (file !== publicDir && !file.startsWith(publicDir + path.sep)) {
    res.writeHead(403, { 'content-type': 'text/plain; charset=utf-8' });
    res.end('403 Forbidden');
    return;
  }
  fs.readFile(file, (error, data) => {
    if (error) {
      res.writeHead(404, { 'content-type': 'text/plain; charset=utf-8' });
      res.end('404 Not Found');
      return;
    }
    res.writeHead(200, {
      'content-type': MIME[path.extname(file).toLowerCase()] ?? 'application/octet-stream',
      'cache-control': 'no-cache',
    });
    res.end(data);
  });
}

let options;
try {
  options = parseArgs(process.argv.slice(2));
} catch (error) {
  console.error(`${error.message}\n`);
  usage();
  process.exit(1);
}

const server = http.createServer(async (req, res) => {
  const url = new URL(req.url ?? '/', 'http://127.0.0.1');
  try {
    if (req.method === 'GET' && url.pathname === '/api/info') {
      sendJson(res, 200, { ok: true, hub: options.hub, simulator: '1' });
      return;
    }
    // 对话：/api/chat → hub-core 的 /message，/api/chat/cancel → /cancel
    if (req.method === 'POST' && url.pathname === '/api/chat') {
      await proxy(req, res, `${options.hub}/message`, options.hub, 300000);
      return;
    }
    if (req.method === 'POST' && url.pathname === '/api/chat/cancel') {
      await proxy(req, res, `${options.hub}/cancel`, options.hub);
      return;
    }
    if (url.pathname.startsWith('/api/')) {
      // /api/state → <hub>/sim/state，依此类推
      const suffix = url.pathname.slice('/api'.length);
      if (!suffix.startsWith('/')) {
        sendJson(res, 404, { ok: false, code: 'not_found', message: '接口不存在' });
        return;
      }
      await proxy(req, res, `${options.hub}/sim${suffix}${url.search}`, options.hub);
      return;
    }
    if (req.method !== 'GET' && req.method !== 'HEAD') {
      res.writeHead(405, { 'content-type': 'text/plain; charset=utf-8' });
      res.end('405 Method Not Allowed');
      return;
    }
    serveStatic(req, res, url.pathname);
  } catch (error) {
    if (!res.headersSent) {
      res.writeHead(500, { 'content-type': 'text/plain; charset=utf-8' });
      res.end(`服务器内部错误：${error.message}`);
    } else {
      res.end();
    }
  }
});

server.on('error', (error) => {
  if (error.code === 'EADDRINUSE') console.error(`端口 ${options.port} 已被占用，请换一个端口：--port <端口>`);
  else console.error(`模拟器启动失败：${error.message}`);
  process.exit(1);
});

server.listen(options.port, '127.0.0.1', () => {
  console.log(`SmartHome 测试模拟器已启动：http://127.0.0.1:${options.port}`);
  console.log(`中枢服务地址：${options.hub}（页面通过本服务器的 /api 代理访问它的 /sim 接口）`);
  console.log('按 Ctrl+C 停止');
});
