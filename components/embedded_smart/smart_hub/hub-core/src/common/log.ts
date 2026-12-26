// 日志的写入与读取（02 §6）。
//
// 写入 append(record)：记录先进入内存缓冲区。缓冲区满 500 条，或距上次写入满 5 秒时，写入文件。
// 文件：数据目录下 logs/日期.jsonl，一行一条记录，日期按本地时间。
// 清理：每天第一次写入时，删除 180 天前的日志文件。
// 写入失败时只丢弃这一批并计数，不向上抛出（01 §7）。
// 读取 read(from, to, kinds?)：返回指定时间范围内、指定类型的记录，按时间升序。
//   已经写入文件的记录和还在缓冲区里的记录一起返回，这样写入之后马上读取也能读到。
import fs from 'node:fs';
import path from 'node:path';
import type { LogRecord, Recorder } from './types.ts';
import { localDateKey } from './file-store.ts';

export const FLUSH_COUNT = 500;
export const FLUSH_INTERVAL_MS = 5000;
export const RETENTION_DAYS = 180;

const LOG_FILE_PATTERN = /^(\d{4})-(\d{2})-(\d{2})\.jsonl$/;

interface StoredRecord extends LogRecord {
  seq: number;
}

export interface LogStats {
  /** 还在缓冲区里的条数 */
  buffered: number;
  /** 因为写入失败而丢弃的条数 */
  dropped: number;
  /** 写入失败的次数 */
  writeErrors: number;
  /** 写入文件的次数 */
  writes: number;
}

export class Logger {
  readonly dir: string;
  #buffer: StoredRecord[] = [];
  #seq = 0;
  #lastFlushAt = Date.now();
  #flushTimer: NodeJS.Timeout | undefined;
  #flushing: Promise<void> = Promise.resolve();
  #dropped = 0;
  #writeErrors = 0;
  #writes = 0;
  #lastCleanupDate: string | undefined;

  constructor(dir: string) {
    fs.mkdirSync(dir, { recursive: true });
    this.dir = dir;
  }

  /** 得到一个固定了 module 字段的记录器 */
  scoped(module: string): Recorder {
    return {
      module,
      log: (kind, data, memberId) => this.append({ kind, module, data: data ?? {}, memberId }),
      info: (message, data) => this.append({ kind: 'info', module, data: { message, ...data } }),
      warn: (message, data) => this.append({ kind: 'warn', module, data: { message, ...data } }),
      error: (message, data) => this.append({ kind: 'error', module, data: { message, ...data } }),
    };
  }

  /** 写入一条日志。t 没有给出时取当前时间。 */
  append(record: Omit<LogRecord, 't'> & { t?: number }): void {
    this.#buffer.push({ t: record.t ?? Date.now(), kind: record.kind, module: record.module, memberId: record.memberId, data: record.data ?? {}, seq: ++this.#seq });
    if (this.#buffer.length >= FLUSH_COUNT) {
      void this.flush();
      return;
    }
    if (this.#flushTimer === undefined) {
      // 距上次写入满 5 秒时写入
      const wait = Math.max(0, FLUSH_INTERVAL_MS - (Date.now() - this.#lastFlushAt));
      const timer = setTimeout(() => {
        this.#flushTimer = undefined;
        void this.flush();
      }, wait);
      timer.unref?.();
      this.#flushTimer = timer;
    }
  }

  /** 把缓冲区中的记录写入文件。返回的 promise 在写入结束后完成；写入失败时不抛出。 */
  flush(): Promise<void> {
    if (this.#flushTimer !== undefined) {
      clearTimeout(this.#flushTimer);
      this.#flushTimer = undefined;
    }
    if (this.#buffer.length === 0) return this.#flushing;
    const batch = this.#buffer;
    this.#buffer = [];
    this.#lastFlushAt = Date.now();
    const write = async (): Promise<void> => {
      try {
        await this.#writeBatch(batch);
        this.#writes += 1;
      } catch {
        // 写入失败：只丢弃这一批并计数，不影响正在处理的服务
        this.#dropped += batch.length;
        this.#writeErrors += 1;
      }
    };
    this.#flushing = this.#flushing.then(write, write);
    return this.#flushing;
  }

  async #writeBatch(batch: StoredRecord[]): Promise<void> {
    const groups = new Map<string, StoredRecord[]>();
    for (const record of batch) {
      const date = localDateKey(record.t);
      const group = groups.get(date);
      if (group) group.push(record);
      else groups.set(date, [record]);
    }
    const today = localDateKey(Date.now());
    if (today !== this.#lastCleanupDate) {
      this.#cleanup(today);
      this.#lastCleanupDate = today;
    }
    for (const [date, records] of groups) {
      const text = records.map((record) => JSON.stringify({ t: record.t, kind: record.kind, module: record.module, memberId: record.memberId, data: record.data })).join('\n') + '\n';
      await fs.promises.appendFile(path.join(this.dir, `${date}.jsonl`), text, 'utf8');
    }
  }

  /** 删除 180 天前的日志文件。删除失败不影响写入。 */
  #cleanup(todayKey: string): void {
    const [year, month, day] = todayKey.split('-').map(Number);
    const cutoff = new Date(year, month - 1, day - RETENTION_DAYS).getTime();
    let names: string[];
    try {
      names = fs.readdirSync(this.dir);
    } catch {
      return;
    }
    for (const name of names) {
      const match = LOG_FILE_PATTERN.exec(name);
      if (!match) continue;
      const fileDate = new Date(Number(match[1]), Number(match[2]) - 1, Number(match[3])).getTime();
      if (fileDate < cutoff) {
        try {
          fs.unlinkSync(path.join(this.dir, name));
        } catch {
          // 下次清理时再试
        }
      }
    }
  }

  /** 读取指定时间范围内、指定类型的记录，按时间升序 */
  read(from: number, to: number, kinds?: string[]): LogRecord[] {
    const wanted = kinds ? new Set(kinds) : undefined;
    const accept = (record: LogRecord): boolean => record.t >= from && record.t <= to && (!wanted || wanted.has(record.kind));
    const out: LogRecord[] = [];
    for (const record of this.#buffer) {
      if (accept(record)) out.push(stripSeq(record));
    }
    const fromKey = localDateKey(from);
    const toKey = localDateKey(to);
    let names: string[] = [];
    try {
      names = fs.readdirSync(this.dir);
    } catch {
      names = [];
    }
    for (const name of names) {
      const match = LOG_FILE_PATTERN.exec(name);
      if (!match) continue;
      const dateKey = name.slice(0, 10);
      if (dateKey < fromKey || dateKey > toKey) continue;
      let text: string;
      try {
        text = fs.readFileSync(path.join(this.dir, name), 'utf8');
      } catch {
        continue;
      }
      for (const line of text.split('\n')) {
        if (!line) continue;
        let record: unknown;
        try {
          record = JSON.parse(line);
        } catch {
          continue; // 损坏的一行跳过
        }
        if (typeof record === 'object' && record !== null && typeof (record as LogRecord).t === 'number' && accept(record as LogRecord)) {
          out.push(record as LogRecord);
        }
      }
    }
    return out.sort((a, b) => a.t - b.t);
  }

  stats(): LogStats {
    return { buffered: this.#buffer.length, dropped: this.#dropped, writeErrors: this.#writeErrors, writes: this.#writes };
  }

  /** 停止：取消计时器，把缓冲区写入文件 */
  async close(): Promise<void> {
    if (this.#flushTimer !== undefined) {
      clearTimeout(this.#flushTimer);
      this.#flushTimer = undefined;
    }
    await this.flush();
  }
}

function stripSeq(record: StoredRecord): LogRecord {
  return { t: record.t, kind: record.kind, module: record.module, memberId: record.memberId, data: record.data };
}

/** 各模块使用的记录类型（02 §6.2） */
export const LOG_KIND = {
  deviceRegistered: 'device_registered',
  deviceOnline: 'device_online',
  deviceOffline: 'device_offline',
  deviceControl: 'device_control',
  situationWrite: 'situation_write',
  perceptionRequest: 'perception_request',
  perceptionResult: 'perception_result',
  proposal: 'proposal',
  gateReceipt: 'gate_receipt',
  execution: 'execution',
  sceneSaved: 'scene_saved',
  sceneRolledBack: 'scene_rolled_back',
  conversation: 'conversation',
  feedbackImplicitNegative: 'feedback_implicit_negative',
  feedbackExplicit: 'feedback_explicit',
  feedbackAcceptedDefault: 'feedback_accepted_default',
  manualOperation: 'manual_operation',
  paramAdjusted: 'param_adjusted',
  habitFound: 'habit_found',
  notifyFailed: 'notify_failed',
} as const;
