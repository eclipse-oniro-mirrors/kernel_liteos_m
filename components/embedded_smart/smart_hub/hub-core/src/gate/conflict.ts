// 冲突仲裁与资源占用（06 §4.3）。
// 每对“设备 × 功能点”是一种资源，键为“设备标识.功能点名”。
// 请求放行时，把它占用的资源记入表中，记录请求编号、得分和到期时间（放行时间加 conflictHoldMs）。
// 这个请求的执行回执到达时立即删除它的占用；没有等到回执的，到期后删除。

export interface ResourceHold {
  requestId: string;
  score: number;
  expiresAt: number;
}

export type ConflictOutcome =
  | { ok: true; replaced: string[]; otherScore: number }
  | { ok: false; reason: 'conflict_lower' | 'conflict_tie'; otherScore: number };

export class ResourceTable {
  readonly #holds = new Map<string, ResourceHold>();

  size(): number {
    return this.#holds.size;
  }

  /** 删除已经到期的占用 */
  purge(now: number): void {
    for (const [key, hold] of this.#holds) {
      if (now >= hold.expiresAt) this.#holds.delete(key);
    }
  }

  /**
   * 新请求占用的资源与表中已有的占用有重叠时，取出重叠的占用中得分最高的一个，与新请求比较：
   *   高于对方的两倍 → 可以放行；低于对方的一半 → conflict_lower；相差不到两倍 → conflict_tie
   */
  check(resources: string[], score: number, now: number): ConflictOutcome {
    this.purge(now);
    const overlapping = resources.map((key) => this.#holds.get(key)).filter((hold): hold is ResourceHold => hold !== undefined);
    if (overlapping.length === 0) return { ok: true, replaced: [], otherScore: 0 };
    const otherScore = Math.max(...overlapping.map((hold) => hold.score));
    if (score > otherScore * 2) return { ok: true, replaced: [...new Set(overlapping.map((hold) => hold.requestId))], otherScore };
    if (score < otherScore / 2) return { ok: false, reason: 'conflict_lower', otherScore };
    return { ok: false, reason: 'conflict_tie', otherScore };
  }

  /** 记下请求占用的资源，替换与它重叠的占用 */
  record(requestId: string, resources: string[], score: number, expiresAt: number): void {
    for (const key of resources) this.#holds.delete(key);
    for (const key of resources) this.#holds.set(key, { requestId, score, expiresAt });
  }

  /** 删除一个请求的全部占用。返回是否删除了 */
  release(requestId: string): boolean {
    let removed = false;
    for (const [key, hold] of this.#holds) {
      if (hold.requestId === requestId) {
        this.#holds.delete(key);
        removed = true;
      }
    }
    return removed;
  }

  clear(): void {
    this.#holds.clear();
  }
}
