/** libhub_process.so：ArkTS 侧的类型声明，与 hub_process.cpp 一一对应 */

/** 修改文件权限。mode 为八进制权限位，例如 0o755 */
export const chmodPath: (path: string, mode: number) => boolean;
/**
 * 启动外部进程并返回进程号，失败返回 -1。
 * argv 不含 argv[0]（自动使用 path）；env 为完整的 "NAME=value" 列表，不继承应用自身环境；
 * 子进程的标准输出和错误写入 logFile。
 */
export const startProcess: (path: string, argv: string[], cwd: string, env: string[], logFile: string) => number;
/** 结束进程：先请求正常退出，1 秒后仍未结束则强制结束 */
export const stopProcess: (pid: number) => boolean;
/** 进程是否仍在运行 */
export const isProcessAlive: (pid: number) => boolean;
/** 已退出的子进程的结束状态：-1 未知；正数是退出码；负数表示被信号终止（绝对值为信号编号） */
export const getExitStatus: (pid: number) => number;
