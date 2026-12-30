# 「解除配对」命令定义（跨项目契约）

控制中枢（控制端）与摄像头（设备端）共用的
「解除配对」命令定义。本文档是唯一权威来源：控制端应用按此发命令，设备端按此
实现处理；两侧测试都断言这个形状。变更须双边同步修订。

官方组件没有局域网的「解除配对」报文（本地控制服务的资源表里没有；设备侧
仅有恢复出厂接口 `IotcOhRestore`）。这条命令是两项目的自定义约定（与
`person-passed-event.md` 同族）。

## 1. 物模型归属

按《OpenHarmony 设备统一互联 物模型技术规范》：

- **服务**：`cust.unpair`（自定义设备管理能力服务，`cust.` 前缀按规范第 10 章
  声明差异化能力；服务含义：解除与当前控制端的配对）。
- **特征**：`unpair`（数值，`1` = 执行解除配对；其余值一律拒绝）。数值特征
  风格与官方样例的 `switch`(`{"on":1}`)/`restart`(`{"restart":1}`) 一致。
- 命令为边沿触发、无状态语义：设备回读（GET）恒返回 `{"unpair":0}`
  （无待执行）。

## 2. 线格式（控制端 → 设备方向）

### 2.1 指令通道（customSecData 的载荷约定，所有自定义命令通用）

控制端 `ConnectSession::SendCommand("customSecData", body)` 的线上载荷
（设备 AES-GCM 解密后）为：

```json
{"data": <body 的解析物>, "seq": N}
```

`seq` 由控制端协议核心注入；**`data` 必须是数组**——设备侧 `e2eCtrl`
处理链（`E2eCtrlMsgProcess`）按数组解释，每个元素是一个字符状态：

- 元素含 `data` 键 → **PUT**（写指令）：直达设备应用的 put 回调，其
  `data` 即元素 `data` 的原文；
- 元素不含 `data` 键 → **GET**（读状态）：设备回读后经上报链把状态发给
  会话活跃的控制端。

**注意**：body 根为对象且含 `sid` 字段时，控制端构造器会把 URI 改写成
`/<sid>`、走设备的服务资源处理链——那条链把**整个载荷**再包一层给应用，
应用收不到直形数据（两项目都不要用这个形状）。body 传数组则 URI 保持
`/e2eCtrl`，即上面的正确通道。

### 2.2 解除配对命令的 body

```json
[{"sid": "cust.unpair", "data": {"unpair": 1}}]
```

- `sid` = `cust.unpair`（服务标识，数组元素的必选字段）；
- `data.unpair` = `1`（执行）；`0` 或其他值 = 设备侧拒绝（应答 errcode
  非零、无状态回读上报、不执行恢复）。

**回执（PUT 的官方反馈环）**：PUT 成功后设备立即回读该服务并经上报链向
**会话活跃**的控制端发一条状态变更事件（`onDeviceDataChanged`，载荷为
services 信封包着 `{"sid":"cust.unpair","data":{"unpair":0}}`）。订阅了
事件的应用以这条回执确认命令已被设备受理。命令的应答 errcode 在
`SendCommand` 的提交结果里不可见（上游语义：返回值只表示提交）。

## 3. 设备端接入（摄像头项目）

注册服务（与 `cust.detection` 同一张表）：

```c
static const IotcServiceInfo g_svcInfo[] = {
    {"cust.detection", "cust.detection"},
    {"cust.unpair", "cust.unpair"},
};
/* IotcOhSetOption(IOTC_OH_OPTION_DEVICE_SVC_INFO, g_svcInfo, 2); */
```

put 回调（`IOTC_OH_OPTION_DEVICE_PUT_CHAR_STATE_CALLBACK` 注册的处理器里
按 `svcId == "cust.unpair"` 分支）：

```c
/* 校验 {"unpair":1} 后立即返回 0——errcode 应答与回读上报要先落地；
 * 恢复不能在 put 回调里同步做（会在应答发出前杀掉进程）。 */
if (parse_unpair_value(data, len) == 1) {
    schedule_deferred(unpair_restore);   /* 延迟约 1 秒执行 */
    return 0;
}
return -1;  /* 非法值：拒绝 */
```

延迟线程里调官方公开 API 恢复并重启：

```c
static void unpair_restore(void)
{
    int32_t ret = IotcOhRestore();   /* 清配对数据（见下「补丁前提」） */
    log("unpair restore ret %d", ret);
    /* 默认不重启（2026-12-08 双边拍板，见第 6 节）：凭据已清、Wi-Fi 保持关联，
     * 立刻可以重新配对。需要旧行为时经设备侧 FIFO 写 unpairmode reboot。 */
}
```

**GET 回调**必须应答 `cust.unpair`（回读恒 `{"unpair":0}`）：PUT 处理链
成功后会回读全部被写的服务，任何一个服务不应答，整条 PUT 链以错误收场
（应答 errcode 非零、回执不发）。

**补丁前提（两枚，与 0040/0090/0100/0110 同批携带）**：上游 `IotcOhRestore`
的恢复事件**只对 BLE/SLE_ONLY 组合清配对凭据，Wi-Fi 单模不清**——凭据
存活则设备并不回未配对。两枚补丁（`device/linux/virtual_camera/patches/`，可直接复用）：

- `0120-restore-clears-auth-info-unconditionally.patch`：恢复事件无条件清
  auth info（DEVICE_ID 键同时是绑定标志与本地控应答的门，清掉即回未配对）。
- `0130-auth-info-saved-clears-stale-revoke-flag.patch`：新凭据写入成功时
  清遗留 revoke 标志。否则恢复后重新配对，设备绑定状态读出 REVOKE 而非
  BIND，本地控 5686 永不再监听，重配的会话重建必死。

恢复后的设备状态：凭据四键（DEVICE_ID/AUTHCODE_ID/AUTHCODE/UID_HASH）已清
→ 未绑定 → 重新 PIN 配对即恢复（新凭据写入 → 本地控起监听）。本地控 5686 的
监听在默认（不重启）路径下不会立即消失——SDK 的停止钩子只在网络断开时触发，
它会监听到下一次断网/重启为止（残留窗口，语义见第 6 节：无功能影响，但以
「5686 在监听」为配对判据的设备侧组件须另行维护配对状态）。

## 4. 控制端流程

```cpp
/* 移除设备的三步（顺序勿倒：先命令，后收本侧）。 */
session->SendCommand("customSecData", R"([{"sid":"cust.unpair","data":{"unpair":1}}])");
/*   受理回执：订阅的观察者会收到 onDeviceDataChanged（cust.unpair 状态
 *   上报）；提交层返回值只表示提交，不代表执行。 */
session->UnsubscribeEvent();   /* 退订并停事件监听（语义：不再关心该设备） */
session->Release();            /* 删控制中枢侧设备记录（会话结构+设备缓存+kv 会话实体） */
```

真机部署（控制中枢与摄像头异机）按上述顺序即可；同机联调注意 5683 遮挡
（重配对前必须已退订，见 `controller/core/docs/api.md` 能力三）。

应用侧指令回执的更强通道（如直接暴露设备 errcode）决定「留到应用一侧再定」：官方反馈环（状态上报）已是可用通道，需要时再议公开形状。

## 5. 参考实现与测试基准

- 虚拟摄像头（本组件 `device/linux/virtual_camera/`）：`cust.unpair` 服务的参考实现
  （put 校验 + 延迟 `IotcOhRestore` + 以进程退出模拟重启——对应 `unpairmode
  reboot` 路径；默认不重启路径的参考化待下次动它时对齐）。
- 控制端 e2e：`controller/core/tests/public/unpair_e2e_test.cpp` 三场景
  （命令链路与回执、重启后可发现可重配、非法特征值被拒）。
- 两侧联调冒烟：配对建会话后发解除配对 → 设备回未配对（默认不重启，Wi-Fi
  不断）→ 立刻重新配对成功（2026-12-07 实测：压着残留的 5686 直接写新凭据，
  SPEKE 60 ms 完成，无需任何链路修复）。

## 6. 重启与否（2026-12-08 双边拍板）

默认改为**不重启**：`IotcOhRestore` 后设备不 reboot，凭据已清、Wi-Fi 保持
关联，重新配对可以立即进行。旧行为（重启）经设备侧 FIFO 写 `unpairmode
reboot` 显式恢复，留作退路。两个项目的用户于 2026-12-08 共同拍板（历史默认
「必须重启」是最保守选择；不重启顺带避开电脑热点台上「冷启必楔链路」的
老毛病，且重配从 ~30 秒变成即时）。

不重启的代价（已知且已评估）：SDK 关闭本地控 5686 监听的钩子只在网络断开
时触发，解绑后 5686 会监听到下一次断网/重启为止（残留窗口）。实测无功能
影响——凭据已清，陌生控制端在凭据核对处被拒；正经重配不受影响（见上）。
设备侧若有以「5686 在监听」为配对判据的组件（如保活看门狗），须另行维护
配对状态：摄像头项目 S88 看门狗以 MAIN_RESTORE / DEV_AUTH_INFO_SAVED 事件
旗标解决（2026-12-08，其单内记录）。
