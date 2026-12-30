/*
 * 设备管理页：可发现设备（可配对）、已接入设备（名称、连接状态、地址，可移除）、重新扫描。
 * 模块从上到下就是「扫到 → 配对 → 已接入」的流程顺序。页面的配色和字号与应用的状态页保持一致。
 *
 * 界面不保存设备状态：每次收到 changed 事件就重新取一次快照（协议核心与设备管理的状态都在原生层，
 * 见同级组件 oneconnect 的 controller/management/controller/device_controller.h）。配对、移除、扫描都是异步的，结果经事件回来。
 *
 * 设备管理不归本页所有，由设备管理服务（DeviceService）持有，首页的设备卡片也在用它。本页出现时向服务
 * 登记为监听者、消失时注销，并在出现时开始一轮扫描，这一轮的结果由事件送回。设备管理送出的其他事件
 * （有人经过、唤醒上报）这个页面不处理。
 *
 * 遥控器可操作：方向键在可聚焦的按钮之间移动（每台设备的「配对」「移除」、页首的「返回」和底部的
 * 「重新扫描」），「确定」触发聚焦的按钮。页面打开后焦点先放在「重新扫描」上；可配对的设备第一次
 * 出现时，再把焦点挪到第一台的「配对」上，这样遥控器随时有落点。焦点不主动放到「移除」上：打开
 * 页面后直接按「确定」不应该解除配对。之后焦点由用户操作，不再自动挪动。
 */

import { hilog } from '@kit.PerformanceAnalysisKit';

import {
  AppEvent,
  AppSnapshot,
  DiscoveredDevice,
  PairedDeviceView,
  ScanPhase,
  pairedDeviceOf
} from '../oneconnect/OneConnectNative';
import { DeviceService, DeviceEventListener } from '../oneconnect/DeviceService';
import { COLOR_CONNECTING, COLOR_ROW, stateColorOf, stateLabelOf } from '../oneconnect/DeviceView';

const DOMAIN: number = 0x0C06;
const TAG: string = 'OneConnectApp';
/* 协议核心的「本机无可用本地 IP」扫描失败码（iotc_constants.h 的
 * IOTC_SCAN_ERR_NO_LOCAL_IP，ArkTS 侧无该头文件，独立字面值加注释指路）。 */
const SCAN_ERR_NO_LOCAL_IP: number = 1039;
/* 配对被设备拒绝的原因之一：这台设备已经接入了另一个控制端。一台设备同一时间只保存一个控制端的
 * 配对凭据，已有凭据时它拒绝别的控制端配对，原有的接入不受影响。每个应用是一个控制端，所以
 * 「另一个控制端」在使用中就是「另一个应用」。数值是设备侧组件的错误码
 * IOTC_CORE_BLE_UIDHASH_NOT_MATCH（communication_iot_connect 的 iotc_errcode.h）。 */
const PAIR_ERR_OWNED_BY_ANOTHER: number = -393196;
/** 提示默认显示的毫秒数 */
const TOAST_MS: number = 3500;
/** 说明文字较长的那条提示显示的毫秒数 */
const TOAST_LONG_MS: number = 6000;
/** 组件标识：请求焦点时用（遥控器操作） */
const ID_BACK: string = 'back-button';
const ID_RESCAN: string = 'rescan-button';
/* 配色（浅色，与应用的状态页一致） */
const COLOR_FAILURE: string = '#E84026';
const COLOR_REMOVE_PRESSED: string = '#E5E8EA';
/* 焦点框：这块板子的系统默认不显示焦点态，按钮聚焦时自己画一圈边框 */
const FOCUS_BORDER: BorderOptions = { width: 3, color: '#182431' };
const REMOVE_FOCUS_BORDER: BorderOptions = { width: 2, color: '#182431' };
const NO_BORDER: BorderOptions = { width: 0 };

/** 列表项的副标题：类型、序列号、地址 */
function infoLineOf(device: DiscoveredDevice): string {
  return device.typeLabel + '　序列号 ' + device.deviceSn + '　地址 ' + device.baseUrl;
}

@Entry
@Component
struct OneConnectDevices {
  @State scanPhase: ScanPhase = 'idle';
  @State scanCount: number = 0;
  @State failMsg: string = '';
  @State failCode: number = -1;
  @State paired: PairedDeviceView[] = [];
  @State discovered: DiscoveredDevice[] = [];
  @State pairingUdid: string = '';
  private focusPlaced: boolean = false;
  /* 当前聚焦的按钮（遥控器操作的落点）；列表刷新后把焦点还给它 */
  private focusedId: string = '';
  /* 向设备管理服务登记的监听者，注销时要用同一个函数 */
  private listener: DeviceEventListener = (_event: AppEvent): void => {};

  private placeInitialFocus(): void {
    if (this.focusPlaced) {
      return;
    }
    if (this.discovered.length === 0) {
      return;
    }
    this.focusPlaced = true;
    /* 列表项要到下一帧才生成：稍等再请求，让它先渲染出来。等待期间列表可能被清空
     * （新一轮扫描开始时协议核心会清掉上一轮的结果），那时不改放，等设备再出现时重新放。 */
    setTimeout(() => {
      if (this.discovered.length === 0) {
        this.focusPlaced = false;
        return;
      }
      this.moveFocus('pair-' + this.discovered[0].udid);
    }, 150);
  }

  private refreshSnapshot(): void {
    const snapshot: AppSnapshot = DeviceService.getInstance().getSnapshot();
    this.paired = snapshot.paired;
    this.discovered = snapshot.discovered;
    /* 「扫描完成，发现 N 台」的 N 跟着可配对列表走：配对完成后设备从列表里移走，
     * 下一轮扫描结束前这句提示不该还数着它。 */
    if (this.scanPhase === 'done') {
      this.scanCount = this.discovered.length;
    }
    for (const device of this.paired) {
      hilog.info(DOMAIN, TAG, 'snapshot: %{public}s %{public}s state=%{public}s', device.displayName,
        device.udid.substring(0, 8), device.state);
    }
    this.placeInitialFocus();
    if (this.focusedId !== '') {
      this.moveFocus(this.focusedId);
    }
    if (this.pairingUdid !== '') {
      const pairedNow: boolean = pairedDeviceOf(this.paired, this.pairingUdid) !== undefined;
      let stillDiscoverable: boolean = false;
      for (const device of this.discovered) {
        if (device.udid === this.pairingUdid) {
          stillDiscoverable = true;
        }
      }
      if (!stillDiscoverable) {
        /* 已进入已接入列表（或已不在可发现列表里）：配对过程结束。配对时「配对」按钮换成了
         * 「配对中…」，焦点挪去了「重新扫描」；配对成功后焦点就留在那里。 */
        this.pairingUdid = '';
        if (pairedNow) {
          this.showToast('配对成功，正在连接设备');
        }
      }
    }
  }

  private showToast(message: string, duration: number = TOAST_MS): void {
    this.getUIContext().getPromptAction().showToast({ message: message, duration: duration });
  }

  /* 把焦点移到指定标识的组件上（页面 UIContext 的焦点控制器）。组件可能要到下一帧才
   * 生成，所以总是稍等再请求；拿不到焦点时保持现状，方向键仍能移过去。 */
  private moveFocus(id: string): void {
    /* 先记下目标：请求要等组件渲染出来（延迟发出），这期间如果列表刷新，
     * 刷新后还原焦点时也应还原到这个目标，而不是先前聚焦的按钮。 */
    this.focusedId = id;
    setTimeout(() => {
      try {
        const controller = this.getUIContext().getFocusController();
        /* 这块开发板的系统按平板形态配置：默认不显示焦点态，方向键也不移动焦点。显式激活
         * 焦点态（并保持，不因鼠标、触摸而取消），遥控器的方向键才会移动焦点。 */
        controller.activate(true, false);
        controller.requestFocus(id);
      } catch (err) {
        hilog.warn(DOMAIN, TAG, 'requestFocus failed: %{public}s', JSON.stringify(err));
        /* 那个按钮已经不在了（例如设备被移除）：焦点交给「重新扫描」，遥控器不会失去落点 */
        this.focusedId = '';
        if (id !== ID_RESCAN) {
          this.moveFocus(ID_RESCAN);
        }
      }
    }, 50);
  }

  private handleEvent(event: AppEvent): void {
    hilog.info(DOMAIN, TAG, 'event %{public}s udid=%{public}s code=%{public}d', event.type, event.udid, event.code);
    if (event.type === 'changed') {
      this.refreshSnapshot();
    } else if (event.type === 'scanFinished') {
      this.scanCount = event.count;
      /* 后台自动重扫（离线恢复循环）不经过界面的 startScan，相位不会先回到
       * scanning：成功的一轮必须能从 failed 直接回 done，否则无网期间的
       * 失败提示会在网络恢复、设备已在线后一直挂在屏上。 */
      if (this.scanPhase === 'scanning' || this.scanPhase === 'failed') {
        this.scanPhase = 'done';
      }
      /* 扫描开始时协议核心就把上一轮结果清掉了，但「changed」只在有已接入设备变化时
       * 才发：这一轮一台都没扫到时，不重读快照的话页面会留着上一轮的可配对行。 */
      this.refreshSnapshot();
    } else if (event.type === 'scanFailed') {
      this.scanPhase = 'failed';
      this.failCode = event.code;
      /* 无本地 IP 的失败码：原因对用户是明确的（没有打开 Wi-Fi），直接给中文提示，
       * 协议核心的英文消息不上屏。 */
      this.failMsg = event.code === SCAN_ERR_NO_LOCAL_IP ? '当前未打开 Wi-Fi' : event.msg;
      /* 同上：扫描开始时结果已清空，失败这轮也要照实清掉页面上的残留行。 */
      this.refreshSnapshot();
      hilog.error(DOMAIN, TAG, 'scan failed: %{public}d %{public}s', event.code, event.msg);
    } else if (event.type === 'pairFailed') {
      this.pairingUdid = '';
      if (event.code === PAIR_ERR_OWNED_BY_ANOTHER) {
        this.showToast('配对失败：这台设备已接入另一个应用，要在这里接入，先在那边移除它', TOAST_LONG_MS);
      } else {
        this.showToast('配对失败（' + event.code + '）：' + event.msg);
      }
      if (event.udid !== '') {
        this.moveFocus('pair-' + event.udid); /* 「配对」按钮回来了：焦点还给它，可以重试 */
      }
    } else if (event.type === 'removed') {
      if (event.deviceConfirmed) {
        this.showToast('已移除设备，设备已解除配对');
      } else {
        this.showToast('已移除设备；设备没有应答，未能解除配对');
      }
    }
  }

  private startScan(): void {
    this.scanPhase = 'scanning';
    DeviceService.getInstance().startScan();
  }

  aboutToAppear(): void {
    this.listener = (event: AppEvent): void => {
      this.handleEvent(event);
    };
    const service = DeviceService.getInstance();
    service.addListener(this.listener);
    if (!service.isRunning()) {
      /* 服务没有启动（首页打开它时启动失败）：显示原因，下面不再扫描。 */
      this.scanPhase = 'failed';
      this.failCode = service.startResult();
      this.failMsg = '设备管理没有启动';
      this.moveFocus(ID_RESCAN); /* 页面上的按钮仍然可以用遥控器操作，焦点同样先放在「重新扫描」上 */
      return;
    }
    /* 进入页面就开始一轮扫描；这一轮结束前先把已接入的设备列出来。 */
    this.scanPhase = 'scanning';
    this.refreshSnapshot();
    service.startScan();
    this.moveFocus(ID_RESCAN); /* 页面刚打开：焦点先放在「重新扫描」 */
  }

  aboutToDisappear(): void {
    DeviceService.getInstance().removeListener(this.listener);
  }

  @Builder
  SectionTitle(title: string, marginTop: number) {
    Text(title)
      .fontSize(18)
      .fontColor(Color.Grey)
      .width('100%')
      .margin({ top: marginTop })
  }

  @Builder
  Hint(text: string) {
    Text(text)
      .fontSize(16)
      .fontColor(Color.Grey)
      .width('100%')
  }

  @Builder
  DeviceRow(name: string, info: string) {
    Column({ space: 4 }) {
      Text(name)
        .fontSize(20)
        .maxLines(1)
        .textOverflow({ overflow: TextOverflow.Ellipsis })
      Text(info)
        .fontSize(14)
        .fontColor(Color.Grey)
        .maxLines(1)
        .textOverflow({ overflow: TextOverflow.Ellipsis })
    }
    .alignItems(HorizontalAlign.Start)
    .layoutWeight(1)
  }

  @Builder
  PairedRow(device: PairedDeviceView) {
    Row({ space: 16 }) {
      this.DeviceRow(device.displayName, infoLineOf(device))
      Text(stateLabelOf(device.state))
        .fontSize(16)
        .fontColor(stateColorOf(device.state))
      Button('移除')
        .id('remove-' + device.udid)
        .onFocus(() => {
          this.focusedId = 'remove-' + device.udid;
        })
        .fontSize(16)
        .fontColor(COLOR_FAILURE)
        .backgroundColor(COLOR_ROW)
        .stateStyles({
          normal: { .border(NO_BORDER) },
          focused: { .border(REMOVE_FOCUS_BORDER) },
          pressed: { .backgroundColor(COLOR_REMOVE_PRESSED).border(NO_BORDER) }
        })
        .onClick(() => {
          DeviceService.getInstance().removeDevice(device.udid);
        })
    }
    .width('100%')
    .padding({ left: 20, right: 20, top: 14, bottom: 14 })
    .backgroundColor(COLOR_ROW)
    .borderRadius(16)
  }

  @Builder
  DiscoveredRow(device: DiscoveredDevice) {
    Row({ space: 16 }) {
      this.DeviceRow(device.displayName, infoLineOf(device))
      if (this.pairingUdid === device.udid) {
        Text('配对中…')
          .fontSize(16)
          .fontColor(COLOR_CONNECTING)
      } else {
        Button('配对')
          .id('pair-' + device.udid)
          .onFocus(() => {
            this.focusedId = 'pair-' + device.udid;
          })
          .fontSize(16)
          .stateStyles({
            normal: { .border(NO_BORDER) },
            focused: { .border(FOCUS_BORDER) }
          })
          .onClick(() => {
            this.pairingUdid = device.udid;
            DeviceService.getInstance().pairDevice(device.udid);
            this.moveFocus(ID_RESCAN); /* 这个按钮马上换成「配对中…」：焦点先挪到「重新扫描」 */
          })
      }
    }
    .width('100%')
    .padding({ left: 20, right: 20, top: 14, bottom: 14 })
    .backgroundColor(COLOR_ROW)
    .borderRadius(16)
  }

  @Builder
  StatusLine() {
    if (this.scanPhase === 'scanning') {
      Row({ space: 12 }) {
        LoadingProgress().width(24).height(24)
        Text('正在扫描局域网…').fontSize(18)
      }
    } else if (this.scanPhase === 'done') {
      Text('扫描完成，发现 ' + this.scanCount + ' 台可配对的设备').fontSize(18)
    } else if (this.scanPhase === 'failed') {
      /* 设备管理没有启动时没有错误码可显示（0 表示上一次启动成功，或者还没有启动过）。 */
      Text('扫描失败：' + this.failMsg + (this.failCode === 0 ? '' : '（错误码 ' + this.failCode + '）'))
        .fontSize(18)
        .fontColor(COLOR_FAILURE)
    } else {
      Text('').fontSize(18)
    }
  }

  build() {
    /* 整页可滚动：接入的设备多、内容高过一屏时，底部的按钮靠鼠标滚轮或遥控器焦点
     * 滚动出来。不套滚动容器时溢出的按钮会被裁出可视区，拿到焦点也按不动。 */
    Scroll() {
      Column({ space: 16 }) {
        Row() {
          Text('设备互联')
            .fontSize(28)
            .fontWeight(FontWeight.Bold)
            .layoutWeight(1)
          Button('返回')
            .id(ID_BACK)
            .onFocus(() => {
              this.focusedId = ID_BACK;
            })
            .fontSize(16)
            .stateStyles({
              normal: { .border(NO_BORDER) },
              focused: { .border(FOCUS_BORDER) }
            })
            .onClick(() => {
              this.getUIContext().getRouter().back();
            })
        }
        .width('100%')

        this.StatusLine()

        this.SectionTitle('可配对的设备', 8)
        if (this.discovered.length === 0) {
          this.Hint('没有发现可配对的设备。确认设备已开机并与控制中枢在同一个网络，再选择「重新扫描」。')
        }
        ForEach(this.discovered, (device: DiscoveredDevice) => {
          this.DiscoveredRow(device)
        }, (device: DiscoveredDevice) => device.udid)

        this.SectionTitle('已接入设备', 16)
        if (this.paired.length === 0) {
          this.Hint('还没有接入设备。在上面选择一台设备，按「确定」开始配对。')
        }
        /* 已接入列表项的标识带上连接状态：状态一变这一项就重建，在线、离线的文字才会刷新
         * （标识不变时 ForEach 会复用旧的那一项）。重建后焦点由 refreshSnapshot 还原。 */
        ForEach(this.paired, (device: PairedDeviceView) => {
          this.PairedRow(device)
        }, (device: PairedDeviceView) => device.udid + '|' + device.state)

        Row({ space: 16 }) {
          Button('重新扫描')
            .id(ID_RESCAN)
            .onFocus(() => {
              this.focusedId = ID_RESCAN;
            })
            .fontSize(16)
            .stateStyles({
              normal: { .border(NO_BORDER) },
              focused: { .border(FOCUS_BORDER) }
            })
            .onClick(() => {
              this.startScan();
            })
        }
        .width('100%')
        .margin({ top: 8, bottom: 24 })
      }
      .alignItems(HorizontalAlign.Start)
      .width('100%')
      .constraintSize({ minHeight: '100%' })  // 内容不足一屏时仍占满，保持靠顶
      .padding(32)
    }
    .width('100%')
    .height('100%')
    .align(Alignment.Top)  // Scroll 默认把内容居中；不足一屏时要靠顶
    .scrollBar(BarState.Off)
  }
}
