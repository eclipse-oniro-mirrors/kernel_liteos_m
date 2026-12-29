/*
 * 设备管理服务：界面上使用设备管理的唯一入口，自己不是界面。
 *
 * 首页的设备卡片和设备管理页都要显示设备的状态，所以设备管理不属于某一个页面，由这里统一持有：
 * - 首页需要它期间（打开之后），设备管理一直运行；
 * - 设备管理的事件送给所有登记的页面，页面在出现时登记、消失时注销。
 *
 * 这个服务不做别的业务：扫描、配对、移除直接交给原生桥。
 * 启动成功时送出一条 changed 事件，页面据此取快照；启动失败时送出一条 scanFailed 事件，
 * 错误码是协议核心的错误码，拿不到事件回调时是 -1。
 *
 * 除了日志，这个文件不使用 OpenHarmony 的接口，可以在电脑上测试（tests/oneconnect-device-service.test.mjs）。
 */

import { hilog } from '@kit.PerformanceAnalysisKit';

import type { AppSnapshot } from './OneConnectNative';
import { AppEvent, OneConnectNative } from './OneConnectNative';

const DOMAIN: number = 0x0C06;
const TAG: string = 'OneConnectApp';

/** 收到设备管理的事件时的回调，在 ArkTS 线程上被调用 */
export type DeviceEventListener = (event: AppEvent) => void;

function emptySnapshot(): AppSnapshot {
  const snapshot: AppSnapshot = { paired: [], discovered: [] };
  return snapshot;
}

function eventOf(type: string): AppEvent {
  const event = new AppEvent();
  event.type = type;
  return event;
}

export class DeviceService {
  private static instance: DeviceService | undefined = undefined;
  private listeners: DeviceEventListener[] = [];
  /* 首页需要设备管理：打开之后保持到关闭 */
  private wanted: boolean = false;
  private running: boolean = false;
  private kvRootDir: string = '';
  /* 最近一次启动的结果：0 成功，其余是协议核心的错误码，拿不到事件回调时是 -1 */
  private lastStartResult: number = 0;

  static getInstance(): DeviceService {
    if (DeviceService.instance === undefined) {
      DeviceService.instance = new DeviceService();
    }
    return DeviceService.instance;
  }

  /* 首页开始需要设备管理。kvRootDir 是应用沙箱内的可写目录，控制端的身份和已接入设备的记录都保存在它下面。 */
  open(kvRootDir: string): void {
    this.kvRootDir = kvRootDir;
    this.wanted = true;
    this.apply();
  }

  /* 首页不再需要设备管理。 */
  close(): void {
    this.wanted = false;
    this.apply();
  }

  addListener(listener: DeviceEventListener): void {
    this.listeners.push(listener);
  }

  removeListener(listener: DeviceEventListener): void {
    this.listeners = this.listeners.filter((item: DeviceEventListener) => item !== listener);
  }

  /* 设备管理是否在运行。没有运行时，下面的几个方法不做任何事，getSnapshot 返回空的快照。 */
  isRunning(): boolean {
    return this.running;
  }

  /* 最近一次启动的结果：0 成功，其余是协议核心的错误码，拿不到事件回调时是 -1。 */
  startResult(): number {
    return this.lastStartResult;
  }

  getSnapshot(): AppSnapshot {
    if (!this.running) {
      return emptySnapshot();
    }
    return OneConnectNative.getSnapshot();
  }

  startScan(): void {
    if (this.running) {
      OneConnectNative.startScan();
    }
  }

  pairDevice(udid: string): void {
    if (this.running) {
      OneConnectNative.pairDevice(udid);
    }
  }

  removeDevice(udid: string): void {
    if (this.running) {
      OneConnectNative.removeDevice(udid);
    }
  }

  /* 让运行状态与「首页是否需要」保持一致。 */
  private apply(): void {
    if (this.wanted && !this.running) {
      this.start();
    } else if (!this.wanted && this.running) {
      this.stop();
    }
  }

  private start(): void {
    const onEvent = (event: AppEvent): void => {
      this.emit(event);
    };
    if (OneConnectNative.setEventCallback(onEvent) !== 0) {
      this.failStart(-1, 'cannot register the event callback');
      return;
    }
    const rc: number = OneConnectNative.init(this.kvRootDir);
    if (rc !== 0) {
      /* 事件回调已经登记，启动却没有成功：释放它，下一次启动重新登记。 */
      OneConnectNative.release();
      this.failStart(rc, 'init');
      return;
    }
    OneConnectNative.setProtocolLogLevel(1); /* INFO：联调期协议日志进 hilog */
    this.running = true;
    this.lastStartResult = 0;
    hilog.info(DOMAIN, TAG, 'device service: started');
    this.emit(eventOf('changed'));
  }

  private stop(): void {
    OneConnectNative.release();
    this.running = false;
    hilog.info(DOMAIN, TAG, 'device service: stopped');
  }

  private failStart(code: number, what: string): void {
    this.running = false;
    this.lastStartResult = code;
    hilog.error(DOMAIN, TAG, 'device service: start failed at %{public}s, rc=%{public}d', what, code);
    const event = eventOf('scanFailed');
    event.code = code;
    event.msg = '设备管理没有启动';
    this.emit(event);
  }

  private emit(event: AppEvent): void {
    /* 监听者可能在处理事件时注销自己，所以按一份副本遍历。 */
    const listeners: DeviceEventListener[] = this.listeners.slice();
    for (const listener of listeners) {
      listener(event);
    }
  }
}
