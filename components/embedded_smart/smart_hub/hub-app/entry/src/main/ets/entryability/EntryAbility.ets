import { AbilityConstant, UIAbility, Want, wantAgent } from '@kit.AbilityKit';
import { window } from '@kit.ArkUI';
import { hilog } from '@kit.PerformanceAnalysisKit';
import { BusinessError } from '@kit.BasicServicesKit';
import { backgroundTaskManager } from '@kit.BackgroundTasksKit';
import { AgentHub } from '../agent/AgentHub';

const TAG = 'HubEntry';
const DOMAIN = 0x1201;
const BUNDLE_NAME = 'com.aihome.hub';
const ABILITY_NAME = 'EntryAbility';

/**
 * 应用的入口，同时是设备的桌面。
 *
 * 声明为桌面后，系统开机就会启动它，并在它退到后台时把它重新拉到前台，
 * Agent 因此可以长期运行。这个做法与 TVAgent 相同，需要设备带有屏幕。
 * 状态页（pages/Index）显示 Agent 状态，也可以直接输入一句话与 Agent 对话。
 */
export default class EntryAbility extends UIAbility {
  private keepAliveMode: number = -1;

  onCreate(want: Want, launchParam: AbilityConstant.LaunchParam): void {
    hilog.info(DOMAIN, TAG, 'onCreate');
    AgentHub.getInstance().start(this.context.resourceManager, this.context.filesDir);
    this.keepAlive().catch((e: Error): void => {
      hilog.warn(DOMAIN, TAG, `申请后台长时任务出错：${e.message}`);
    });
  }

  /**
   * 申请后台长时任务，作为桌面身份之外的第二重保障。
   * 系统只接受与设备形态相符的类型，这里按相关程度依次尝试，任何一个被接受即可。
   */
  private static readonly KEEP_ALIVE_MODES: backgroundTaskManager.BackgroundMode[] = [
    backgroundTaskManager.BackgroundMode.TASK_KEEPING,
    backgroundTaskManager.BackgroundMode.MULTI_DEVICE_CONNECTION,
    backgroundTaskManager.BackgroundMode.DATA_TRANSFER,
    backgroundTaskManager.BackgroundMode.BLUETOOTH_INTERACTION,
    backgroundTaskManager.BackgroundMode.AUDIO_PLAYBACK,
    backgroundTaskManager.BackgroundMode.VOIP
  ];

  private async keepAlive(): Promise<void> {
    if (this.keepAliveMode >= 0) {
      return;
    }
    const info: wantAgent.WantAgentInfo = {
      wants: [{ bundleName: BUNDLE_NAME, abilityName: ABILITY_NAME }],
      actionType: wantAgent.OperationType.START_ABILITY,
      requestCode: 0,
      wantAgentFlags: [wantAgent.WantAgentFlags.UPDATE_PRESENT_FLAG]
    };
    const agent = await wantAgent.getWantAgent(info);
    for (const mode of EntryAbility.KEEP_ALIVE_MODES) {
      try {
        await backgroundTaskManager.startBackgroundRunning(this.context, mode, agent);
        this.keepAliveMode = mode;
        hilog.info(DOMAIN, TAG, `已获得后台长时任务，类型 ${mode}`);
        return;
      } catch (e) {
        hilog.warn(DOMAIN, TAG, `后台任务类型 ${mode} 被拒绝：${(e as Error).message}`);
      }
    }
    hilog.warn(DOMAIN, TAG, '所有后台任务类型都被拒绝，仅依靠桌面身份保持运行');
  }

  onWindowStageCreate(windowStage: window.WindowStage): void {
    windowStage.loadContent('pages/Index', (err: BusinessError): void => {
      if (err.code !== 0) {
        hilog.error(DOMAIN, TAG, `页面加载失败：${err.code}`);
      }
    });
  }

  onDestroy(): void {
    AgentHub.getInstance().stop();
    hilog.info(DOMAIN, TAG, 'onDestroy');
  }
}
