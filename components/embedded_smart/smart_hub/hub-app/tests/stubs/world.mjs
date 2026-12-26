// 测试共用的一套替身：进程表、HTTP 请求、日志和文件操作。
// 每个测试开始时调用 resetWorld()，再按需要设置 world().hub、world().agent 的行为。

import fs from 'node:fs';

// OpenHarmony 上 setTimeout 返回数字，源文件用它判断“是否已经安排了一次调用”；Node 返回的是对象。
// 这里换成相同的做法，源文件不用为测试改动。
const realSetTimeout = globalThis.setTimeout;
const realClearTimeout = globalThis.clearTimeout;
const timerHandles = new Map();
let nextHandle = 1;
globalThis.setTimeout = (callback, ms, ...args) => {
  const timer = realSetTimeout(callback, ms, ...args);
  timerHandles.set(nextHandle, timer);
  return nextHandle++;
};
globalThis.clearTimeout = (handle) => {
  const timer = timerHandles.get(handle);
  if (timer) {
    realClearTimeout(timer);
    timerHandles.delete(handle);
  }
};

export const HUB_HEALTH_URL = 'http://127.0.0.1:8767/health';
export const AGENT_HEALTH_URL = 'http://127.0.0.1:4096/global/health';

/** OpenHarmony 接口的替身在运行时读取这里的状态 */
const state = {
  /** 按发生顺序记录的事件：hub:start、hub:ready、agent:start、agent:ready、hub:stop、agent:stop 等 */
  events: [],
  /** 日志：{ level, tag, message } */
  logs: [],
  /** 已创建的进程，按创建顺序。每项：{ pid, path, argv, cwd, env, logFile, alive, status }；path 是加载器，argv 不含 argv[0] */
  processes: [],
  /** 进程编号的起点 */
  nextPid: 1000,
  /** 模拟板子上的两个服务。readyDelayMs：进程启动后隔多久才就绪；exitOnStart：启动后立即退出 */
  hub: {},
  agent: {},
  /** 自定义的 HTTP 处理函数：(url, options) => Promise<{ responseCode, result }>；返回 undefined 表示按默认规则处理 */
  httpHandler: undefined,
  /** AgentGateway 的替身，由 fake-gateway.mjs 登记 */
  gateway: undefined
};

export function world() {
  return state;
}

export function resetWorld(options = {}) {
  state.events = [];
  state.logs = [];
  state.processes = [];
  state.httpHandler = undefined;
  state.hub = { running: false, ready: false, readyDelayMs: 0, exitOnStart: false, starts: 0, ...options.hub };
  state.agent = { running: false, ready: false, readyDelayMs: 0, exitOnStart: false, starts: 0, ...options.agent };
}

export function log(level, tag, message) {
  state.logs.push({ level, tag, message: `${message}` });
}

export function respond(responseCode, body) {
  return Promise.resolve({ responseCode, result: JSON.stringify(body) });
}

/** 默认的规则：两个服务各自在进程运行且已就绪时返回 200，其余情况连接失败 */
function defaultHttp(url) {
  if (url === HUB_HEALTH_URL) {
    return state.hub.running && state.hub.ready ? respond(200, { ok: true }) : Promise.reject(new Error('连接被拒绝'));
  }
  if (url === AGENT_HEALTH_URL) {
    return state.agent.running && state.agent.ready ? respond(200, { ok: true }) : Promise.reject(new Error('连接被拒绝'));
  }
  return Promise.reject(new Error(`测试没有准备这个地址：${url}`));
}

/** 按要运行的脚本区分两个进程，返回它的名字 */
function nameOf(script) {
  if (script.endsWith('hub/hub.js')) {
    return 'hub';
  }
  if (script.endsWith('cli/opendesk')) {
    return 'agent';
  }
  return undefined;
}

// ---- @kit.NetworkKit ----
export const kit = {
  http: {
    createHttp() {
      return {
        request(url, options) {
          const custom = state.httpHandler ? state.httpHandler(url, options) : undefined;
          return custom ?? defaultHttp(url);
        },
        destroy() {}
      };
    },
    RequestMethod: { GET: 'GET', POST: 'POST' },
    HttpDataType: { STRING: 'STRING' }
  }
};

// ---- libhub_process.so ----
function startProcess(loader, argv, cwd, env, logFile) {
  const pid = state.nextPid++;
  // argv：--library-path <目录> <node> <脚本> <脚本的参数...>
  const name = nameOf(argv[3] ?? '');
  if (!name) {
    throw new Error(`测试不认识这个进程：${argv.join(' ')}`);
  }
  const service = state[name];
  const proc = { pid, name, path: loader, argv: [...argv], cwd, env: [...env], logFile, alive: true, status: 0 };
  state.processes.push(proc);
  state.events.push(`${name}:start`);
  service.running = true;
  service.ready = false;
  service.starts += 1;
  if (service.exitOnStart) {
    // 模拟启动后立即退出：下一次查询时进程已经结束
    setImmediate(() => {
      if (proc.alive) {
        end(proc, 1);
      }
    });
  } else if (service.readyDelayMs) {
    setTimeout(() => {
      if (proc.alive) {
        service.ready = true;
        state.events.push(`${name}:ready`);
      }
    }, service.readyDelayMs);
  } else {
    service.ready = true;
    state.events.push(`${name}:ready`);
  }
  return pid;
}

function isProcessAlive(pid) {
  const proc = state.processes.find((item) => item.pid === pid);
  return proc !== undefined && proc.alive;
}

/** 进程结束：退出时主动结束的记为 stop，其余（崩溃、被系统终止）记为 exit */
function end(proc, status, how) {
  proc.alive = false;
  proc.status = status;
  const service = state[proc.name];
  service.running = false;
  service.ready = false;
  state.events.push(`${proc.name}:${how}`);
}

function stopProcess(pid) {
  const proc = state.processes.find((item) => item.pid === pid);
  if (proc && proc.alive) {
    end(proc, 0, 'stop');
  }
  return true;
}

function getExitStatus(pid) {
  const proc = state.processes.find((item) => item.pid === pid);
  return proc && !proc.alive ? proc.status : -1;
}

export const hubProcess = { startProcess, isProcessAlive, stopProcess, getExitStatus, chmodPath: () => true };

/** 让一个正在运行的进程退出（模拟崩溃或者被系统终止） */
export function killProcess(proc, status = 1) {
  end(proc, status, 'exit');
}

/** 最新启动的那个进程 */
export function latestProcess(name) {
  return [...state.processes].reverse().find((proc) => proc.name === name);
}

/** 登记一个上一轮应用留下的进程，测试 stopStale */
export function staleProcess(script) {
  const pid = startProcess('/files/rt/ld-linux-aarch64.so.1',
    ['--library-path', '/files/rt', '/files/rt/node', script], '/files', [], '/files/logs/stale.log');
  return state.processes.find((proc) => proc.pid === pid);
}

// ---- 文件操作：直接使用电脑上的文件系统 ----
export const fileIo = {
  OpenMode: { READ_ONLY: 0, WRITE_ONLY: 1, READ_WRITE: 2, CREATE: 4, TRUNC: 8 },
  readTextSync: (p) => fs.readFileSync(p, 'utf8'),
  openSync: (p) => ({ fd: fs.openSync(p, 'w') }),
  writeSync: (fd, data) => fs.writeSync(fd, data),
  closeSync: (file) => fs.closeSync(file.fd),
  accessSync: (p) => fs.existsSync(p)
};

export function sleep(ms) {
  return new Promise((resolve) => setTimeout(resolve, ms));
}

/** 等到条件成立，超过 timeoutMs 还不成立时抛出错误 */
export async function until(condition, timeoutMs = 8000, label = '条件') {
  const deadline = Date.now() + timeoutMs;
  while (!condition()) {
    if (Date.now() > deadline) {
      throw new Error(`等待超时：${label}`);
    }
    await sleep(20);
  }
}
