# OneConnect 的文档

这个目录放控制端和设备都要遵守的约定。控制中枢一侧和摄像头项目共用这些约定：改其中任何一份，都要两边一起定，
再改这里的正本。

## 设备接入标准

| 文件 | 内容 |
|---|---|
| `device-access-standard.md` | 一台 OpenHarmony 或 Linux 设备怎样接入：必带的补丁、设备身份和能力的登记、每台设备都必须实现的几项、验收流程。发给设备开发者的「OneConnect 设备接入包」按它组装 |

## 约定

约定定义控制端和设备之间传送的报文和通道。设备按约定实现，控制中枢按约定使用，两边的测试都检查这些形状。

| 文件 | 内容 |
|---|---|
| `contracts/device-identity.md` | 设备身份的取值：品类、产品标识、序列号 |
| `contracts/device-capability-model.md` | 设备的能力怎样描述：服务、特征、事件的字段 |
| `contracts/unpair-command.md` | 「解除配对」命令 |
| `contracts/person-passed-event.md` | 「有人经过」事件 |
| `contracts/wake-event.md` | 唤醒上报事件 |
| `contracts/snapshot-image.md` | 取图接口 |
| `contracts/voice-channel.md` | 语音通道：音频的上行和下行 |
| `contracts/live-view.md` | 实时画面：设备提供一路 RTSP 视频 |
