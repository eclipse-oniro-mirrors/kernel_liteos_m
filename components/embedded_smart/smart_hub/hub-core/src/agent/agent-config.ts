// Agent 接入 · 启动时在 OpenDesk 一侧登记和放置文件（05 §2，开发方案 5.4）。
//
// 写到 OpenDesk 一侧的三个文件：
//   <OpenDesk 配置目录>/setting.json                              只改 applications.mcpmgr.servers 中 id 为 smarthub 的一项
//   <OpenDesk 配置目录>/apps/skills/resources/scene-dsl/SKILL.md   技能文件，内容不同时写入
//   <Agent 工作目录>/AGENTS.md                                      角色说明，内容不同时写入
//
// setting.json 中含有模型的密钥：这里不输出它的内容，日志里只写文件路径和结果。
import fs from 'node:fs';
import path from 'node:path';

export type ConfigLog = {
  info(message: string, data?: Record<string, unknown>): void;
  warn(message: string, data?: Record<string, unknown>): void;
  error(message: string, data?: Record<string, unknown>): void;
};

export const MCP_SERVER_ID = 'smarthub';
export const SKILL_DIR_NAME = 'scene-dsl';

export interface McpServerEntry {
  id: string;
  name: string;
  transport: 'streamableHttp';
  url: string;
  enabled: boolean;
}

export function desiredServerEntry(port: number): McpServerEntry {
  return {
    id: MCP_SERVER_ID,
    name: MCP_SERVER_ID,
    transport: 'streamableHttp',
    url: `http://127.0.0.1:${port}/mcp`,
    enabled: true,
  };
}

export type RegisterResult =
  | { ok: true; changed: boolean; file: string }
  | {
      ok: false;
      changed: false;
      code: 'unparseable' | 'bad_shape' | 'write_failed' | 'verify_failed';
      file: string;
    };

export interface RegisterHooks {
  /** 写入之后、核对之前调用，测试时用它制造写入损坏 */
  afterWrite?: (file: string) => void;
}

function isPlainObject(value: unknown): value is Record<string, unknown> {
  return typeof value === 'object' && value !== null && !Array.isArray(value);
}

function message(error: unknown): string {
  return error instanceof Error ? error.message : String(error);
}

/** 判断已有的一项是否已经是我们要的内容。OpenDesk 回写时会补上取默认值的字段，所以只比较这三项。 */
export function entryMatches(entry: unknown, desired: McpServerEntry): boolean {
  return (
    isPlainObject(entry) &&
    entry.transport === desired.transport &&
    entry.url === desired.url &&
    entry.enabled === desired.enabled
  );
}

/** 去掉我们自己的一项之后的内容。 */
function withoutOwnEntry(data: Record<string, unknown>): Record<string, unknown> {
  const clone = structuredClone(data);
  const apps = clone.applications;
  if (isPlainObject(apps)) {
    const mcp = apps.mcpmgr;
    if (isPlainObject(mcp) && Array.isArray(mcp.servers)) {
      mcp.servers = mcp.servers.filter(
        (item: unknown) => !(isPlainObject(item) && item.id === MCP_SERVER_ID),
      );
    }
  }
  return clone;
}

/** 键的顺序不影响比较。 */
function stableJson(value: unknown): string {
  const sortKeys = (item: unknown): unknown => {
    if (Array.isArray(item)) return item.map(sortKeys);
    if (!isPlainObject(item)) return item;
    const out: Record<string, unknown> = {};
    for (const key of Object.keys(item).sort()) out[key] = sortKeys(item[key]);
    return out;
  };
  return JSON.stringify(sortKeys(value));
}

function findOwnEntry(data: unknown): unknown {
  if (!isPlainObject(data)) return undefined;
  const apps = data.applications;
  if (!isPlainObject(apps)) return undefined;
  const mcp = apps.mcpmgr;
  if (!isPlainObject(mcp) || !Array.isArray(mcp.servers)) return undefined;
  return mcp.servers.find((item: unknown) => isPlainObject(item) && item.id === MCP_SERVER_ID);
}

/** 沿用原文件的缩进：原文件只有一行时写成一行，否则按原文件第一处缩进的宽度。 */
function detectIndent(text: string | undefined): number | undefined {
  if (text === undefined || !text.includes('\n')) return undefined;
  const match = /\n([ \t]+)\S/.exec(text);
  if (!match) return 2;
  // 制表符按 2 个空格计
  return [...match[1]].reduce((width, char) => width + (char === '\t' ? 2 : 1), 0);
}

/**
 * 在 OpenDesk 配置目录的 setting.json 中登记 MCP 服务器。
 * 读取 → 判断是否需要修改 → 备份 → 写临时文件 → 改名覆盖 → 重新读取并核对；核对不通过时用备份恢复。
 * 原文件无法解析，或者其中自己要用的那一段结构不对时，不改动它。
 */
export function registerMcpServer(
  configDir: string,
  port: number,
  log: ConfigLog,
  hooks: RegisterHooks = {},
): RegisterResult {
  const file = path.join(configDir, 'setting.json');
  const backup = `${file}.bak`;
  const desired = desiredServerEntry(port);

  // 1. 读取原文件
  let text: string | undefined;
  try {
    text = fs.readFileSync(file, 'utf8');
  } catch (error) {
    if ((error as NodeJS.ErrnoException).code !== 'ENOENT') {
      log.error('读取 OpenDesk 配置失败', { file, error: message(error) });
      return { ok: false, changed: false, code: 'write_failed', file };
    }
  }
  let original: Record<string, unknown>;
  if (text === undefined) {
    original = {};
  } else {
    let parsed: unknown;
    try {
      parsed = JSON.parse(text);
    } catch {
      log.error('OpenDesk 的 setting.json 无法解析，没有改动它', { file });
      return { ok: false, changed: false, code: 'unparseable', file };
    }
    if (!isPlainObject(parsed)) {
      log.error('OpenDesk 的 setting.json 内容不是一个对象，没有改动它', { file });
      return { ok: false, changed: false, code: 'unparseable', file };
    }
    original = parsed;
  }
  const existed = text !== undefined;

  // 2. 找到 applications.mcpmgr.servers，只改自己的一项
  const next = structuredClone(original);
  if (next.applications === undefined) next.applications = {};
  if (!isPlainObject(next.applications)) {
    log.error('setting.json 中的 applications 不是对象，没有改动它', { file });
    return { ok: false, changed: false, code: 'bad_shape', file };
  }
  const apps = next.applications;
  if (apps.mcpmgr === undefined) apps.mcpmgr = {};
  if (!isPlainObject(apps.mcpmgr)) {
    log.error('setting.json 中的 applications.mcpmgr 不是对象，没有改动它', { file });
    return { ok: false, changed: false, code: 'bad_shape', file };
  }
  const mcp = apps.mcpmgr;
  if (mcp.servers === undefined) mcp.servers = [];
  if (!Array.isArray(mcp.servers)) {
    log.error('setting.json 中的 applications.mcpmgr.servers 不是列表，没有改动它', { file });
    return { ok: false, changed: false, code: 'bad_shape', file };
  }
  const servers = mcp.servers as unknown[];
  const index = servers.findIndex((item) => isPlainObject(item) && item.id === MCP_SERVER_ID);
  if (index < 0) {
    servers.push({ ...desired });
  } else if (entryMatches(servers[index], desired)) {
    log.info('OpenDesk 配置中已经登记了 MCP 服务器，不需要修改', { file });
    return { ok: true, changed: false, file };
  } else {
    Object.assign(servers[index] as Record<string, unknown>, {
      transport: desired.transport,
      url: desired.url,
      enabled: desired.enabled,
    });
  }

  // 3. 备份，一次写入
  const tmp = `${file}.hub-${process.pid}.tmp`;
  try {
    // 配置目录可能还不存在（例如第一次运行时）
    fs.mkdirSync(path.dirname(file), { recursive: true });
    if (existed) fs.copyFileSync(file, backup);
    fs.writeFileSync(tmp, JSON.stringify(next, null, detectIndent(text)) + '\n', 'utf8');
    fs.renameSync(tmp, file);
  } catch (error) {
    log.error('写入 OpenDesk 配置失败', { file, error: message(error) });
    fs.rmSync(tmp, { force: true });
    return { ok: false, changed: false, code: 'write_failed', file };
  }
  hooks.afterWrite?.(file);

  // 4. 重新读取并核对：能解析，自己的一项正确，其余内容与写入前相比只多了自己的一项
  let verified = false;
  try {
    const reread: unknown = JSON.parse(fs.readFileSync(file, 'utf8'));
    verified =
      isPlainObject(reread) &&
      entryMatches(findOwnEntry(reread), desired) &&
      stableJson(withoutOwnEntry(reread)) === stableJson(withoutOwnEntry(next));
  } catch {
    verified = false;
  }
  if (!verified) {
    log.error('写入 OpenDesk 配置后核对不通过，用备份恢复原文件', { file });
    try {
      if (existed) {
        fs.copyFileSync(backup, file);
      } else {
        fs.rmSync(file, { force: true });
      }
    } catch (error) {
      log.error('恢复 OpenDesk 配置失败', { file, error: message(error) });
    }
    return { ok: false, changed: false, code: 'verify_failed', file };
  }
  log.info('OpenDesk 配置中登记了 MCP 服务器', { file, url: desired.url, backup: existed ? backup : undefined });
  return { ok: true, changed: true, file };
}

export type PlaceResult = 'written' | 'same' | 'skipped' | 'failed';

/** 目标文件不存在或内容不同时写入；出错时报告 failed，不抛出。 */
export function placeFile(source: string, target: string, log: ConfigLog): PlaceResult {
  if (!source || !target) return 'skipped';
  let content: string;
  try {
    content = fs.readFileSync(source, 'utf8');
  } catch (error) {
    log.error('读取要放置到 Agent 一侧的文件失败', { source, error: message(error) });
    return 'failed';
  }
  try {
    if (fs.existsSync(target) && fs.readFileSync(target, 'utf8') === content) return 'same';
  } catch (error) {
    log.warn('读取 Agent 一侧已有的文件失败，按需要写入处理', { target, error: message(error) });
  }
  try {
    fs.mkdirSync(path.dirname(target), { recursive: true });
    const tmp = `${target}.hub-${process.pid}.tmp`;
    fs.writeFileSync(tmp, content, 'utf8');
    fs.renameSync(tmp, target);
    return 'written';
  } catch (error) {
    log.error('向 Agent 一侧写入文件失败', { target, error: message(error) });
    return 'failed';
  }
}

export interface AgentFilePaths {
  /** hub-core 自带的 agent-files 目录 */
  sourceDir: string;
  /** OpenDesk 的配置目录；没有给出时不放置技能文件 */
  configDir?: string;
  /** Agent 的工作目录；没有给出时不放置角色说明 */
  workdir?: string;
}

/** 放置技能文件和角色说明。两个文件互不影响，其中一个失败不影响另一个。 */
export function placeAgentFiles(paths: AgentFilePaths, log: ConfigLog): { skill: PlaceResult; agents: PlaceResult } {
  const skillTarget = paths.configDir
    ? path.join(paths.configDir, 'apps', 'skills', 'resources', SKILL_DIR_NAME, 'SKILL.md')
    : undefined;
  const agentsTarget = paths.workdir ? path.join(paths.workdir, 'AGENTS.md') : undefined;
  const skill = skillTarget
    ? placeFile(path.join(paths.sourceDir, SKILL_DIR_NAME, 'SKILL.md'), skillTarget, log)
    : 'skipped';
  const agents = agentsTarget
    ? placeFile(path.join(paths.sourceDir, 'AGENTS.md'), agentsTarget, log)
    : 'skipped';
  if (skill === 'written' || agents === 'written') {
    log.info('已经把技能文件和角色说明放到 Agent 一侧', { skill, agents });
  }
  return { skill, agents };
}
