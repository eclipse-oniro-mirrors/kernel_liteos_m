// 成员注册表（02 §7）。成员保存在数据目录下的 members.json。
//
// 文件不存在时写入一份默认内容：一个所有者成员（成员标识 owner），没有配置任何身份识别方式（开发方案的假设清单 4）。
// 文件无法读取，或者成员中没有所有者时，按文件损坏处理：原文件改名为以 .bak 结尾的文件，写入默认内容，写一条警告日志。
import path from 'node:path';
import type { MemberId, MemberRole, Recorder } from './types.ts';
import { backupFile, ensureDefaultFile, loadJsonFile, saveJsonFile, type VersionedFile } from './file-store.ts';

export interface Member {
  memberId: MemberId;
  name: string;
  role: MemberRole;
  /** 身份识别方式 */
  identify: {
    /** 声纹编号，由本地语音的声纹识别给出 */
    voiceprint?: string;
    /** 手机 App 的登录账号 */
    appAccount?: string;
  };
}

export interface MemberFile extends VersionedFile {
  members: Member[]; // 至少有一个角色为 OWNER 的成员
  vulnerable: boolean; // 家中是否有婴儿或需要照护的病人
}

export const MEMBERS_FILE = 'members.json';
export const GUEST_ID: MemberId = 'guest';

const ROLES: MemberRole[] = ['OWNER', 'ADMIN', 'MEMBER', 'SHARE'];
const ROLE_WEIGHT: Record<MemberRole, number> = { OWNER: 4, ADMIN: 3, MEMBER: 2, SHARE: 1 };

/** 内置的访客成员，不在文件中 */
export const GUEST: Member = { memberId: GUEST_ID, name: '访客', role: 'SHARE', identify: {} };

export function defaultMemberFile(): MemberFile {
  return {
    formatVersion: 1,
    members: [{ memberId: 'owner', name: '所有者', role: 'OWNER', identify: {} }],
    vulnerable: false,
  };
}

function parseMembers(data: Record<string, unknown>, log: Recorder): { ok: true; file: MemberFile } | { ok: false; reason: string } {
  if (!Array.isArray(data.members)) return { ok: false, reason: 'members 不是列表' };
  const members: Member[] = [];
  for (const item of data.members as unknown[]) {
    const member = item as Partial<Member> | null;
    if (
      typeof member !== 'object' ||
      member === null ||
      typeof member.memberId !== 'string' ||
      member.memberId === '' ||
      typeof member.name !== 'string' ||
      !ROLES.includes(member.role as MemberRole)
    ) {
      log.warn('忽略了一个内容不完整的成员', { memberId: typeof member?.memberId === 'string' ? member.memberId : undefined });
      continue;
    }
    const identify = typeof member.identify === 'object' && member.identify !== null ? member.identify : {};
    const parsed: Member = { memberId: member.memberId, name: member.name, role: member.role as MemberRole, identify: {} };
    if (typeof identify.voiceprint === 'string') parsed.identify.voiceprint = identify.voiceprint;
    if (typeof identify.appAccount === 'string') parsed.identify.appAccount = identify.appAccount;
    members.push(parsed);
  }
  if (!members.some((member) => member.role === 'OWNER')) return { ok: false, reason: '成员中没有所有者' };
  return { ok: true, file: { formatVersion: 1, members, vulnerable: data.vulnerable === true } };
}

export class MemberRegistry {
  readonly #members: Map<MemberId, Member>;
  readonly #vulnerable: boolean;

  constructor(file: MemberFile) {
    this.#members = new Map(file.members.map((member) => [member.memberId, member]));
    this.#vulnerable = file.vulnerable;
  }

  /** 读取成员文件。数据目录里没有这个文件时，把 defaultsDir/members.json 的内容写进去。 */
  static load(dataDir: string, defaultsDir: string, log: Recorder): MemberRegistry {
    const file = path.join(dataDir, MEMBERS_FILE);
    const fallback = (): MemberFile => {
      saveJsonFile(file, defaultMemberFile());
      return defaultMemberFile();
    };
    const outcome = loadJsonFile<Record<string, unknown>>(file, { checkVersion: false });
    if (outcome.status === 'missing') {
      if (ensureDefaultFile(file, path.join(defaultsDir, MEMBERS_FILE)) === 'failed') fallback();
      return new MemberRegistry(defaultMemberFile());
    }
    if (outcome.status === 'corrupt') {
      log.warn('成员文件无法读取，已备份原文件并写入默认内容', { file, reason: outcome.error });
      backupFile(file);
      return new MemberRegistry(fallback());
    }
    const parsed = parseMembers(outcome.data, log);
    if (!parsed.ok) {
      log.warn('成员文件的内容不完整，已备份原文件并写入默认内容', { file, reason: parsed.reason });
      backupFile(file);
      return new MemberRegistry(fallback());
    }
    return new MemberRegistry(parsed.file);
  }

  /** 返回成员信息，找不到时返回 undefined。访客是内置的成员 */
  getMember(memberId: MemberId): Member | undefined {
    if (memberId === GUEST_ID) return GUEST;
    return this.#members.get(memberId);
  }

  list(): Member[] {
    return [...this.#members.values()];
  }

  /** 角色的权重：OWNER 4，ADMIN 3，MEMBER 2，SHARE 1 */
  getRoleWeight(role: MemberRole): number {
    return ROLE_WEIGHT[role];
  }

  /** 所有成员中最大的角色权重。没有任何成员时取 1 */
  maxRoleWeight(): number {
    return this.#members.size ? Math.max(...[...this.#members.values()].map((member) => ROLE_WEIGHT[member.role])) : 1;
  }

  /** 家中是否有婴儿或需要照护的病人 */
  isVulnerable(): boolean {
    return this.#vulnerable;
  }
}
