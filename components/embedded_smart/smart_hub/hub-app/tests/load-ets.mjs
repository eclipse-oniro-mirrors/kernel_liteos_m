// 在电脑上直接运行 entry/src/main/ets/agent/ 下的 ArkTS 源文件（.ets），用来测试启动顺序和看护逻辑。
//
// 做法：用 Node 的模块钩子把 .ets 文件当作 TypeScript 加载，并把依赖的 OpenHarmony 接口换成 tests/stubs/ 下的替身。
// 替身不访问网络，也不启动真实的进程：进程表和 HTTP 请求都由测试控制。
//
// 用法（在 hub-app 目录下）：
//   node --import ./tests/load-ets.mjs --test tests/*.test.mjs
//
// 测试需要 Node 22.18 或更新的版本（直接运行 TypeScript 源文件）。
import { registerHooks } from 'node:module';
import { readFileSync } from 'node:fs';
import { fileURLToPath, pathToFileURL } from 'node:url';
import path from 'node:path';

/** 源文件依赖的 OpenHarmony 接口 → 替身文件 */
const STUBS = {
  '@kit.NetworkKit': 'kit-network-kit.mjs',
  '@kit.PerformanceAnalysisKit': 'kit-performance-analysis-kit.mjs',
  '@kit.CoreFileKit': 'kit-core-file-kit.mjs',
  '@kit.BasicServicesKit': 'kit-basic-services-kit.mjs',
  '@kit.LocalizationKit': 'kit-localization-kit.mjs',
  '@kit.ArkTS': 'kit-ark-ts.mjs',
  'libhub_process.so': 'hub-process.mjs',
  'liboneconnect_napi.so': 'oneconnect-native.mjs'
};

const stubsDir = fileURLToPath(new URL('./stubs/', import.meta.url));
export const AGENT_DIR = fileURLToPath(new URL('../entry/src/main/ets/agent/', import.meta.url)).replace(/\\/g, '/');

/**
 * 测试可以指定用另一个模块代替某个源文件，键是源文件的绝对路径（斜杠分隔）。
 * 例如测试 AgentHub 时，用 tests/stubs/fake-gateway.mjs 代替 AgentGateway.ets。
 */
export const aliases = new Map();

/** 源文件的 URL，测试用它动态导入 */
export function sourceUrl(name) {
  return pathToFileURL(path.join(AGENT_DIR, name)).href;
}

registerHooks({
  resolve(specifier, context, nextResolve) {
    if (STUBS[specifier]) {
      return { url: pathToFileURL(path.join(stubsDir, STUBS[specifier])).href, shortCircuit: true };
    }
    if (specifier.startsWith('.') && context.parentURL && context.parentURL.startsWith('file:')) {
      let target = fileURLToPath(new URL(specifier, context.parentURL)).replace(/\\/g, '/');
      if (!path.extname(target)) {
        target += '.ets';
      }
      if (aliases.has(target)) {
        return { url: aliases.get(target), shortCircuit: true };
      }
      if (target.endsWith('.ets')) {
        return { url: pathToFileURL(target).href, shortCircuit: true };
      }
    }
    return nextResolve(specifier, context);
  },
  load(url, context, nextLoad) {
    if (url.endsWith('.ets')) {
      return { format: 'module-typescript', source: readFileSync(fileURLToPath(url), 'utf8'), shortCircuit: true };
    }
    return nextLoad(url, context);
  }
});
