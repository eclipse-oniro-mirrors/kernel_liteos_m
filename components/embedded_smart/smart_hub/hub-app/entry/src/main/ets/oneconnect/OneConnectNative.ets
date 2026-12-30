/*
 * 原生桥（liboneconnect_napi.so）在 ArkTS 侧的包装：调用桥的方法、把 JSON 字符串解析成带类型的对象。
 * 桥的接口形状见 cpp/types/liboneconnect_napi/Index.d.ts；事件的类型见
 * 同级组件 oneconnect 的 controller/management/controller/device_controller.h 文件头。
 */

import oneconnect from 'liboneconnect_napi.so';

/** 可发现设备（本轮扫描发现、尚未接入）。 */
export interface DiscoveredDevice {
  udid: string;
  prodId: string;
  /** 类型名：已知 prodId 映射（如 00414→摄像头），未知为「设备(prodId)」 */
  typeLabel: string;
  /** 显示名：官方发现应答不带名称，用脱敏序列号兜底 */
  displayName: string;
  deviceSn: string;
  baseUrl: string;
}

/** 已接入设备：在可发现设备的字段之外多一个连接状态。 */
export interface PairedDeviceView extends DiscoveredDevice {
  /** connecting（连接中）| online（在线）| offline（离线） */
  state: string;
}

/** 状态快照：界面每次收到 changed 事件后重新取一次。 */
export interface AppSnapshot {
  paired: PairedDeviceView[];
  discovered: DiscoveredDevice[];
}

/** 桥送出的事件。按 type 区分，只用到其中一部分字段。 */
export class AppEvent {
  type: string = '';
  /** scanFinished：本轮可发现设备数 */
  count: number = 0;
  /** scanFailed / pairFailed：错误码 */
  code: number = 0;
  msg: string = '';
  /** pairFailed / personPassed / removed：事件涉及的设备 */
  udid: string = '';
  /** personPassed：事件标识与设备侧时间（epoch 毫秒） */
  eventId: string = '';
  /** personPassed / wakeReported：设备侧时间，epoch 毫秒 */
  timestamp: number = 0;
  /** wakeReported：唤醒的标识、得分和响度 */
  wakeId: string = '';
  score: number = 0;
  loudness: number = 0;
  /** removed：设备是否确认收到解除配对命令 */
  deviceConfirmed: boolean = false;
}

export type ScanPhase = 'idle' | 'scanning' | 'done' | 'failed';

function parseEvent(raw: string): AppEvent {
  const parsed: Record<string, Object> = JSON.parse(raw) as Record<string, Object>;
  const event = new AppEvent();
  event.type = (parsed['type'] as string) ?? '';
  event.count = (parsed['count'] as number) ?? 0;
  event.code = (parsed['code'] as number) ?? 0;
  event.msg = (parsed['msg'] as string) ?? '';
  event.udid = (parsed['udid'] as string) ?? '';
  event.eventId = (parsed['eventId'] as string) ?? '';
  event.timestamp = (parsed['timestamp'] as number) ?? 0;
  event.wakeId = (parsed['wakeId'] as string) ?? '';
  event.score = (parsed['score'] as number) ?? 0;
  event.loudness = (parsed['loudness'] as number) ?? 0;
  event.deviceConfirmed = (parsed['deviceConfirmed'] as boolean) ?? false;
  return event;
}

/** 已接入设备里标识为 udid 的那一台；不在已接入设备里时返回 undefined。 */
export function pairedDeviceOf(paired: PairedDeviceView[], udid: string): PairedDeviceView | undefined {
  for (const device of paired) {
    if (device.udid === udid) {
      return device;
    }
  }
  return undefined;
}

function emptySnapshot(): AppSnapshot {
  const snapshot: AppSnapshot = { paired: [], discovered: [] };
  return snapshot;
}

export class OneConnectNative {
  /** 注册事件回调。须先于 init；回调在 ArkTS 线程上执行。返回 0 成功。 */
  static setEventCallback(onEvent: (event: AppEvent) => void): number {
    const rawCallback = (rawEvent: string): void => {
      onEvent(parseEvent(rawEvent));
    };
    return oneconnect.setEventCallback(rawCallback);
  }

  /** 启动协议核心与设备管理，并开始第一轮扫描。kvRootDir 必须是应用沙箱内的可写目录；控制端的身份和
   * 已接入设备记录都保存在它下面，所以每次要用同一个目录。返回 0 成功。 */
  static init(kvRootDir: string): number {
    return oneconnect.init(kvRootDir);
  }

  /** 0=DEBUG 1=INFO 2=WARN 3=ERROR 4=FATAL 5=OFF */
  static setProtocolLogLevel(level: number): void {
    oneconnect.setProtocolLogLevel(level);
  }

  /** 重新扫描：刷新可发现设备列表，并重新连接本轮被发现到的已接入设备。 */
  static startScan(): void {
    oneconnect.startScan();
  }

  /** 用固定 PIN 配对一台本轮扫描发现的设备。 */
  static pairDevice(udid: string): void {
    oneconnect.pairDevice(udid);
  }

  /** 移除一台已接入设备（解除配对）。 */
  static removeDevice(udid: string): void {
    oneconnect.removeDevice(udid);
  }

  /** 当前状态快照。 */
  static getSnapshot(): AppSnapshot {
    const raw: string = oneconnect.getSnapshot();
    if (raw === '') {
      return emptySnapshot();
    }
    return JSON.parse(raw) as AppSnapshot;
  }

  /** 停止并释放协议核心与设备管理。 */
  static release(): void {
    oneconnect.release();
  }
}
