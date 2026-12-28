// 命令行入口（打包后的 dist/hub.js 就是这个文件）。启动参数见开发方案 5.1。
// 收到 SIGTERM 或 SIGINT 时，在 1 秒内按相反顺序停止各模块并退出：hub-app 结束进程时只等 1 秒，之后就强制结束。
import { createHub, parseArgs } from './main.ts';

async function main(): Promise<void> {
  const args = parseArgs(process.argv.slice(2));
  if (!Number.isInteger(args.port) || args.port < 0 || args.port > 65535) {
    console.error('--port 的值不合法');
    process.exitCode = 2;
    return;
  }
  const hub = await createHub(args);
  let stopping = false;
  const shutdown = (signal: string): void => {
    if (stopping) return;
    stopping = true;
    // 无论如何 1 秒之后一定退出
    const failsafe = setTimeout(() => process.exit(0), 1000);
    failsafe.unref?.();
    void hub.stop().then(
      () => process.exit(0),
      (error: unknown) => {
        console.error(`停止时出错：${String((error as Error).message)}`);
        process.exit(1);
      },
    );
    void signal;
  };
  process.on('SIGTERM', () => shutdown('SIGTERM'));
  process.on('SIGINT', () => shutdown('SIGINT'));
}

main().catch((error: unknown) => {
  // 未能启动：数据目录无法写入、端口被占用这类问题，以非零的退出码结束
  console.error(`中枢服务启动失败：${String((error as Error).message)}`);
  process.exitCode = 1;
});
