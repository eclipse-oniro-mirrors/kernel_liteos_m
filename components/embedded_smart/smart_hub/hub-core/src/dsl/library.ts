// 场景库（07 §5）：入库、版本管理、回滚，保存规则信号的定义。
//
// <数据目录>/dsl/scenes/<场景标识>/v<版本号>.yaml    该版本的完整场景 DSL
// <数据目录>/dsl/index.json                         场景索引
// <数据目录>/dsl/rules.yaml                         规则信号的定义
//
// index.json 或 rules.yaml 读取失败时，把原文件改名为以 .bak 结尾的文件，按空文件处理。
import fs from 'node:fs';
import path from 'node:path';
import { parse as parseYaml, parseDocument, stringify as stringifyYaml } from 'yaml';
import type { CompileError, Recorder } from '../common/types.ts';
import { backupFile, loadJsonFile, saveJsonFile, saveTextFile, type VersionedFile } from '../common/file-store.ts';
import { LOG_KIND } from '../common/log.ts';
import { compileRule, compileScene, expandTarget, type CompileContext, type CompileWarning } from './compiler.ts';
import { formatPredicate, parsePredicate } from './predicate.ts';
import { parseDuration } from './duration.ts';
import { parseSceneDocument, type RuleDef, type SceneDoc } from './schema.ts';

export type SceneStatus = 'draft' | 'active' | 'retired';
export type SubmitActor = 'agent' | 'evolution';

export interface SceneIndexEntry {
  name: string;
  status: SceneStatus;
  current: number; // 当前生效的版本号，没有生效版本时为 0
  versions: number[]; // 已有的全部版本号
  confirmRequired: boolean; // 是否为“确认后执行”的场景
  conflictSet: string[]; // 占用的“设备标识.功能点名”
  updatedAt: number;
}

export interface SceneIndex extends VersionedFile {
  scenes: Record<string, SceneIndexEntry>;
}

export interface SceneSummary extends SceneIndexEntry {
  sceneId: string;
}

export type OpResult<T extends object = object> = ({ ok: true } & T) | { ok: false; code: string; message: string; errors?: CompileError[] };

export interface LibraryDeps {
  dataDir: string;
  log: Recorder;
  /** 静态检查时要查的东西。每次调用时重新取，因为设备和规则会变化 */
  context: () => CompileContext;
}

export const SCENES_DIR = path.join('dsl', 'scenes');
export const INDEX_FILE = path.join('dsl', 'index.json');
export const RULES_FILE = path.join('dsl', 'rules.yaml');

interface StoredRule {
  name: string;
  all: string[];
  hold: string;
}

interface RulesFile extends VersionedFile {
  rules: Record<string, StoredRule>;
}

function withVersion(text: string, version: number, gate?: string[]): string {
  // 文本中写的 version 被忽略，版本号一律由场景库填写
  const document = parseDocument(text);
  document.set('version', version);
  // 前置条件被剔除后，保存的文本也跟着改，执行时读到的就是剔除后的前置条件
  if (gate) document.set('gate', gate);
  return document.toString();
}

export class SceneLibrary {
  readonly #deps: LibraryDeps;
  #index: SceneIndex = { formatVersion: 1, scenes: {} };
  readonly #rules = new Map<string, RuleDef>();
  /** 解析好的场景：键为“场景标识@版本号” */
  readonly #docs = new Map<string, SceneDoc>();
  readonly #listeners = new Set<(sceneId: string, entry: SceneIndexEntry | undefined) => void>();
  readonly #ruleListeners = new Set<(rules: RuleDef[]) => void>();

  constructor(deps: LibraryDeps) {
    this.#deps = deps;
  }

  /** 读取场景库索引和规则信号的定义 */
  load(): void {
    this.#docs.clear();
    try {
      fs.mkdirSync(path.join(this.#deps.dataDir, SCENES_DIR), { recursive: true });
    } catch (error) {
      this.#deps.log.error('创建场景库目录失败', { dir: SCENES_DIR, error: String((error as Error).message) });
    }
    const indexFile = path.join(this.#deps.dataDir, INDEX_FILE);
    const outcome = loadJsonFile<SceneIndex>(indexFile);
    if (outcome.status === 'ok' && outcome.data.scenes && typeof outcome.data.scenes === 'object') {
      this.#index = { formatVersion: 1, scenes: outcome.data.scenes };
    } else {
      if (outcome.status !== 'missing') {
        this.#deps.log.warn('场景索引读取失败，已备份原文件', { file: indexFile, reason: outcome.status === 'corrupt' ? outcome.error : 'scenes 不是对象' });
        this.#backup(indexFile);
      }
      this.#index = { formatVersion: 1, scenes: {} };
    }
    this.#loadRules();
  }

  #backup(file: string): void {
    try {
      backupFile(file);
    } catch (error) {
      this.#deps.log.error('备份文件失败', { file, error: String((error as Error).message) });
    }
  }

  #loadRules(): void {
    const file = path.join(this.#deps.dataDir, RULES_FILE);
    this.#rules.clear();
    let text: string;
    try {
      text = fs.readFileSync(file, 'utf8');
    } catch (error) {
      if ((error as NodeJS.ErrnoException).code !== 'ENOENT') {
        this.#deps.log.warn('规则信号的定义读取失败', { file, error: String((error as Error).message) });
      }
      return;
    }
    let raw: unknown;
    try {
      raw = parseYaml(text);
    } catch (error) {
      this.#deps.log.warn('规则信号的定义无法解析，已备份原文件', { file, error: String((error as Error).message) });
      this.#backup(file);
      return;
    }
    const rules = (raw as Partial<RulesFile> | null)?.rules;
    if (!rules || typeof rules !== 'object') {
      this.#deps.log.warn('规则信号的定义内容不完整，已备份原文件', { file });
      this.#backup(file);
      return;
    }
    for (const [key, stored] of Object.entries(rules) as [string, StoredRule][]) {
      if (!stored || typeof stored !== 'object') continue;
      const all: RuleDef['all'] = [];
      for (const item of Array.isArray(stored.all) ? stored.all : []) {
        const parsed = parsePredicate(item);
        if (parsed.ok) all.push(parsed.predicate);
      }
      this.#rules.set(key, {
        key,
        name: typeof stored.name === 'string' ? stored.name : key,
        all,
        hold: typeof stored.hold === 'string' ? stored.hold : '0s',
        holdMs: parseDuration(stored.hold) ?? 0,
      });
    }
  }

  #saveRules(): boolean {
    const rules: Record<string, StoredRule> = {};
    for (const rule of this.#rules.values()) {
      rules[rule.key] = { name: rule.name, all: rule.all.map(formatPredicate), hold: rule.hold };
    }
    try {
      saveTextFile(path.join(this.#deps.dataDir, RULES_FILE), stringifyYaml({ formatVersion: 1, rules }, { lineWidth: 0 }));
      return true;
    } catch (error) {
      this.#deps.log.error('保存规则信号的定义失败', { file: RULES_FILE, error: String((error as Error).message) });
      return false;
    }
  }

  #saveIndex(): void {
    try {
      saveJsonFile(path.join(this.#deps.dataDir, INDEX_FILE), this.#index);
    } catch (error) {
      this.#deps.log.error('保存场景索引失败', { file: INDEX_FILE, error: String((error as Error).message) });
    }
  }

  #versionFile(sceneId: string, version: number): string {
    // 场景标识已经过严格的格式检查，可以直接用作目录名
    return path.join(this.#deps.dataDir, SCENES_DIR, sceneId, `v${version}.yaml`);
  }

  #readVersion(sceneId: string, version: number): string | undefined {
    try {
      return fs.readFileSync(this.#versionFile(sceneId, version), 'utf8');
    } catch {
      return undefined;
    }
  }

  #notify(sceneId: string): void {
    for (const key of this.#docs.keys()) {
      if (key.startsWith(`${sceneId}@`)) this.#docs.delete(key);
    }
    const entry = this.#index.scenes[sceneId];
    for (const listener of this.#listeners) {
      try {
        listener(sceneId, entry ? structuredClone(entry) : undefined);
      } catch (error) {
        this.#deps.log.error('处理场景库的变化时出错', { sceneId, error: String((error as Error).message) });
      }
    }
  }

  /** 场景生效版本发生变化，或场景被下线时调用 */
  onChange(listener: (sceneId: string, entry: SceneIndexEntry | undefined) => void): () => void {
    this.#listeners.add(listener);
    return () => {
      this.#listeners.delete(listener);
    };
  }

  /** 规则信号的定义发生变化时调用 */
  onRulesChanged(listener: (rules: RuleDef[]) => void): () => void {
    this.#ruleListeners.add(listener);
    return () => {
      this.#ruleListeners.delete(listener);
    };
  }

  /** 解析并检查场景，通过后保存一个新版本。activate 为 true 时，这个版本成为当前生效版本 */
  submit(dslText: string, actor: SubmitActor, activate: boolean): OpResult<{ sceneId: string; version: number; status: SceneStatus; activated: boolean; warnings: CompileWarning[]; confirmRequired: boolean; conflictSet: string[] }> {
    const result = compileScene(dslText, this.#deps.context());
    if (!result.ok) {
      this.#deps.log.warn('场景没有通过静态检查，没有入库', { errors: result.errors });
      return { ok: false, code: 'static_check_failed', message: '场景没有通过静态检查', errors: result.errors };
    }
    const compiled = result.compiled;
    const sceneId = compiled.doc.id;
    const entry = this.#index.scenes[sceneId] ?? { name: compiled.doc.name, status: 'draft', current: 0, versions: [], confirmRequired: false, conflictSet: [], updatedAt: 0 };
    const version = entry.versions.length > 0 ? Math.max(...entry.versions) + 1 : 1;
    const prunedGate = compiled.warnings.some((warning) => warning.code === 'implied_gate') ? compiled.doc.gate.map(formatPredicate) : undefined;
    const text = withVersion(dslText, version, prunedGate);
    try {
      saveTextFile(this.#versionFile(sceneId, version), text);
    } catch (error) {
      this.#deps.log.error('保存场景失败', { sceneId, version, error: String((error as Error).message) });
      return { ok: false, code: 'write_failed', message: '保存场景文件失败' };
    }
    entry.versions.push(version);
    entry.name = compiled.doc.name;
    entry.updatedAt = Date.now();
    let activated = false;
    if (activate) {
      entry.current = version;
      entry.status = 'active';
      activated = true;
    }
    if (entry.current === 0 || activated) {
      entry.confirmRequired = compiled.confirmRequired;
      entry.conflictSet = compiled.conflictSet;
    }
    this.#index.scenes[sceneId] = entry;
    this.#saveIndex();
    this.#deps.log.log(LOG_KIND.sceneSaved, { sceneId, version, actor, activated, warnings: compiled.warnings.map((warning) => warning.code) });
    if (activated) this.#notify(sceneId);
    return { ok: true, sceneId, version, status: entry.status, activated, warnings: compiled.warnings, confirmRequired: compiled.confirmRequired, conflictSet: compiled.conflictSet };
  }

  /** 保存一个规则信号的定义 */
  submitRule(ruleText: string): OpResult<{ key: string }> {
    const result = compileRule(ruleText, this.#deps.context());
    if (!result.ok) {
      this.#deps.log.warn('规则信号的定义没有通过静态检查，没有保存', { errors: result.errors });
      return { ok: false, code: 'static_check_failed', message: '规则信号的定义没有通过静态检查', errors: result.errors };
    }
    const rule = result.compiled;
    this.#rules.set(rule.key, rule);
    if (!this.#saveRules()) return { ok: false, code: 'write_failed', message: '保存规则信号的定义失败' };
    this.#deps.log.info('保存了规则信号的定义', { key: rule.key, hold: rule.hold });
    for (const listener of this.#ruleListeners) {
      try {
        listener(this.listRules());
      } catch (error) {
        this.#deps.log.error('处理规则信号的变化时出错', { key: rule.key, error: String((error as Error).message) });
      }
    }
    return { ok: true, key: rule.key };
  }

  /** 让草稿状态的场景生效：最新的版本成为当前生效版本 */
  activate(id: string): OpResult<{ sceneId: string; version: number }> {
    const entry = this.#index.scenes[id];
    if (!entry) return { ok: false, code: 'scene_not_found', message: '场景不存在' };
    const target = entry.versions.length > 0 ? Math.max(...entry.versions) : 0;
    const text = target > 0 ? this.#readVersion(id, target) : undefined;
    if (!text) return { ok: false, code: 'version_not_found', message: '场景的版本文件不存在' };
    // 保存之后设备可能已经变化，生效前再检查一次
    const result = compileScene(text, this.#deps.context());
    if (!result.ok) return { ok: false, code: 'static_check_failed', message: '场景引用的设备或信号已经不存在', errors: result.errors };
    entry.current = target;
    entry.status = 'active';
    entry.confirmRequired = result.compiled.confirmRequired;
    entry.conflictSet = result.compiled.conflictSet;
    entry.updatedAt = Date.now();
    this.#saveIndex();
    this.#deps.log.log(LOG_KIND.sceneSaved, { sceneId: id, version: target, actor: 'activate', activated: true });
    this.#notify(id);
    return { ok: true, sceneId: id, version: target };
  }

  /** 场景下线：状态改为 retired，current 改为 0。放弃一个草稿时也调用它 */
  retire(id: string): OpResult<{ sceneId: string }> {
    const entry = this.#index.scenes[id];
    if (!entry) return { ok: false, code: 'scene_not_found', message: '场景不存在' };
    entry.status = 'retired';
    entry.current = 0;
    entry.updatedAt = Date.now();
    this.#saveIndex();
    this.#deps.log.info('场景已下线', { sceneId: id });
    this.#notify(id);
    return { ok: true, sceneId: id };
  }

  /** 把上一个版本的内容保存为新版本，并设为当前版本 */
  rollback(id: string): OpResult<{ sceneId: string; version: number; from: number }> {
    const entry = this.#index.scenes[id];
    if (!entry) return { ok: false, code: 'scene_not_found', message: '场景不存在' };
    const versions = [...entry.versions].sort((a, b) => a - b);
    if (versions.length < 2) return { ok: false, code: 'no_previous', message: '场景只有一个版本，没有可以回滚到的版本' };
    // 上一个版本：有生效版本时取生效版本的前一个，否则取最新版本的前一个
    const base = entry.current > 0 ? entry.current : versions[versions.length - 1];
    const baseIndex = versions.lastIndexOf(base);
    if (baseIndex <= 0) return { ok: false, code: 'no_previous', message: '场景只有一个版本，没有可以回滚到的版本' };
    const previous = versions[baseIndex - 1];
    const text = this.#readVersion(id, previous);
    if (text === undefined) return { ok: false, code: 'version_not_found', message: '上一个版本的文件不存在' };
    const version = versions[versions.length - 1] + 1;
    const newText = withVersion(text, version);
    const result = compileScene(newText, this.#deps.context());
    if (!result.ok) return { ok: false, code: 'static_check_failed', message: '上一个版本引用的设备或信号已经不存在', errors: result.errors };
    try {
      saveTextFile(this.#versionFile(id, version), newText);
    } catch (error) {
      this.#deps.log.error('保存场景失败', { sceneId: id, version, error: String((error as Error).message) });
      return { ok: false, code: 'write_failed', message: '保存场景文件失败' };
    }
    entry.versions.push(version);
    entry.current = version;
    entry.status = 'active';
    entry.confirmRequired = result.compiled.confirmRequired;
    entry.conflictSet = result.compiled.conflictSet;
    entry.updatedAt = Date.now();
    this.#saveIndex();
    this.#deps.log.log(LOG_KIND.sceneRolledBack, { sceneId: id, version, from: previous });
    this.#notify(id);
    return { ok: true, sceneId: id, version, from: previous };
  }

  /** 返回场景 DSL。不带 version 时返回当前生效版本 */
  get(id: string, version?: number): OpResult<{ dsl: string; version: number; status: SceneStatus; entry: SceneIndexEntry }> {
    const entry = this.#index.scenes[id];
    if (!entry) return { ok: false, code: 'scene_not_found', message: '场景不存在' };
    const target = version === undefined || version === 0 ? entry.current : version;
    if (target === 0) return { ok: false, code: 'no_active_version', message: '场景没有生效的版本' };
    if (!entry.versions.includes(target)) return { ok: false, code: 'version_not_found', message: '场景的这个版本不存在' };
    const dsl = this.#readVersion(id, target);
    if (dsl === undefined) return { ok: false, code: 'version_not_found', message: '场景的版本文件不存在' };
    return { ok: true, dsl, version: target, status: entry.status, entry: structuredClone(entry) };
  }

  /** 读取并解析场景，供执行器和工具使用。场景不存在、未生效或文本损坏时返回错误 */
  loadDoc(id: string, version?: number): OpResult<{ doc: SceneDoc; version: number }> {
    const got = this.get(id, version);
    if (!got.ok) return got;
    if (got.status !== 'active') return { ok: false, code: 'scene_inactive', message: '场景尚未生效' };
    const cacheKey = `${id}@${got.version}`;
    let doc = this.#docs.get(cacheKey);
    if (!doc) {
      const parsed = parseSceneDocument(got.dsl);
      if (!parsed.ok) return { ok: false, code: 'scene_inactive', message: '场景的内容无法解析' };
      doc = parsed.doc;
      this.#docs.set(cacheKey, doc);
    }
    return { ok: true, doc, version: got.version };
  }

  /** 返回场景索引 */
  list(): SceneSummary[] {
    return Object.entries(this.#index.scenes)
      .map(([sceneId, entry]) => ({ sceneId, ...structuredClone(entry) }))
      .sort((a, b) => a.sceneId.localeCompare(b.sceneId));
  }

  getEntry(id: string): SceneIndexEntry | undefined {
    const entry = this.#index.scenes[id];
    return entry ? structuredClone(entry) : undefined;
  }

  getRule(key: string): RuleDef | undefined {
    const rule = this.#rules.get(key);
    return rule ? structuredClone(rule) : undefined;
  }

  listRules(): RuleDef[] {
    return [...this.#rules.values()].map((rule) => structuredClone(rule));
  }

  /** 把设备组展开，列出场景设置的每一对“设备 × 功能点”，供统一仲裁模块使用 */
  resolve(doc: SceneDoc): string[] {
    const pairs = new Set<string>();
    for (const step of doc.steps) {
      const actions = step.kind === 'action' ? [step.action] : step.kind === 'parallel' ? step.actions : [];
      for (const action of actions) {
        for (const deviceId of expandTarget(action.target, this.#deps.context())) {
          for (const point of Object.keys(action.set)) pairs.add(`${deviceId}.${point}`);
        }
      }
    }
    return [...pairs].sort();
  }

  /** 场景设置的设备和功能点，按设备归并 */
  expandCommands(doc: SceneDoc): { deviceId: string; points: string[] }[] {
    const byDevice = new Map<string, Set<string>>();
    for (const pair of this.resolve(doc)) {
      const index = pair.lastIndexOf('.');
      const deviceId = pair.slice(0, index);
      const point = pair.slice(index + 1);
      const points = byDevice.get(deviceId) ?? new Set<string>();
      points.add(point);
      byDevice.set(deviceId, points);
    }
    return [...byDevice.entries()].map(([deviceId, points]) => ({ deviceId, points: [...points].sort() })).sort((a, b) => a.deviceId.localeCompare(b.deviceId));
  }
}
