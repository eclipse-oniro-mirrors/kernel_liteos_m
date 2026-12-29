import { http } from '@kit.NetworkKit';
import { hilog } from '@kit.PerformanceAnalysisKit';
import { AgentHub } from '../agent/AgentHub';
import { GATEWAY_PORT } from '../agent/AgentGateway';
import { PairedDeviceCards } from '../oneconnect/PairedDeviceCards';

const TAG = 'HubPage';
const DOMAIN = 0x1201;
const GATEWAY_URL = `http://127.0.0.1:${GATEWAY_PORT}`;

/** POST /message 的请求体 */
interface MessageBody {
  text: string;
}

/** POST /message 的响应体 */
interface ReplyBody {
  ok: boolean;
  reply: string;
  error?: string;
}

/** 状态页：显示 Agent 状态，并可以直接输入一句话与 Agent 对话，用于验证安装是否成功 */
@Entry
@Component
struct Index {
  @State state: string = 'idle';
  @State detail: string = '';
  @State question: string = '你好';
  @State answer: string = '';
  @State waiting: boolean = false;
  private timer: number = -1;

  aboutToAppear(): void {
    this.refreshState();
    this.timer = setInterval((): void => {
      this.refreshState();
    }, 1000);
  }

  aboutToDisappear(): void {
    clearInterval(this.timer);
  }

  private refreshState(): void {
    const hub = AgentHub.getInstance();
    this.state = hub.getState();
    this.detail = hub.getDetail();
  }

  private send(): void {
    if (this.waiting) {
      return;
    }
    this.waiting = true;
    this.answer = '思考中…';
    const header: Record<string, string> = { 'content-type': 'application/json' };
    const body: MessageBody = { text: this.question };
    const options: http.HttpRequestOptions = {
      method: http.RequestMethod.POST,
      header: header,
      extraData: JSON.stringify(body),
      expectDataType: http.HttpDataType.STRING,
      connectTimeout: 3000,
      readTimeout: 300000
    };
    const client = http.createHttp();
    client.request(`${GATEWAY_URL}/message`, options)
      .then((response: http.HttpResponse): void => {
        const reply = JSON.parse(response.result as string) as ReplyBody;
        this.answer = reply.ok ? reply.reply : `请求失败：${reply.error ?? '未知原因'}`;
        client.destroy();
        this.waiting = false;
      })
      .catch((e: Error): void => {
        hilog.error(DOMAIN, TAG, `对话请求失败：${e.message}`);
        this.answer = `请求失败：${e.message}`;
        client.destroy();
        this.waiting = false;
      });
  }

  build() {
    Column({ space: 16 }) {
      Text('家庭智能中枢').fontSize(28).fontWeight(FontWeight.Bold)
      Text(`Agent 状态：${this.state}`).fontSize(18)
      if (this.detail.length > 0) {
        Text(this.detail).fontColor(Color.Grey)
      }
      TextInput({ text: this.question, placeholder: '输入要问 Agent 的话' })
        .onChange((value: string): void => {
          this.question = value;
        })
      Button('发送').enabled(!this.waiting)
        .onClick((): void => {
          this.send();
        })
      if (this.answer.length > 0) {
        Text(this.answer).copyOption(CopyOptions.LocalDevice)
      }
      /* 已接入的 OneConnect 设备，每台一张卡片；进入设备管理页的按钮也在这个组件里 */
      PairedDeviceCards()
    }
    .width('100%')
    .height('100%')
    .padding(32)
    .alignItems(HorizontalAlign.Center)
  }
}
