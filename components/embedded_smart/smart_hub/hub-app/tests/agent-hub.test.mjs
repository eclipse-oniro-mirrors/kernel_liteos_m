// AgentHub 的启动顺序和看护逻辑（开发方案 3.3 节，T9）。在电脑上运行真实的 AgentHub.ets、
// HubCoreProcess.ets、AgentProcess.ets、SandboxProcess.ets，只把 OpenHarmony 的接口换成替身：
// 不启动真实的进程，也不访问网络。运行方法见 tests/load-ets.mjs 的开头。
//
// 用例编号对应 OPHE-7 的验收标准（在开发板上验证的那几条）在电脑上能验证的部分：
//   T9-01  启动顺序（验收标准 1 的前半部分）        T9-05  中枢服务启动失败
//   T9-02  中枢服务未就绪时不启动 Agent            T9-06  中枢服务在 Agent 启动期间退出
//   T9-03  中枢服务退出后的重启联动（验收标准 3）    T9-07  应用重启时结束遗留的进程
//   T9-04  Agent 退出时只重启 Agent                 T9-08  重启的间隔，以及不重复安排重启
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { AGENT_DIR, aliases, sourceUrl } from './load-ets.mjs';
import { killProcess, latestProcess, resetWorld, sleep, staleProcess, until, world } from './stubs/world.mjs';

const stub = (name) => new URL(`./stubs/${name}`, import.meta.url).href;
aliases.set(AGENT_DIR + 'AgentGateway.ets', stub('fake-gateway.mjs'));
aliases.set(AGENT_DIR + 'AgentRuntime.ets', stub('fake-agent-runtime.mjs'));

const { AgentHub } = await import(sourceUrl('AgentHub.ets'));

/** 本轮测试用的应用沙箱目录；进程号文件会写到这里 */
function sandbox() {
  return fs.mkdtempSync(path.join(os.tmpdir(), 'hub-app-test-')).replace(/\\/g, '/');
}

/** 启动并等到就绪 */
async function startReady(hub, filesDir) {
  const done = hub.start({}, filesDir);
  await done;
  assert.equal(hub.getState(), 'ready', hub.getDetail());
}

test.afterEach(() => {
  AgentHub.getInstance().stop();
});

test('T9-01 首次启动：开放接口，安装运行时，中枢服务就绪之后才启动 Agent', async () => {
  resetWorld();
  const hub = AgentHub.getInstance();
  const filesDir = sandbox();
  await startReady(hub, filesDir);

  assert.deepEqual(world().events, [
    'gateway:listen', 'runtime:ensure', 'hub:start', 'hub:ready', 'agent:start', 'agent:ready', 'gateway:resetSession'
  ]);
  assert.equal(hub.getDetail(), '');

  // 中枢服务：用运行时里的 Node 和加载器启动，四个启动参数指向沙箱中的目录
  const hubProcess = latestProcess('hub');
  assert.equal(hubProcess.path, `${filesDir}/rt/ld-linux-aarch64.so.1`);
  assert.deepEqual(hubProcess.argv, [
    '--library-path', `${filesDir}/rt`, `${filesDir}/rt/node`, `${filesDir}/hub/hub.js`,
    '--data-dir', `${filesDir}/hub-data`,
    '--port', '8767',
    '--opendesk-config-dir', `${filesDir}/cfg`,
    '--agent-workdir', `${filesDir}/workspace`
  ]);
  assert.equal(hubProcess.logFile, `${filesDir}/logs/hub-core.log`);
  assert.equal(fs.readFileSync(`${filesDir}/hub-core.pid`, 'utf8'), `${hubProcess.pid}\n`);

  // Agent 的启动参数与改动之前相同
  const agent = latestProcess('agent');
  assert.deepEqual(agent.argv, [
    '--library-path', `${filesDir}/rt`, `${filesDir}/rt/node`, `${filesDir}/cli/opendesk`, 'serve',
    '--hostname', '127.0.0.1', '--port', '4096', '--config-directory', `${filesDir}/cfg`
  ]);
  assert.equal(agent.cwd, `${filesDir}/workspace`);

  // 两个进程的环境变量相同：都加载系统调用垫片
  assert.deepEqual(hubProcess.env, agent.env);
  assert.ok(hubProcess.env.includes(`LD_PRELOAD=${filesDir}/rt/libsyscall_shim.so`));
  assert.ok(hubProcess.env.includes('GLIBC_TUNABLES=glibc.pthread.rseq=0'));
});

test('T9-02 中枢服务尚未就绪时不启动 Agent，此时接口报告的状态是 starting', async () => {
  resetWorld({ hub: { readyDelayMs: 1500 } });
  const hub = AgentHub.getInstance();
  const starting = hub.start({}, sandbox());
  await until(() => world().events.includes('hub:start'));
  await sleep(600);
  assert.deepEqual(world().events, ['gateway:listen', 'runtime:ensure', 'hub:start']);
  assert.equal(hub.getState(), 'starting');
  assert.equal(hub.getDetail(), '正在启动中枢服务');
  await starting;
  assert.equal(hub.getState(), 'ready');
  const order = world().events;
  assert.ok(order.indexOf('hub:ready') < order.indexOf('agent:start'));
});

test('T9-03 中枢服务进程退出：结束 Agent，重启中枢服务，等它就绪后再重启 Agent', async () => {
  resetWorld();
  const hub = AgentHub.getInstance();
  const filesDir = sandbox();
  await startReady(hub, filesDir);
  const firstHub = latestProcess('hub');
  const firstAgent = latestProcess('agent');
  world().events.length = 0;

  killProcess(firstHub);
  // 进程退出后接口立即报告未就绪；看护逻辑在 3 秒内发现并安排重启
  assert.equal(world().gateway.isReady(), false);
  await until(() => hub.getDetail().includes('中枢服务进程已退出'), 6000, '看护逻辑发现中枢服务退出');
  assert.equal(hub.getState(), 'starting');
  assert.ok(hub.getDetail().endsWith('1 秒后重启'), hub.getDetail());
  await until(() => hub.getState() === 'ready', 8000, '重启后就绪');

  assert.deepEqual(world().events, [
    'hub:exit', 'gateway:resetSession', 'agent:stop', 'hub:start', 'hub:ready', 'agent:start', 'agent:ready',
    'gateway:resetSession'
  ]);
  assert.equal(firstAgent.alive, false);
  assert.equal(world().hub.starts, 2);
  assert.equal(world().agent.starts, 2);
  assert.deepEqual(latestProcess('hub').argv, firstHub.argv);
});

test('T9-04 Agent 进程退出：只重启 Agent，运行中的中枢服务不重启', async () => {
  resetWorld();
  const hub = AgentHub.getInstance();
  await startReady(hub, sandbox());
  const runningHub = latestProcess('hub');
  world().events.length = 0;

  killProcess(latestProcess('agent'));
  await until(() => world().agent.starts === 2, 8000, 'Agent 重新启动');
  await until(() => hub.getState() === 'ready', 8000, 'Agent 重启后就绪');
  assert.deepEqual(world().events, ['agent:exit', 'gateway:resetSession', 'agent:start', 'agent:ready', 'gateway:resetSession']);
  assert.equal(runningHub.alive, true);
  assert.equal(world().hub.starts, 1);
  assert.equal(world().agent.starts, 2);
});

test('T9-05 中枢服务重启失败：状态为 failed 并说明原因，之后看护逻辑按间隔继续重启', async () => {
  resetWorld();
  const hub = AgentHub.getInstance();
  await startReady(hub, sandbox());
  world().events.length = 0;

  killProcess(latestProcess('hub'));
  world().hub.exitOnStart = true;
  // 等看护逻辑安排的第一次重启结束：中枢服务启动后即退出
  await until(() => hub.getState() === 'failed', 10000, '进入 failed');
  assert.ok(hub.getDetail().includes('hub-core 进程启动后即退出'), hub.getDetail());
  assert.ok(hub.getDetail().includes('logs/hub-core.log'));
  assert.equal(latestProcess('agent').alive, false, 'Agent 已随中枢服务一起结束');
  assert.deepEqual(world().events.slice(0, 4), ['hub:exit', 'gateway:resetSession', 'agent:stop', 'hub:start']);

  // 看护逻辑不放弃：下一次检查再安排一次重启，间隔比上一次长
  world().events.length = 0;
  hub.checkProcesses();
  assert.equal(hub.getState(), 'starting');
  assert.ok(hub.getDetail().endsWith('2 秒后重启'), hub.getDetail());
  world().hub.exitOnStart = false;
  await until(() => hub.getState() === 'ready', 10000, '再次重启后就绪');
  assert.deepEqual(world().events, ['gateway:resetSession', 'hub:start', 'hub:ready', 'agent:start', 'agent:ready',
    'gateway:resetSession']);
});

test('T9-06 中枢服务在 Agent 启动期间退出：这一轮启动失败，随后两个进程一起重启', async () => {
  resetWorld({ agent: { readyDelayMs: 1500 } });
  const hub = AgentHub.getInstance();
  const filesDir = sandbox();
  const starting = hub.start({}, filesDir);
  await until(() => world().events.includes('agent:start'));
  killProcess(latestProcess('hub'));
  await starting;
  assert.equal(hub.getState(), 'failed');
  assert.equal(hub.getDetail(), '中枢服务在 Agent 启动期间退出');

  hub.checkProcesses();
  await until(() => hub.getState() === 'ready', 10000, '重启后就绪');
  assert.equal(world().hub.starts, 2);
  assert.equal(world().agent.starts, 2);
  assert.equal(latestProcess('hub').alive, true);
  assert.equal(latestProcess('agent').alive, true);
});

test('T9-07 应用重新启动时，先结束上一轮留下的两个进程，再启动新的', async () => {
  resetWorld();
  const filesDir = sandbox();
  const staleHub = staleProcess('/files/hub/hub.js');
  const staleAgent = staleProcess('/files/cli/opendesk');
  fs.writeFileSync(`${filesDir}/hub-core.pid`, `${staleHub.pid}\n`);
  fs.writeFileSync(`${filesDir}/agent.pid`, `${staleAgent.pid}\n`);
  world().events.length = 0;

  await startReady(AgentHub.getInstance(), filesDir);
  assert.equal(staleHub.alive, false);
  assert.equal(staleAgent.alive, false);
  // 先结束 Agent，再结束中枢服务
  assert.equal(world().events[1], 'agent:stop');
  assert.equal(world().events[2], 'hub:stop');
  assert.equal(world().events[3], 'runtime:ensure');
});

test('T9-08 重启成功的进程再次退出时仍从 1 秒开始；已经安排了重启时，不重复安排', async () => {
  resetWorld();
  const hub = AgentHub.getInstance();
  await startReady(hub, sandbox());

  // 与改动之前的规则相同：每次启动成功之后，间隔恢复为最初的那一个
  for (let round = 0; round < 3; round++) {
    killProcess(latestProcess('agent'));
    hub.checkProcesses();
    assert.equal(hub.getState(), 'starting');
    assert.ok(hub.getDetail().endsWith('1 秒后重启'), hub.getDetail());
    // 间隔内看护逻辑又检查了几次：都不再安排重启
    for (let i = 0; i < 4; i++) {
      hub.checkProcesses();
      assert.ok(hub.getDetail().endsWith('1 秒后重启'), hub.getDetail());
    }
    await until(() => world().agent.starts === round + 2, 8000, 'Agent 重新启动');
    await until(() => hub.getState() === 'ready', 8000, 'Agent 重启后就绪');
  }
  // 每次退出只重启一次
  assert.equal(world().agent.starts, 4);
  assert.equal(world().hub.starts, 1);
  await sleep(1500);
  assert.equal(world().agent.starts, 4);
});

test('应用停止时结束两个进程', async () => {
  resetWorld();
  const hub = AgentHub.getInstance();
  await startReady(hub, sandbox());
  world().events.length = 0;
  hub.stop();
  assert.equal(hub.getState(), 'stopped');
  assert.deepEqual(world().events, ['agent:stop', 'hub:stop']);
});
