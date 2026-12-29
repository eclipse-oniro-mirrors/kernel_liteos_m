/*
 * 首页上的「已接入设备」：每台已配对的设备一张卡片（名称、类型、连接状态），下面是进入设备管理页的
 * 「设备管理」按钮。卡片横着排，设备多时左右滚动，首页的高度不随设备的数量变化。
 *
 * 首页显示期间，这个组件打开设备管理服务（DeviceService）；首页消失时关闭。
 *
 * 点卡片对设备做控制（查看画面、通话等），要等那些功能迁进来以后再加，现在卡片只显示状态。
 * 这一步卡片和按钮只支持点击；遥控器的焦点处理留到首页整体一起做。
 */

import { hilog } from '@kit.PerformanceAnalysisKit';

import { AppEvent, PairedDeviceView } from './OneConnectNative';
import { DeviceService, DeviceEventListener } from './DeviceService';
import { COLOR_ROW, stateColorOf, stateLabelOf } from './DeviceView';

const DOMAIN: number = 0x0C06;
const TAG: string = 'OneConnectApp';
/* 一张卡片的宽度（vp） */
const CARD_WIDTH: number = 240;

@Component
export struct PairedDeviceCards {
  @State paired: PairedDeviceView[] = [];
  /* 向设备管理服务登记的监听者，注销时要用同一个函数 */
  private listener: DeviceEventListener = (_event: AppEvent): void => {};

  aboutToAppear(): void {
    const context = this.getUIContext().getHostContext();
    if (context === undefined) {
      hilog.error(DOMAIN, TAG, 'device cards: no host context');
      return;
    }
    const service = DeviceService.getInstance();
    this.listener = (event: AppEvent): void => {
      this.handleEvent(event);
    };
    service.addListener(this.listener);
    /* 键值根目录在应用沙箱的 files 下：控制端的身份和已接入设备的记录都保存在它下面。 */
    service.open(context.filesDir + '/oneconnect');
    this.refresh();
  }

  aboutToDisappear(): void {
    const service = DeviceService.getInstance();
    service.removeListener(this.listener);
    service.close();
  }

  private handleEvent(event: AppEvent): void {
    if (event.type === 'changed') {
      this.refresh();
    }
  }

  private refresh(): void {
    this.paired = DeviceService.getInstance().getSnapshot().paired;
  }

  @Builder
  DeviceCard(device: PairedDeviceView) {
    Column({ space: 4 }) {
      Text(device.displayName)
        .fontSize(20)
        .maxLines(1)
        .textOverflow({ overflow: TextOverflow.Ellipsis })
      Text(device.typeLabel)
        .fontSize(14)
        .fontColor(Color.Grey)
        .maxLines(1)
      Text(stateLabelOf(device.state))
        .fontSize(16)
        .fontColor(stateColorOf(device.state))
    }
    .alignItems(HorizontalAlign.Start)
    .width(CARD_WIDTH)
    .padding({ left: 20, right: 20, top: 14, bottom: 14 })
    .backgroundColor(COLOR_ROW)
    .borderRadius(16)
  }

  build() {
    Column({ space: 12 }) {
      Text('已接入设备')
        .fontSize(18)
        .fontColor(Color.Grey)
        .width('100%')
        .textAlign(TextAlign.Center)
      if (this.paired.length === 0) {
        Text('还没有接入设备')
          .fontSize(16)
          .fontColor(Color.Grey)
      } else {
        Scroll() {
          Row({ space: 16 }) {
            /* 卡片的标识带上连接状态：状态一变这张卡片就重建，在线、离线的文字才会刷新。 */
            ForEach(this.paired, (device: PairedDeviceView) => {
              this.DeviceCard(device)
            }, (device: PairedDeviceView) => device.udid + '|' + device.state)
          }
          /* 卡片放得下时整排居中，放不下时这一排比屏幕宽，由外层的 Scroll 左右滚动 */
          .constraintSize({ minWidth: '100%' })
          .justifyContent(FlexAlign.Center)
        }
        .scrollable(ScrollDirection.Horizontal)
        .scrollBar(BarState.Off)
        .width('100%')
        .align(Alignment.Start)
      }
      Button('设备管理')
        .fontSize(16)
        .onClick((): void => {
          this.getUIContext().getRouter().pushUrl({ url: 'pages/OneConnectDevices' });
        })
    }
    .width('100%')
  }
}
