# 设备身份取值（跨项目约定）

控制中枢（控制端）与摄像头（设备端）共用的设备
身份取值约定（摄像头项目请求，2026-12-03）。摄像头第一版的设备身份沿用
官方样例（`applications_sample_iot_connect_samples/wifi/swanlink_iotc/
digital_signage`）的开发取值，只把设备名称与设备类型名称改为「Camera」；
虚拟摄像头取同一组**产品级**取值（产品标识等），序列号与名称用自己的
（联调时与真实摄像头可区分）。本文档为唯一权威来源，变更须双边同步修订。

| 字段 | 真实摄像头 | 虚拟摄像头 | 说明 |
| --- | --- | --- | --- |
| 序列号 sn | `12345678`（样例值） | 运行时配置，默认 `VC-2026-000001` | 设备实例标识；udid 由 mac+sn 派生，两台设备天然不同 |
| 产品标识 prodId | `00414` | `00414`（同） | SDK 要求恰好 5 字符 |
| 设备类型标识 devTypeId | `1414` | `1414`（同） | SDK 要求恰好 4 字符 |
| 厂家标识 manuId | `116` | `116`（同） | 样例值 |
| 厂家名称 manuName | `SwanLink` | `OneConnectVirtual` | 展示字段 |
| 型号 model | `DISP-01` | `HOVCAM-01` | 展示字段 |
| 设备名称 devName | `Camera` | 运行时配置，默认 `虚拟摄像头` | 摄像头项目按其笔记改「Camera」 |
| 设备类型名称 devTypeName | `Camera` | `Camera` | 同上 |
| 配网 PIN | `01234567` | `01234567`（同） | 样例开发值；SDK 契约 8 字符 |
| 协议类型 protType | Wi-Fi 单模 | Wi-Fi 单模 | 第一版两者一致 |

发现应答里的设备名称字段按官方行为为空（见 `
person-passed-event.md` 的两侧实测注记）；名称取值只影响配对展示等场景。
相关契约：`person-passed-event.md`（事件）、`
unpair-command.md`（解除配对命令）。
