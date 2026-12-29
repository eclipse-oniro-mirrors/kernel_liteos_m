/*
 * 取图接口：控制中枢的实时画面页经局域网向设备取抓拍图时应答的 HTTP 端点，是取图通道
 * 约定（docs/contracts/snapshot-image.md）在设备侧的参考实现。
 */
#ifndef VC_SNAPSHOT_SERVER_H
#define VC_SNAPSHOT_SERVER_H

/* 取图接口的端口（约定的一部分，不可配置） */
#define VC_SNAPSHOT_PORT 8080

/*
 * 启动取图接口（独立线程）。bindIp 是监听的 IPv4 地址，必须在整个进程生命期内有效。
 * 返回 0 表示线程已启动；监听失败（例如地址被占用）时线程自行结束并在日志里说明，
 * 协议功能不受影响。
 */
int StartSnapshotServer(const char *bindIp);

#endif /* VC_SNAPSHOT_SERVER_H */
