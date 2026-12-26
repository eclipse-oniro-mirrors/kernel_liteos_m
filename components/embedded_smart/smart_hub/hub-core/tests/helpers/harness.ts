// 测试辅助：临时目录、时间的推进、日志的读取。
// 时间：测试中用 Node 测试工具替换系统的当前时间和定时器，可以推进到任意时刻（测试计划 4.2）。
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { afterEach, mock } from 'node:test';
import type { LogRecord } from '../../src/common/types.ts';

/** 项目根目录 */
export const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..', '..');
/** 自带的默认文件所在的目录 */
export const DEFAULTS_DIR = path.join(ROOT, 'defaults');

export function makeTempDir(prefix = 'hub-core-test-'): string {
  return fs.mkdtempSync(path.join(os.tmpdir(), prefix));
}

export function removeDir(dir: string): void {
  fs.rmSync(dir, { recursive: true, force: true });
}

/** 等待已经排队的异步处理跑完（不推进模拟的时间） */
export async function flush(rounds = 4): Promise<void> {
  for (let i = 0; i < rounds; i += 1) await new Promise<void>((resolve) => setImmediate(resolve));
}

/**
 * 每个测试结束后复位模拟的计时器。测试文件在顶部调用一次。
 *
 * 复位必须放在最后：Node 的模拟计时器会连同 node:timers 一起替换，fetch（undici）在模拟期间创建的超时对象
 * 如果在复位之后才被清除，会从下一个测试的计时队列里误删一个无关的计时器。
 * 所以各测试自己的清理（关闭替身服务、停止模块）放在 t.after 中，这里先等这些收尾完成，再复位。
 */
export function resetTimersAfterEach(): void {
  afterEach(async () => {
    await settleHttp();
    mock.timers.reset();
  });
}

/**
 * 让模拟期间发出的 HTTP 请求收尾：fetch 会在关闭连接时清理自己创建的超时对象，
 * 而清理工作有些要等定时器推进之后才做，所以在同一个模拟时段里推进几次，再复位。
 */
export async function settleHttp(): Promise<void> {
  for (let i = 0; i < 3; i += 1) {
    await flush(3);
    // 没有替换计时器的测试里不需要推进
    try {
      mock.timers.tick(5);
    } catch {
      return;
    }
  }
  await flush(5);
}

/** 替换系统的当前时间和定时器 */
export function useFakeTime(startAt?: string | number): number {
  const start = startAt === undefined ? Date.parse('2026-06-15T10:00:00+08:00') : typeof startAt === 'string' ? Date.parse(startAt) : startAt;
  mock.timers.reset();
  mock.timers.enable({ apis: ['Date', 'setTimeout', 'setInterval'], now: start });
  return start;
}

/** 把模拟的时间推进 ms 毫秒，期间让异步处理有机会进行 */
export async function advance(ms: number, stepMs = 50): Promise<void> {
  let left = ms;
  while (left > 0) {
    const step = Math.min(stepMs, left);
    mock.timers.tick(step);
    await flush();
    left -= step;
  }
}

/** 只推进定时器，不让出执行权（用于检查某一个时刻之前没有动作） */
export function tick(ms: number): void {
  mock.timers.tick(ms);
}

/** 用真实的时间等待 */
export function sleep(ms: number): Promise<void> {
  return new Promise((resolve) => setTimeout(resolve, ms));
}

export function readJson(file: string): unknown {
  return JSON.parse(fs.readFileSync(file, 'utf8'));
}

/** 读出一个日志文件中的全部记录 */
export function readJsonl(file: string): LogRecord[] {
  return fs
    .readFileSync(file, 'utf8')
    .split('\n')
    .filter((line) => line.trim() !== '')
    .map((line) => JSON.parse(line) as LogRecord);
}
