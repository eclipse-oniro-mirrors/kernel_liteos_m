// 读取数据目录下的 config.json（02 §5）。
// 没有写的项使用默认值；无法识别的项也使用默认值；类型不对的项使用默认值并写一条警告日志。
// 带点的配置项（如 agent.url）在文件中既可以写成嵌套的对象 { "agent": { "url": … } }，也可以写成带点的键。
import fs from 'node:fs';
import path from 'node:path';
import type { Recorder } from './types.ts';

export interface HubConfig {
  /** 设备超过这个时长没有消息，视为离线 */
  offlineTimeoutMs: number;
  /** 指令下发后，等待设备生效的时间 */
  commandSettleMs: number;
  /** 同一个场景两次触发之间的最小间隔 */
  sceneCooldownMs: number;
  /** 准入打分的放行阈值 */
  admitThreshold: number;
  /** 请求放行后，它占用的资源保留的时长 */
  conflictHoldMs: number;
  /** 声纹识别的置信度达到这个值，才认定为对应的成员 */
  identifyConfidence: number;
  /** 仲裁放行后，等待执行结果的时间。超过后工具返回“已开始执行” */
  actionWaitMs: number;
  /** hub-app 的本地接口 */
  agent: { url: string; timeoutMs: number };
  /** 行为识别服务 */
  vlm: { url: string; timeoutMs: number };
  /** hub-app 的本地接口，OneConnect 适配器通过它查询接入的设备；url 留空时不接入 OneConnect 设备。
   *  查询是发给本机的只读请求，等待的时间固定在适配器里，不单独配置 */
  oneconnect: { url: string };
  /** 本地语音合成服务 */
  voice: { url: string };
  /** 手机 App 接收提示的服务 */
  push: { url: string };
  /** 持续进化模块每天运行的时刻 */
  evolution: { time: string };
}

/** agent.timeoutMs 的默认值是 270000 毫秒：比 hub-app 等待上游的 300000 毫秒少 30 秒，中枢服务来得及先取消对话（开发方案 2.4）。 */
export const DEFAULT_CONFIG: HubConfig = {
  offlineTimeoutMs: 60000,
  commandSettleMs: 1500,
  sceneCooldownMs: 600000,
  admitThreshold: 1,
  conflictHoldMs: 30000,
  identifyConfidence: 0.8,
  actionWaitMs: 30000,
  agent: { url: 'http://127.0.0.1:8766/message', timeoutMs: 270000 },
  vlm: { url: '', timeoutMs: 5000 },
  oneconnect: { url: 'http://127.0.0.1:8766' },
  voice: { url: '' },
  push: { url: '' },
  evolution: { time: '03:00' },
};

export const CONFIG_FILE = 'config.json';

type Rule = { kind: 'number' | 'string' | 'url' | 'time'; min?: number; max?: number };

const RULES: Record<string, Rule> = {
  offlineTimeoutMs: { kind: 'number', min: 1 },
  commandSettleMs: { kind: 'number', min: 0 },
  sceneCooldownMs: { kind: 'number', min: 0 },
  admitThreshold: { kind: 'number', min: 0 },
  conflictHoldMs: { kind: 'number', min: 0 },
  identifyConfidence: { kind: 'number', min: 0, max: 1 },
  actionWaitMs: { kind: 'number', min: 1 },
  'agent.url': { kind: 'url' },
  'agent.timeoutMs': { kind: 'number', min: 1 },
  'vlm.url': { kind: 'url' },
  'vlm.timeoutMs': { kind: 'number', min: 1 },
  'oneconnect.url': { kind: 'url' },
  'voice.url': { kind: 'url' },
  'push.url': { kind: 'url' },
  'evolution.time': { kind: 'time' },
};

function setConfigValue(config: HubConfig, key: string, value: unknown): void {
  const [group, name] = key.split('.');
  const target = config as unknown as Record<string, unknown>;
  if (name === undefined) target[key] = value;
  else (target[group] as Record<string, unknown>)[name] = value;
}

/** 把文件中的内容整理成“带点的配置项 → 值”。嵌套一层的对象展开成带点的键，更深的结构原样保留为未知项。 */
function flatten(raw: Record<string, unknown>): Map<string, unknown> {
  const flat = new Map<string, unknown>();
  const isPlainObject = (value: unknown): value is Record<string, unknown> =>
    typeof value === 'object' && value !== null && !Array.isArray(value);
  for (const [key, value] of Object.entries(raw)) {
    if (isPlainObject(value)) {
      for (const [child, childValue] of Object.entries(value)) flat.set(`${key}.${child}`, childValue);
    } else {
      flat.set(key, value);
    }
  }
  return flat;
}

function valid(rule: Rule, value: unknown): boolean {
  switch (rule.kind) {
    case 'number':
      return typeof value === 'number' && Number.isFinite(value) && value >= (rule.min ?? 0) && value <= (rule.max ?? Number.POSITIVE_INFINITY);
    case 'string':
      return typeof value === 'string';
    case 'url':
      if (typeof value !== 'string') return false;
      if (value === '') return true;
      try {
        const url = new URL(value);
        return url.protocol === 'http:' || url.protocol === 'https:';
      } catch {
        return false;
      }
    case 'time':
      return typeof value === 'string' && /^([01]\d|2[0-3]):[0-5]\d$/.test(value);
  }
}

const TYPE_NAME: Record<Rule['kind'], string> = { number: '非负数', string: '字符串', url: 'http 或 https 地址', time: '时刻（HH:MM）' };

/** 读取配置文件。文件不存在或无法解析时全部使用默认值；无法解析时写一条警告日志。 */
export function loadConfig(dataDir: string, log: Recorder): HubConfig {
  const config: HubConfig = structuredClone(DEFAULT_CONFIG);
  const file = path.join(dataDir, CONFIG_FILE);
  let text: string;
  try {
    text = fs.readFileSync(file, 'utf8');
  } catch (error) {
    if ((error as NodeJS.ErrnoException).code === 'ENOENT') return config;
    log.warn('读取配置文件失败，全部使用默认值', { file, error: String((error as Error).message) });
    return config;
  }
  let raw: unknown;
  try {
    raw = JSON.parse(text);
  } catch (error) {
    log.warn('配置文件无法解析，全部使用默认值', { file, error: String((error as Error).message) });
    return config;
  }
  if (typeof raw !== 'object' || raw === null || Array.isArray(raw)) {
    log.warn('配置文件的内容不是一个对象，全部使用默认值', { file });
    return config;
  }
  const unknown: string[] = [];
  for (const [key, value] of flatten(raw as Record<string, unknown>)) {
    const rule = RULES[key];
    if (!rule) {
      unknown.push(key);
      continue;
    }
    if (valid(rule, value)) {
      setConfigValue(config, key, value);
    } else {
      log.warn('配置项的值不合法，使用默认值', { key, expected: TYPE_NAME[rule.kind] });
    }
  }
  if (unknown.length > 0) log.info('忽略了没有定义的配置项', { keys: unknown });
  return config;
}
