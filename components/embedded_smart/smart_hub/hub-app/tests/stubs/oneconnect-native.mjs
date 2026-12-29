// OneConnectNative.ets 的替身：不调用原生桥，只记下调用。初始化的结果、快照的内容由测试设置，
// 测试通过 pushEvent 把设备管理的事件送给服务登记的回调。

const state = {
  /** 按发生顺序记录的调用，每项是 [方法名, 参数…] */
  calls: [],
  /** 服务登记的事件回调 */
  callback: null,
  /** init 的返回值 */
  initResult: 0,
  /** getSnapshot 返回的快照 */
  snapshot: { paired: [], discovered: [] }
};

/** 每个测试开始时调用 */
export function resetBridge() {
  state.calls = [];
  state.callback = null;
  state.initResult = 0;
  state.snapshot = { paired: [], discovered: [] };
}

/** 供测试查看状态 */
export function bridge() {
  return state;
}

/** 代替设备管理送出一条事件 */
export function pushEvent(event) {
  if (state.callback) {
    state.callback(event);
  }
}

/** 某个方法被调用的次数 */
export function callCount(name) {
  return state.calls.filter((call) => call[0] === name).length;
}

/* 与 OneConnectNative.ets 中的同名类保持相同的字段；服务用它构造自己送出的事件 */
export class AppEvent {
  type = '';
  count = 0;
  code = 0;
  msg = '';
  udid = '';
  eventId = '';
  timestamp = 0;
  deviceConfirmed = false;
}

export class OneConnectNative {
  static setEventCallback(onEvent) {
    state.calls.push(['setEventCallback']);
    state.callback = onEvent;
    return 0;
  }

  static init(kvRootDir) {
    state.calls.push(['init', kvRootDir]);
    return state.initResult;
  }

  static setProtocolLogLevel(level) {
    state.calls.push(['setProtocolLogLevel', level]);
  }

  static startScan() {
    state.calls.push(['startScan']);
  }

  static pairDevice(udid) {
    state.calls.push(['pairDevice', udid]);
  }

  static removeDevice(udid) {
    state.calls.push(['removeDevice', udid]);
  }

  static getSnapshot() {
    return state.snapshot;
  }

  static release() {
    state.calls.push(['release']);
    state.callback = null;
  }
}
