// POST /cancel 的修复（OPHE-7 返工第 2 项）。运行真实的 AgentGateway.ets，从接口的请求处理函数开始调用，
// 只把 OpenHarmony 的 HTTP 接口和 TCP 连接换成替身，由替身扮演上游 OpenDesk 和调用方。
// 运行方法见 tests/load-ets.mjs 的开头。
import test from 'node:test';
import assert from 'node:assert/strict';
import { sourceUrl } from './load-ets.mjs';
import { resetWorld, respond, until, world } from './stubs/world.mjs';

const { AgentGateway } = await import(sourceUrl('AgentGateway.ets'));
const SESSION_URL = 'http://127.0.0.1:4096/session';
const MESSAGE_URL = 'http://127.0.0.1:4096/session/ses_1/message';
const ABORT_URL = 'http://127.0.0.1:4096/session/ses_1/abort';

/**
 * 替身上游。收到的一句话先不回复，等测试调用 finish() 再返回，用来模拟“Agent 正在处理”。
 * aborts 按顺序记录收到中止请求时的方法和请求体。
 */
function upstream() {
  const state = { sessions: 0, aborts: [], received: false, finish: undefined };
  world().httpHandler = (url, request) => {
    if (url === SESSION_URL) {
      state.sessions += 1;
      return respond(200, { id: 'ses_1' });
    }
    if (url === ABORT_URL) {
      state.aborts.push({ method: request.method, body: request.extraData });
      return respond(200, true);
    }
    if (url === MESSAGE_URL) {
      state.received = true;
      return new Promise((resolve) => {
        state.finish = (message) => resolve({ responseCode: 200, result: JSON.stringify(message) });
      });
    }
    throw new Error(`测试没有准备这个地址：${url}`);
  };
  return state;
}

/** 调用方的一条连接：记录网关写回来的内容 */
function connection() {
  const sent = [];
  const client = {
    async send(options) {
      sent.push(Buffer.from(options.data).toString('utf8'));
    },
    off() {},
    async close() {}
  };
  const state = { client, data: new Uint8Array(0), handled: false, broken: false, onBroken: () => {}, pending: Promise.resolve() };
  return { state, sent };
}

/** 把网关写回的内容拆成状态码、响应体，以及流式响应中的各个事件 */
function parse(sent) {
  const raw = sent.join('');
  const separator = raw.indexOf('\r\n\r\n');
  const status = Number(raw.slice(0, separator).split(' ')[1]);
  const rest = raw.slice(separator + 4);
  // 流式响应的每个事件占一段，以 data: 开头
  const data = rest.split('\n\n').filter((block) => block.startsWith('data: '));
  const events = data.map((block) => JSON.parse(block.slice('data: '.length)));
  return { status, payload: data.length > 0 ? undefined : rest, events };
}

/** 像接口的入口一样处理一个请求，返回状态码和响应体 */
async function call(gateway, method, path, body = '') {
  const link = connection();
  await gateway.handleRequest(link.state, { method, path, body });
  return parse(link.sent);
}

function readyGateway() {
  const gateway = new AgentGateway();
  gateway.isReady = () => true;
  return gateway;
}

/** 发起一轮对话，等上游收到这句话（此时 Agent 正忙） */
async function startTurn(gateway, state, stream = false) {
  const body = JSON.stringify(stream ? { text: '写一篇短文', stream: true } : { text: '写一篇短文' });
  const link = connection();
  const done = gateway.handleRequest(link.state, { method: 'POST', path: '/message', body });
  await until(() => state.received, 4000, '上游收到这句话');
  return { done, link };
}

test('CANCEL-01 Agent 正忙时 POST /cancel：向上游发出中止请求，请求体是 {}，接口返回 200 和 {"ok":true}', async () => {
  resetWorld();
  const state = upstream();
  const gateway = readyGateway();
  const turn = await startTurn(gateway, state);
  assert.equal(gateway.isBusy(), true);

  const cancel = await call(gateway, 'POST', '/cancel');
  assert.deepEqual(state.aborts, [{ method: 'POST', body: '{}' }]);
  assert.equal(cancel.status, 200);
  assert.equal(cancel.payload, '{"ok":true}');

  // 上游中止了这一轮，随后结束这次请求：非流式的调用方得到明确的结果，busy 回到 false
  state.finish({ info: { id: 'msg_1' }, parts: [] });
  await turn.done;
  const reply = parse(turn.link.sent);
  assert.equal(reply.status, 200);
  assert.equal(reply.payload, JSON.stringify({ ok: true, reply: '（Agent 没有返回文字内容）' }));
  assert.equal(gateway.isBusy(), false);
  const health = await call(gateway, 'GET', '/health');
  assert.equal(JSON.parse(health.payload).busy, false);
});

test('CANCEL-02 进行中的流式对话在中止之后以 done 事件结束', async () => {
  resetWorld();
  const state = upstream();
  const gateway = readyGateway();
  const turn = await startTurn(gateway, state, true);

  const cancel = await call(gateway, 'POST', '/cancel');
  assert.deepEqual(state.aborts, [{ method: 'POST', body: '{}' }]);
  assert.equal(cancel.payload, '{"ok":true}');

  // 上游被中止时返回已经生成的一部分
  state.finish({ info: { id: 'msg_1' }, parts: [{ type: 'text', text: '已经生成的一部分' }] });
  await turn.done;
  const done = parse(turn.link.sent).events.pop();
  assert.equal(done.type, 'done');
  assert.equal(done.ok, true);
  assert.equal(gateway.isBusy(), false);
});

test('CANCEL-03 Agent 不忙时 POST /cancel：不向上游发出请求，返回 200 和 {"ok":true}', async () => {
  resetWorld();
  const state = upstream();
  const gateway = readyGateway();

  const idle = await call(gateway, 'POST', '/cancel');
  assert.equal(idle.status, 200);
  assert.equal(idle.payload, '{"ok":true}');

  // 一轮对话结束之后再调用，同样不向上游发出请求
  world().httpHandler = (url, request) => (url === SESSION_URL ? respond(200, { id: 'ses_1' })
    : respond(200, { info: { id: 'msg_1' }, parts: [{ type: 'text', text: '好的' }] }));
  const turn = await call(gateway, 'POST', '/message', JSON.stringify({ text: '你好' }));
  assert.equal(JSON.parse(turn.payload).reply, '好的');
  const afterTurn = await call(gateway, 'POST', '/cancel');
  assert.equal(afterTurn.status, 200);
  assert.equal(afterTurn.payload, '{"ok":true}');
  assert.deepEqual(state.aborts, []);
});
