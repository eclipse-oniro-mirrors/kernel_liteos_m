// 按预定的时刻触发场景（07 §7）。每分钟检查一次：当前本地时刻与某个生效场景的 schedule 中某一时刻相同时，
// 通过 onDue 交给模块入口，由它向统一仲裁模块提交这个场景的请求，来源为 schedule。
import type { Recorder } from '../common/types.ts';
import type { SceneLibrary, SceneSummary } from './library.ts';

export const CHECK_INTERVAL_MS = 60000;

export interface SchedulerDeps {
  library: SceneLibrary;
  log: Recorder;
  /** 到达预定时刻时调用，参数是到达时刻的生效场景 */
  onDue: (scene: SceneSummary) => void;
}

export class SceneScheduler {
  readonly #deps: SchedulerDeps;
  #timer: NodeJS.Timeout | undefined;
  /** 已经触发过的“日期 场景 时刻”，避免同一分钟内重复触发 */
  #fired = new Set<string>();
  #day = '';

  constructor(deps: SchedulerDeps) {
    this.#deps = deps;
  }

  start(): void {
    this.check();
    this.#timer = setInterval(() => this.check(), CHECK_INTERVAL_MS);
    this.#timer.unref?.();
  }

  stop(): void {
    if (this.#timer !== undefined) clearInterval(this.#timer);
    this.#timer = undefined;
  }

  /** 检查一次。返回本次触发的场景数 */
  check(now: Date = new Date()): number {
    const pad = (n: number): string => String(n).padStart(2, '0');
    const time = `${pad(now.getHours())}:${pad(now.getMinutes())}`;
    const day = `${now.getFullYear()}-${pad(now.getMonth() + 1)}-${pad(now.getDate())}`;
    if (day !== this.#day) {
      // 到了新的一天，昨天的触发记录不再需要
      this.#fired.clear();
      this.#day = day;
    }
    let count = 0;
    for (const scene of this.#deps.library.list()) {
      if (scene.status !== 'active' || scene.current === 0) continue;
      const loaded = this.#deps.library.loadDoc(scene.sceneId, scene.current);
      if (!loaded.ok || !loaded.doc.trigger.schedule?.includes(time)) continue;
      const key = `${day} ${scene.sceneId} ${time}`;
      if (this.#fired.has(key)) continue;
      this.#fired.add(key);
      count += 1;
      this.#deps.log.info('到达场景的预定时刻', { sceneId: scene.sceneId, version: scene.current, time });
      try {
        this.#deps.onDue(scene);
      } catch (error) {
        this.#deps.log.error('提交预定时刻的请求时出错', { sceneId: scene.sceneId, error: String((error as Error).message) });
      }
    }
    return count;
  }
}
