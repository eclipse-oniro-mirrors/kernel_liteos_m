/**
 * OneConnect 设备管理的原生桥（liboneconnect_napi.so）。
 *
 * 接口命名参考官方 DeviceManager.ets（见同级组件 oneconnect 的 controller/core/docs/api.md「应用接入形态」）：
 * 日志开关与初始化沿用官方的名字，扫描、配对、移除、释放按本应用的需要命名。
 * 配对、连接、探活、移除的次序与状态在设备管理里（同级的 oneconnect/controller/management/），界面只做三件事：
 * 调用下面的方法、接收事件、取快照。
 *
 * 返回值 0 表示成功；init 的其余返回值是协议核心的错误码（见 api.md「错误码」）。
 *
 * 事件（callback 收到的 JSON 字符串）：changed / scanFinished / scanFailed / pairFailed / personPassed /
 * wakeReported / removed，形状见 oneconnect/controller/management/controller/device_controller.h 文件头。
 */

/** 注册事件回调。须先于 init 调用；返回 0 成功。 */
export const setEventCallback: (callback: (event: string) => void) => number;
/**
 * 初始化协议核心与设备管理，读出已接入设备记录并开始第一轮扫描。
 * kvRootDir 必须是应用沙箱内的可写目录，控制端的身份和已接入设备记录都保存在它下面。
 * 配对用固定开发 PIN（与官方样例一致）。
 */
export const init: (kvRootDir: string) => number;
export const setProtocolLogEnabled: (enabled: boolean) => void;
/** 协议日志级别：0=DEBUG 1=INFO 2=WARN 3=ERROR 4=FATAL 5=OFF，默认 INFO */
export const setProtocolLogLevel: (level: number) => void;
/** 重新扫描：刷新可发现设备列表，并重新连接本轮被发现到的已接入设备。 */
export const startScan: () => void;
/** 用固定 PIN 配对一台本轮扫描发现的设备。结果经 pairFailed 事件或快照反映。 */
export const pairDevice: (udid: string) => void;
/** 移除一台已接入设备（解除配对）。结果经 removed 事件送出。 */
export const removeDevice: (udid: string) => void;
/** 当前状态快照 JSON：{"paired":[{udid,prodId,typeLabel,displayName,deviceSn,baseUrl,state}],
 * "discovered":[{udid,prodId,typeLabel,displayName,deviceSn,baseUrl}]} */
export const getSnapshot: () => string;
/** 停止并释放协议核心与设备管理。 */
export const release: () => void;
