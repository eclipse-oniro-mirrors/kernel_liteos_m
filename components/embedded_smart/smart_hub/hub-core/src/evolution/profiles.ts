// 画像的保存与读取（08 §2、§5）。画像保存在数据目录下的 evolution/profiles.json。
import path from 'node:path';
import type { PropertyValue, Recorder } from '../common/types.ts';
import { backupFile, loadJsonFile, saveJsonFile, type VersionedFile } from '../common/file-store.ts';

/** 对场景做的一次调整 */
export interface Adjustment {
  sceneId: string;
  kind: 'set' | 'hold'; // set：调整某一步的设置值；hold：延长规则信号的保持时间
  target: string; // “设备标识.功能点名”，或规则信号的名字
  from: PropertyValue;
  to: PropertyValue;
  sampleCount: number;
  version: number; // 调整后的场景版本号；调整保持时间时为场景当前的版本号
  baselineNegativeRate: number; // 调整前的负反馈比例
  /** 调整的时间 */
  at: number;
}

/** 一个习惯模式 */
export interface HabitPattern {
  deviceId: string;
  room: string;
  point: string; // 被人工改变的功能点
  value: PropertyValue; // 改变后的值；数值取所在区间的中点
  hour: number; // 操作发生的小时
  situation: Record<string, PropertyValue>; // 操作时该房间的信号
  count: number; // 14 天内出现的次数
  /** 最近一次请求 Agent 为它起草场景的时间。没有请求过时没有这一项 */
  requestedAt?: number;
}

export interface ProfileFile extends VersionedFile {
  adjustments: Adjustment[]; // 最近 30 天做过的调整
  habits: HabitPattern[]; // 最近一次发现的习惯模式
}

export const PROFILES_FILE = path.join('evolution', 'profiles.json');

export class ProfileStore {
  readonly #file: string;
  readonly #log: Recorder;
  adjustments: Adjustment[] = [];
  habits: HabitPattern[] = [];

  constructor(dataDir: string, log: Recorder) {
    this.#file = path.join(dataDir, PROFILES_FILE);
    this.#log = log;
  }

  /** 读取画像。读取失败时把原文件改名为 profiles.json.bak，按空画像处理 */
  load(): void {
    const outcome = loadJsonFile<ProfileFile>(this.#file);
    if (outcome.status === 'ok') {
      this.adjustments = Array.isArray(outcome.data.adjustments) ? outcome.data.adjustments : [];
      this.habits = Array.isArray(outcome.data.habits) ? outcome.data.habits : [];
      return;
    }
    this.adjustments = [];
    this.habits = [];
    if (outcome.status === 'corrupt') {
      this.#log.warn('画像文件无法读取，已备份原文件', { file: this.#file, reason: outcome.error });
      try {
        backupFile(this.#file);
      } catch (error) {
        this.#log.error('备份画像文件失败', { file: this.#file, error: String((error as Error).message) });
      }
    }
  }

  save(): boolean {
    try {
      saveJsonFile(this.#file, { formatVersion: 1, adjustments: this.adjustments, habits: this.habits } satisfies ProfileFile);
      return true;
    } catch (error) {
      this.#log.error('保存画像失败', { file: this.#file, error: String((error as Error).message) });
      return false;
    }
  }
}
