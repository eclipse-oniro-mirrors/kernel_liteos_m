// 识别说话的成员（02 §8）。识别不出时一律得到 guest。
import type { MemberId, RoomId } from './types.ts';
import { GUEST_ID, type MemberRegistry } from './members.ts';

export type IdentitySource = 'voice' | 'app' | 'panel';

/** 入口设备给出的身份信息 */
export interface Identity {
  source: IdentitySource;
  /** source 为 voice 时的声纹编号 */
  voiceprint?: string;
  /** source 为 voice 时的置信度，0 到 1 */
  confidence?: number;
  /** source 为 app 时的登录账号 */
  appAccount?: string;
  /** source 为 panel 时，面板上登录的成员 */
  memberId?: string;
  /** 入口设备所在的房间 */
  room?: RoomId;
}

/**
 * 识别规则（02 §8.2）：
 *   语音：置信度不低于 identifyConfidence，并且声纹编号与某个成员的 voiceprint 相同 → 该成员；否则 guest
 *   手机 App：登录账号与某个成员的 appAccount 相同 → 该成员；否则 guest
 *   中控屏：memberId 是已登记的成员 → 该成员；否则 guest
 */
export function identifyMember(identity: Identity | undefined, members: MemberRegistry, identifyConfidence: number): MemberId {
  if (!identity || typeof identity !== 'object') return GUEST_ID;
  const list = members.list();
  switch (identity.source) {
    case 'voice': {
      if (typeof identity.confidence !== 'number' || identity.confidence < identifyConfidence) return GUEST_ID;
      const matched = list.find((member) => member.identify.voiceprint !== undefined && member.identify.voiceprint === identity.voiceprint);
      return matched ? matched.memberId : GUEST_ID;
    }
    case 'app': {
      const matched = list.find((member) => member.identify.appAccount !== undefined && member.identify.appAccount === identity.appAccount);
      return matched ? matched.memberId : GUEST_ID;
    }
    case 'panel': {
      const member = members.getMember(identity.memberId ?? '');
      return member ? member.memberId : GUEST_ID;
    }
    default:
      return GUEST_ID;
  }
}
