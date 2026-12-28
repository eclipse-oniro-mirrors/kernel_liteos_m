// AgentRuntime 的替身：只记录调用
import { world } from './world.mjs';

export async function ensureRuntime() {
  world().events.push('runtime:ensure');
}
