// 测试中代替 fetch 的实现：基于 node:http，不使用 JS 层的定时器。
// 替换了系统定时器的测试里如果使用 fetch，fetch 创建的超时对象会在之后的测试里才被清理，
// 并且会从那个测试的计时队列里误删一个计时器，所以这样的测试改用这里的方法发请求。
import http from 'node:http';
import https from 'node:https';
import type { FetchLike } from '../../src/common/types.ts';

export const nodeFetch: FetchLike = (input, init = {}) =>
  new Promise((resolve, reject) => {
    const url = new URL(input instanceof URL ? input.href : input);
    const transport = url.protocol === 'https:' ? https : http;
    const request = transport.request(
      url,
      { method: init.method ?? 'GET', headers: { ...(init.headers ?? {}) }, agent: false },
      (response) => {
        const chunks: Buffer[] = [];
        response.on('data', (chunk: Buffer) => chunks.push(chunk));
        response.on('end', () => {
          const text = Buffer.concat(chunks).toString('utf8');
          const status = response.statusCode ?? 0;
          resolve({ ok: status >= 200 && status < 300, status, text: async () => text });
        });
        response.on('error', reject);
      },
    );
    init.signal?.addEventListener(
      'abort',
      () => {
        request.destroy(new Error('aborted'));
      },
      { once: true },
    );
    request.on('error', reject);
    if (init.body !== undefined) request.write(init.body);
    request.end();
  });
