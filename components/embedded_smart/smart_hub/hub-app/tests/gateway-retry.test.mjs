// AgentGateway 对“新建会话后的第一句话收到 404”的处理（OPHE-7 补充指令 S2）。
// 运行真实的 AgentGateway.ets，只把 OpenHarmony 的 HTTP 接口换成替身，由替身扮演上游 OpenDesk。
// 运行方法见 tests/load-ets.mjs 的开头。
import test from 'node:test';
import assert from 'node:assert/strict';
import { sourceUrl } from './load-ets.mjs';
import { resetWorld, respond, world } from './stubs/world.mjs';

const { AgentGateway, GatewayError } = await import(sourceUrl('AgentGateway.ets'));
const SESSION_URL = 'http://127.0.0.1:4096/session';
const MESSAGE_URL = 'http://127.0.0.1:4096/session/ses_1/message';

/** 让替身上游记录收到的请求。notReadyTimes：新建会话后的头几句话返回 404 */
function upstream(options = {}) {
  const state = { sessions: 0, messages: 0, notReady: options.notReadyTimes ?? 0 };
  world().httpHandler = (url, request) => {
    if (url === SESSION_URL) {
      state.sessions += 1;
      return respond(200, { id: 'ses_1' });
    }
    if (url === MESSAGE_URL) {
      state.messages += 1;
      if (state.messages <= state.notReady) {
        return respond(404, { error: 'session not found' });
      }
      return respond(200, { parts: [{ type: 'text', text: '好的' }], info: { id: 'msg_1' } });
    }
    throw new Error(`测试没有准备这个地址：${url}`);
  };
  return state;
}

function readyGateway() {
  const gateway = new AgentGateway();
  gateway.isReady = () => true;
  return gateway;
}

test('S2-01 上游正常时只发送一次', async () => {
  resetWorld();
  const state = upstream();
  assert.equal(await readyGateway().message('你好'), '好的');
  assert.equal(state.messages, 1);
});

test('S2-02 新建会话后的第一句话收到 404：稍等后重发，调用方照常得到回答', async () => {
  resetWorld();
  const state = upstream({ notReadyTimes: 2 });
  assert.equal(await readyGateway().message('你好'), '好的');
  assert.equal(state.sessions, 1);
  assert.equal(state.messages, 3);
  assert.ok(world().logs.some((item) => item.level === 'warn' && item.message.includes('上游返回 404')));
});

test('S2-03 会话已经用过之后的 404 不重发，照旧把错误报告给调用方', async () => {
  resetWorld();
  const state = upstream({ notReadyTimes: 2 });
  const gateway = readyGateway();
  await gateway.message('你好');
  state.notReady = Number.MAX_SAFE_INTEGER;
  await assert.rejects(gateway.message('再来一次'), (error) => {
    return error instanceof GatewayError && error.status === 502 && error.upstreamStatus === 404;
  });
  assert.equal(state.messages, 4);
});

test('S2-04 重发的次数有上限；用尽之后报告错误，下一次对话重新创建会话', async () => {
  resetWorld();
  const state = upstream({ notReadyTimes: Number.MAX_SAFE_INTEGER });
  const gateway = readyGateway();
  await assert.rejects(gateway.message('你好'), (error) => {
    return error instanceof GatewayError && error.status === 502;
  });
  // 1 次加 5 次重发
  assert.equal(state.messages, 6);
  state.notReady = 0;
  assert.equal(await gateway.message('你好'), '好的');
  assert.equal(state.sessions, 2);
});
