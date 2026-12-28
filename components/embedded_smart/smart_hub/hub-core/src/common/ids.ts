// 生成“前缀-递增序号”形式的编号（02 §3）。
// 同一个前缀的编号连续递增，不同的前缀互不影响；进程内唯一。

export class IdGenerator {
  #counters = new Map<string, number>();

  /** 生成下一个编号，如 next('prop') 得到 prop-1、prop-2…… */
  next(prefix: string): string {
    const n = (this.#counters.get(prefix) ?? 0) + 1;
    this.#counters.set(prefix, n);
    return `${prefix}-${n}`;
  }
}

/** 各类编号使用的前缀 */
export const ID_PREFIX = {
  request: 'req', // 仲裁请求
  proposal: 'prop', // 场景提议
  directive: 'dir', // 执行指令
  deviceEvent: 'evt', // 设备事件
} as const;
