/*
 * 设备在界面上的文字和颜色：连接状态的说法和对应的颜色，以及设备卡片和设备页里每一行共用的背景色。
 * 首页的设备卡片和设备管理页共用。配色是浅色的，与应用的状态页一致。
 */

const COLOR_ONLINE: string = '#1BA035';
const COLOR_OFFLINE: string = '#8C8C8C';

/* 设备卡片和设备页里每一行的背景 */
export const COLOR_ROW: string = '#F1F3F5';
/* 「连接中」的颜色，也用于设备页的「配对中…」 */
export const COLOR_CONNECTING: string = '#0A59F7';

/** 连接状态在界面上的说法：在线、连接中、离线。 */
export function stateLabelOf(state: string): string {
  if (state === 'online') {
    return '在线';
  }
  if (state === 'connecting') {
    return '连接中';
  }
  return '离线';
}

/** 连接状态的颜色，与 stateLabelOf 的说法对应。 */
export function stateColorOf(state: string): string {
  if (state === 'online') {
    return COLOR_ONLINE;
  }
  if (state === 'connecting') {
    return COLOR_CONNECTING;
  }
  return COLOR_OFFLINE;
}
