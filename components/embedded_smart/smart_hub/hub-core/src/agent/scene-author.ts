// 场景和规则信号的起草、提交、生效和下线（05 §7），以及显式反馈的记录（05 §10）。
import type { CompileError } from '../common/types.ts';
import type { DslModule } from '../dsl/dsl-module.ts';
import { parseSceneDocument } from '../dsl/schema.ts';
import type { ToolOutcome } from './intents.ts';

function failed(code: string, message: string, extra: Record<string, unknown> = {}): ToolOutcome {
  return { ok: false, code, message, ...extra };
}

export interface SceneAuthorDeps {
  dsl: DslModule;
}

export class SceneAuthor {
  readonly #deps: SceneAuthorDeps;

  constructor(deps: SceneAuthorDeps) {
    this.#deps = deps;
  }

  /** 提交场景 DSL。confirmed 为 true 时保存后直接生效，否则保存为草稿 */
  saveScene(dslText: unknown, confirmed: unknown): ToolOutcome {
    if (typeof dslText !== 'string' || dslText.trim() === '') return failed('invalid_params', 'dsl 必须是场景 DSL 的 YAML 文本');
    const result = this.#deps.dsl.submit(dslText, 'agent', confirmed === true);
    if (!result.ok) {
      return failed('static_check_failed', '场景没有通过静态检查', {
        errors: (result.errors ?? []).map((error: CompileError) => ({ code: error.code, field: error.field, message: error.message })),
      });
    }
    return {
      ok: true,
      message: result.activated ? `场景已保存并生效，版本 ${result.version}` : `场景已保存为草稿，版本 ${result.version}。用户同意后调用 activateScene 让它生效`,
      sceneId: result.sceneId,
      version: result.version,
      status: result.status,
      confirmRequired: result.confirmRequired,
      warnings: result.warnings.map((warning) => ({ code: warning.code, message: warning.message })),
    };
  }

  /** 提交一个规则信号的定义 */
  saveRule(ruleText: unknown): ToolOutcome {
    if (typeof ruleText !== 'string' || ruleText.trim() === '') return failed('invalid_params', 'rule 必须是规则信号定义的 YAML 文本');
    const result = this.#deps.dsl.submitRule(ruleText);
    if (!result.ok) {
      return failed('static_check_failed', '规则信号的定义没有通过静态检查', {
        errors: (result.errors ?? []).map((error: CompileError) => ({ code: error.code, field: error.field, message: error.message })),
      });
    }
    return { ok: true, message: '规则信号的定义已保存', key: result.key };
  }

  /** 场景的标识、名称、状态、触发方式、紧急程度和告知方式 */
  listScenes(): ToolOutcome {
    const scenes = this.#deps.dsl.list().map((scene) => {
      const version = scene.current || (scene.versions.length ? Math.max(...scene.versions) : 0);
      const loaded = version ? this.#deps.dsl.get(scene.sceneId, version) : undefined;
      const parsed = loaded?.ok ? parseSceneDocument(loaded.dsl) : undefined;
      return {
        sceneId: scene.sceneId,
        name: scene.name,
        status: scene.status,
        version: scene.current,
        confirmRequired: scene.confirmRequired,
        trigger: parsed?.ok ? parsed.doc.trigger : undefined,
        urgency: parsed?.ok ? parsed.doc.urgency : undefined,
        notify: parsed?.ok ? parsed.doc.notify : undefined,
      };
    });
    return { ok: true, message: `共 ${scenes.length} 个场景`, scenes };
  }

  getScene(sceneId: string): ToolOutcome {
    // 草稿和已下线的场景没有生效版本：返回最新的一个版本
    const entry = this.#deps.dsl.getEntry(sceneId);
    const latest = entry && entry.current === 0 && entry.versions.length > 0 ? Math.max(...entry.versions) : undefined;
    const got = latest ? this.#deps.dsl.get(sceneId, latest) : this.#deps.dsl.get(sceneId);
    if (!got.ok) return failed(got.code, got.code === 'scene_not_found' ? '场景不存在' : '场景没有生效的版本');
    return { ok: true, message: '场景 DSL', sceneId, version: got.version, status: got.status, dsl: got.dsl };
  }

  activateScene(sceneId: string): ToolOutcome {
    const result = this.#deps.dsl.activate(sceneId);
    if (!result.ok) return failed(result.code, result.code === 'scene_not_found' ? '场景不存在' : result.message ?? '无法生效', result.errors ? { errors: result.errors } : {});
    return { ok: true, message: `场景已生效，版本 ${result.version}`, sceneId, version: result.version };
  }

  retireScene(sceneId: string): ToolOutcome {
    const result = this.#deps.dsl.retire(sceneId);
    if (!result.ok) return failed(result.code, '场景不存在');
    return { ok: true, message: '场景已下线', sceneId };
  }

}
