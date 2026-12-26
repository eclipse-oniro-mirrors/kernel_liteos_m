// 各数据文件共用的保存和读取方法（开发方案 4.1 的 file-store.ts）。
// 保存：先把内容写到同目录的临时文件，再改名覆盖原文件。
// 读取：读不出来时把原文件改名为以 .bak 结尾的文件，按没有数据处理。
import fs from 'node:fs';
import path from 'node:path';

export type LoadOutcome<T> =
  | { status: 'ok'; data: T }
  | { status: 'missing' }
  | { status: 'corrupt'; error: string };

/** 数据文件的格式版本。读到不认识的版本时按文件损坏处理（开发方案 7）。 */
export const FORMAT_VERSION = 1;

export interface VersionedFile {
  formatVersion?: number;
}

function tempName(target: string): string {
  return `${target}.${process.pid}.tmp`;
}

/** 写文本文件：临时文件 + 改名。失败时抛出异常，由调用方决定如何处理。 */
export function saveTextFile(target: string, content: string): void {
  fs.mkdirSync(path.dirname(target), { recursive: true });
  const tmp = tempName(target);
  fs.writeFileSync(tmp, content, 'utf8');
  fs.renameSync(tmp, target);
}

export function saveJsonFile(target: string, data: unknown): void {
  saveTextFile(target, JSON.stringify(data, null, 2) + '\n');
}

/** 把一个文件改名为以 .bak 结尾的文件，覆盖已有的备份。 */
export function backupFile(target: string): void {
  fs.renameSync(target, `${target}.bak`);
}

export interface LoadOptions {
  /** 文件的格式版本与 FORMAT_VERSION 不同时是否算损坏，默认算 */
  checkVersion?: boolean;
}

/**
 * 读取一个带格式版本字段的 JSON 文件。
 * 文件不存在 → missing；无法解析、结构不是对象或格式版本不认识 → corrupt（并记下原因）。
 */
export function loadJsonFile<T extends VersionedFile>(target: string, options: LoadOptions = {}): LoadOutcome<T> {
  let text: string;
  try {
    text = fs.readFileSync(target, 'utf8');
  } catch (error) {
    if ((error as NodeJS.ErrnoException).code === 'ENOENT') return { status: 'missing' };
    throw error;
  }
  let data: unknown;
  try {
    data = JSON.parse(text);
  } catch (error) {
    return { status: 'corrupt', error: `无法解析：${(error as Error).message}` };
  }
  if (typeof data !== 'object' || data === null || Array.isArray(data)) {
    return { status: 'corrupt', error: '内容不是一个对象' };
  }
  const typed = data as T;
  if (options.checkVersion !== false) {
    const version = (typed as VersionedFile).formatVersion;
    if (version !== undefined && version !== FORMAT_VERSION) {
      return { status: 'corrupt', error: `不认识的格式版本 ${String(version)}` };
    }
  }
  return { status: 'ok', data: typed };
}

/** 数据目录里没有这个文件时，把自带的默认内容写进去。 */
export function ensureDefaultFile(target: string, defaultSource: string): 'written' | 'exists' | 'failed' {
  if (fs.existsSync(target)) return 'exists';
  try {
    fs.mkdirSync(path.dirname(target), { recursive: true });
    fs.copyFileSync(defaultSource, target);
    return 'written';
  } catch {
    return 'failed';
  }
}

/** 按本地日期得到文件名中使用的日期，如 2026-12-25。 */
export function localDateKey(ms: number): string {
  const d = new Date(ms);
  const pad = (n: number): string => String(n).padStart(2, '0');
  return `${d.getFullYear()}-${pad(d.getMonth() + 1)}-${pad(d.getDate())}`;
}
