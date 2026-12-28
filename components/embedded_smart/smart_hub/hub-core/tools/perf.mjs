// 测量各性能指标（各实现设计中的性能验收项，以及概要设计 5.2 节的四项时延目标）。
// 在电脑上的一个进程里启动中枢服务（使用模拟设备），行为识别服务、通知服务、hub-app 的 8766 接口用本机的替身代替。
//
// 用法：node tools/perf.mjs [--out 结果文件.json] [--data-dir 目录]
// 需要的 Node 不低于 22.18（直接运行 TypeScript 源文件）。
import fs from 'node:fs';
import http from 'node:http';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const args = process.argv.slice(2);
const opt = (name, fallback) => {
  const index = args.indexOf(name);
  return index >= 0 && args[index + 1] !== undefined ? args[index + 1] : fallback;
};
const outFile = opt('--out', '');
const nodeFetch = (input, init = {}) =>
  new Promise((resolve, reject) => {
    const url = new URL(input instanceof URL ? input.href : input);
    const request = http.request(url, { method: init.method ?? 'GET', headers: { ...(init.headers ?? {}) }, agent: false }, (response) => {
      const chunks = [];
      response.on('data', (chunk) => chunks.push(chunk));
      response.on('end', () => {
        const text = Buffer.concat(chunks).toString('utf8');
        resolve({ ok: (response.statusCode ?? 0) >= 200 && (response.statusCode ?? 0) < 300, status: response.statusCode ?? 0, text: async () => text });
      });
    });
    init.signal?.addEventListener('abort', () => request.destroy(new Error('aborted')), { once: true });
    request.on('error', reject);
    if (init.body !== undefined) request.write(init.body);
    request.end();
  });

async function stub(handler) {
  const server = http.createServer((req, res) => {
    const chunks = [];
    req.on('data', (chunk) => chunks.push(chunk));
    req.on('end', () => {
      const body = Buffer.concat(chunks).toString('utf8');
      Promise.resolve(handler(body, res)).catch(() => res.end());
    });
  });
  await new Promise((resolve) => server.listen(0, '127.0.0.1', resolve));
  const { port } = server.address();
  return { url: `http://127.0.0.1:${port}`, close: () => new Promise((resolve) => server.close(resolve)) };
}

const median = (values) => {
  const sorted = [...values].sort((a, b) => a - b);
  const middle = Math.floor(sorted.length / 2);
  return sorted.length % 2 === 1 ? sorted[middle] : (sorted[middle - 1] + sorted[middle]) / 2;
};
/** 重复测量 n 次，返回中位数（毫秒） */
function measure(n, run) {
  const samples = [];
  for (let i = 0; i < n; i += 1) {
    const started = performance.now();
    run(i);
    samples.push(performance.now() - started);
  }
  return median(samples);
}
const sleep = (ms) => new Promise((resolve) => setTimeout(resolve, ms));
const round = (value, digits = 2) => Math.round(value * 10 ** digits) / 10 ** digits;

const results = [];
const record = (id, item, target, value, unit = '毫秒') => {
  results.push({ id, item, target, value, unit, passed: value <= target });
};

const { createHub } = await import('../src/main.ts');


const dataDir = opt('--data-dir', fs.mkdtempSync(path.join(os.tmpdir(), 'hub-core-perf-')));
// 模拟设备的描述：自带的 15 台，再加 85 台灯，一共 100 台
const description = JSON.parse(fs.readFileSync(path.join(root, 'defaults', 'device', 'simulated-devices.json'), 'utf8'));
for (let i = 0; i < 85; i += 1) {
  description.devices.push({ deviceId: `perf.lamp_${i}`, name: `性能测试灯 ${i}`, type: 'light', room: 'living', properties: [{ name: 'switch', type: 'boolean' }], functionPoints: [{ name: 'switch', type: 'boolean', reversible: true, intrusion: 'passive', privacy: false }], events: [] });
}
fs.mkdirSync(path.join(dataDir, 'device'), { recursive: true });
fs.writeFileSync(path.join(dataDir, 'device', 'simulated-devices.json'), JSON.stringify(description));
let perceptionDelay = 0;
const vlm = await stub((_body, res) => {
  setTimeout(() => {
    res.writeHead(200, { 'content-type': 'application/json' });
    res.end(JSON.stringify({ activity: '读书', confidence: 0.9 }));
  }, perceptionDelay);
});
const gateway = await stub((_body, res) => {
  res.writeHead(200, { 'content-type': 'application/json' });
  res.end(JSON.stringify({ ok: true, reply: '好的' }));
});
const hub = await createHub({
  dataDir,
  port: 0,
  resourceDir: root,
  fetchImpl: nodeFetch,
  configOverrides: { agent: { url: `${gateway.url}/message`, timeoutMs: 5000 }, vlm: { url: `${vlm.url}/recognize`, timeoutMs: 3000 }, commandSettleMs: 300 },
});

try {
  const { device, dsl, gate, proactive, evolution } = hub;

  // ---- 端侧设备管理 03 §6.2 ----
  let emittedAt = 0;
  device.onEvent(() => {
    emittedAt = performance.now();
  });
  const p1 = measure(30, (i) => {
    device.simulated.setState('light.hallway', { brightness: (i % 100) + 1 });
  });
  record('TC-DEV-10', 'P1 状态上报到设备事件发出', 5, round(p1));
  record('TC-DEV-10', 'P2 100 台设备时的一次离线检查', 10, round(measure(30, () => device.checkOffline())));
  record('TC-DEV-10', 'P3 控制工具的校验（不含适配器发送）', 2, round(measure(200, () => device.controlTool.validate({ deviceId: 'light.hallway', set: { switch: true, brightness: 50 } }, Date.now())), 3));

  // ---- DSL 执行引擎 07 §9.2 ----
  let firstControlAt = 0;
  const originalControl = device.control.bind(device);
  device.control = (command) => {
    if (!firstControlAt) firstControlAt = performance.now();
    return originalControl(command);
  };
  const steps = Array.from({ length: 20 }, (_, i) => `  - target: device.light.hallway\n    set: { brightness: ${(i % 100) + 1} }\n`).join('');
  const text = `id: rule.perf.twenty\nname: 二十步\ntrigger:\n  intents: ["perf"]\nsteps:\n${steps}`;
  record('TC-DSL-18', 'P2 静态检查一个包含 20 个步骤的场景', 10, round(measure(30, () => dsl.compileScene(text))));
  dsl.submit(text, 'agent', true);
  firstControlAt = 0;
  const executeAt = performance.now();
  dsl.execute({ kind: 'scene', directiveId: 'perf-dir', sceneId: 'rule.perf.twenty', version: 0, requestId: 'perf-req', source: 'agent' });
  const dslP1 = firstControlAt ? firstControlAt - executeAt : Infinity;
  await sleep(1500);
  record('TC-DSL-18', 'P1 收到执行指令到开始执行第一步（不含等待设备生效）', 20, round(dslP1));

  // ---- 统一仲裁 06 §6.2 ----
  record('TC-GATE-14', 'P1 一个请求从提交到返回回执（不含执行）', 20, round(await (async () => {
    const samples = [];
    for (let i = 0; i < 30; i += 1) {
      const started = performance.now();
      await gate.request({ source: 'schedule', sceneId: 'rule.perf.twenty', urgency: 'convenience', notify: 'none', commands: [{ deviceId: 'light.hallway', points: ['brightness'] }], irreversible: false, touchesPrivacy: false, confirmed: false, memberId: undefined });
      samples.push(performance.now() - started);
    }
    return median(samples);
  })()));
  gate.reset();

  // ---- 主动服务引擎 04 §6.2、概要设计 5.2 ----
  dsl.submitRule('key: hallway_door_open\nname: 门开着\nall:\n  - device.door.hallway.open == true\n');
  for (let i = 0; i < 50; i += 1) dsl.submitRule(`key: perf_rule_${i}\nname: 规则 ${i}\nall:\n  - device.door.hallway.open == true\n`);
  for (let i = 0; i < 100; i += 1) dsl.submit(`id: rule.perf.scene_${i}\nname: 场景 ${i}\ntrigger:\n  segment: perf_rule_${i % 50}\nsteps:\n  - target: device.light.hallway\n    set: { brightness: ${(i % 100) + 1} }\n`, 'agent', true);
  const heapBefore = process.memoryUsage().heapUsed;
  // 门开、门关各测一次：第一次开门时 100 个场景同时被触发（之后受冷却时间和次数上限的限制，不再提议）
  const firstOpen = measure(1, () => device.simulated.setState('door.hallway', { open: true }));
  device.simulated.setState('door.hallway', { open: false });
  const proP1 = measure(10, (i) => device.simulated.setState('door.hallway', { open: i % 2 === 0 }));
  record('TC-PRO-15', 'P1 信号写入到评估完成（100 个场景、51 个规则信号，10 次的中位数）', 10, round(proP1));
  record('TC-SYS-07', '设备事件到达，到情境表更新和触发评估完成（100 个场景同时被触发的一次）', 10, round(firstOpen));
  record('TC-PRO-15', 'P2 100 个场景、50 个规则信号时的一次定时检查', 50, round(measure(10, () => proactive.tick())));
  const heapDelta = process.memoryUsage().heapUsed - heapBefore;
  record('TC-PRO-15', 'P3 常驻内存（100 个场景、50 个规则信号时的堆内存增量）', 30, round(heapDelta / 1024 / 1024), 'MB');
  await sleep(2000);

  // 概要设计 5.2 的另外三项时延
  dsl.submitRule('key: perf_reading\nname: perf 读书\nall:\n  - room.study.presence == 有人\n  - room.study.activity == 读书\n');
  perceptionDelay = 800;
  let writtenAt = 0;
  const originalSet = proactive.table.set.bind(proactive.table);
  proactive.table.set = (key, value, options) => {
    const outcome = originalSet(key, value, options);
    if (key === 'room.study.activity') writtenAt = performance.now();
    return outcome;
  };
  const requestAt = performance.now();
  device.simulated.setState('radar.study', { presence: true });
  while (!writtenAt) await sleep(20);
  record('TC-SYS-07', '识别请求发出到结果写回（识别服务 800 毫秒后返回）', 3000, round(writtenAt - requestAt));
  proactive.table.set = originalSet;

  let gateAt = 0;
  const originalGate = gate.request.bind(gate);
  gate.request = async (request) => {
    gateAt = performance.now();
    return originalGate(request);
  };
  dsl.submitRule('key: perf_door\nname: 门开\nall:\n  - device.door.hallway.open == true\n');
  dsl.submit('id: rule.perf.door_light\nname: 门开灯亮\nurgency: safety\ntrigger:\n  segment: perf_door\nsteps:\n  - target: device.light.hallway\n    set: { switch: true }\n', 'agent', true);
  device.simulated.setState('door.hallway', { open: false });
  await sleep(50);
  const proposalAt = performance.now();
  firstControlAt = 0;
  device.simulated.setState('door.hallway', { open: true });
  await sleep(50);
  record('TC-SYS-07', '提议发出到执行指令到达设备管理模块', 200, round(firstControlAt ? firstControlAt - proposalAt : Infinity));
  record('TC-SYS-07', '场景提议发出到收到仲裁回执', 3000, round(gateAt ? gateAt - proposalAt : Infinity));
  gate.request = originalGate;

  // ---- 持续进化 08 §6.2 ----
  const logs = path.join(dataDir, 'logs');
  const now = Date.now();
  let counter = 0;
  for (let day = 13; day >= 0; day -= 1) {
    const date = new Date(now - day * 86400000);
    const lines = [];
    for (let i = 0; i < 3572 && counter < 50000; i += 1, counter += 1) {
      const kind = i % 2 === 0 ? 'proposal' : 'execution';
      const data = kind === 'proposal' ? { proposalId: `p-${counter}`, sceneId: 'rule.perf.twenty', version: 1, requestId: `r-${counter}` } : { requestId: `r-${counter - 1}`, status: 'succeeded' };
      lines.push(JSON.stringify({ t: now - day * 86400000 + i, kind, module: 'perf', data }));
    }
    fs.writeFileSync(path.join(logs, `${date.getFullYear()}-${String(date.getMonth() + 1).padStart(2, '0')}-${String(date.getDate()).padStart(2, '0')}.jsonl`), lines.join('\n') + '\n');
  }
  const evoStarted = performance.now();
  await evolution.run();
  record('TC-EVO-10', 'P1 处理 14 天、5 万条日志的一次完整运行', 10000, round(performance.now() - evoStarted, 0));
} finally {
  await hub.stop();
  await vlm.close();
  await gateway.close();
  if (!outFile) fs.rmSync(dataDir, { recursive: true, force: true });
}

const width = Math.max(...results.map((item) => item.item.length));
for (const item of results) {
  const measured = `${String(item.value).padStart(8)} ${item.unit.padEnd(2)}`;
  console.log(`${item.id.padEnd(22)} ${item.item.padEnd(width, '　')}  实测 ${measured}  指标 ≤ ${item.target} ${item.unit}  ${item.passed ? '达标' : '未达标'}`);
}
if (outFile) {
  fs.mkdirSync(path.dirname(outFile), { recursive: true });
  const summary = {
    measuredAt: new Date().toISOString(),
    node: process.version,
    platform: `${os.platform()} ${os.arch()} ${os.cpus()[0]?.model ?? ''}`,
    note: '在电脑上测得，只作为参考；最终以板子上测得的数据为准',
    results,
  };
  fs.writeFileSync(outFile, JSON.stringify(summary, null, 2) + '\n');
  console.log(`\n结果已写入 ${outFile}`);
}
process.exit(results.every((item) => item.passed) ? 0 : 1);
