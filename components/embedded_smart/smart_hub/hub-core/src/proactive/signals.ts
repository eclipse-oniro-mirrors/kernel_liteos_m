// 情境表：保存中枢的全部信号（04 §2.1）。
// 读取时，当前时间减去 updatedAt 大于 ttl 的信号视为不存在，并从表中删除。
import type { PropertyValue, Recorder, SignalContext, SignalEntry, SituationQuery, SituationReader } from '../common/types.ts';
import { LOG_KIND } from '../common/log.ts';

export type SignalSource = SignalEntry['source'];

export interface SetOptions {
  source: SignalSource;
  /** 有效期，毫秒。没有给出时不限 */
  ttl?: number;
  /** 置信度，0 到 1，没有给出时为 1 */
  confidence?: number;
  /** 来源为 device 时，记录取自哪台设备的哪个属性 */
  origin?: { deviceId: string; property: string };
  /** 信号的上下文。没有给出时沿用已有的上下文 */
  context?: SignalContext;
  /** 该值开始的时间，没有给出时取当前时间 */
  since?: number;
  now?: number;
}

export interface SetOutcome {
  /** 取值是否发生了变化（新写入的信号也算） */
  changed: boolean;
  prev?: PropertyValue;
}

export class SituationTable {
  readonly #entries = new Map<string, SignalEntry>();
  readonly #log: Recorder;

  constructor(log: Recorder) {
    this.#log = log;
  }

  /** 读一个信号。过期时删除并返回 undefined */
  get(key: string, now = Date.now()): SignalEntry | undefined {
    const entry = this.#entries.get(key);
    if (!entry) return undefined;
    if (now - entry.updatedAt > entry.ttl) {
      this.#entries.delete(key);
      return undefined;
    }
    return cloneEntry(entry);
  }

  /** 写入一个信号。值没有变化时只更新确认时间和置信度 */
  set(key: string, value: PropertyValue, options: SetOptions): SetOutcome {
    const now = options.now ?? Date.now();
    const existing = this.#entries.get(key);
    const context = options.context ?? existing?.context;
    const entry: SignalEntry = {
      key,
      value,
      source: options.source,
      since: existing && existing.value === value ? existing.since : (options.since ?? now),
      updatedAt: now,
      confidence: options.confidence ?? 1,
      ttl: options.ttl ?? Infinity,
      ...(options.origin ? { origin: options.origin } : {}),
      ...(context ? { context } : {}),
    };
    const changed = !existing || existing.value !== value;
    this.#entries.set(key, entry);
    if (changed) {
      this.#log.log(LOG_KIND.situationWrite, { key, value, prev: existing?.value, source: options.source, confidence: entry.confidence });
    }
    return { changed, prev: existing?.value };
  }

  delete(key: string): void {
    this.#entries.delete(key);
  }

  clear(): void {
    this.#entries.clear();
  }

  /** 删除全部已经过期的信号 */
  purge(now = Date.now()): void {
    for (const [key, entry] of this.#entries) {
      if (now - entry.updatedAt > entry.ttl) this.#entries.delete(key);
    }
  }

  /** 来源是设备的信号，以及来源是设备、带有出处的信号 */
  *deviceEntries(): IterableIterator<SignalEntry> {
    for (const entry of this.#entries.values()) {
      if (entry.source === 'device') yield entry;
    }
  }

  /** 返回信号数组。不带条件时返回全部 */
  snapshot(query: SituationQuery = {}): SignalEntry[] {
    this.purge();
    const list = [...this.#entries.values()].map((entry) => cloneEntry(entry));
    if (query.keys) {
      const wanted = new Set(query.keys);
      return list.filter((entry) => wanted.has(entry.key));
    }
    if (query.prefix) return list.filter((entry) => entry.key.startsWith(query.prefix!));
    return list.sort((a, b) => a.key.localeCompare(b.key));
  }

  /** 与模块间约定一致的读取函数 */
  get reader(): SituationReader {
    return (query: SituationQuery) => this.snapshot(query);
  }
}

/** 复制一条信号，上下文也复制一份，外部修改不会影响表里的数据 */
function cloneEntry(entry: SignalEntry): SignalEntry {
  if (!entry.context) return { ...entry };
  return {
    ...entry,
    context: { ...entry.context, ...(entry.context.params ? { params: { ...entry.context.params } } : {}) },
  };
}
