"""lan_relay.py 与 vc_bridge.py 之间的约定：端口与帧头。

两个脚本分别跑在 Windows 与 WSL 上，但都从本目录启动（上板联调与 relay_rehearsal.sh
都是按路径调用），所以共用这一份定义——帧格式只在这里改一次。
"""

import struct

DISCOVERY_PORT = 5683  # 发现（组播）与配对（单播）
CONTROL_PORT = 5686   # 本地控制的发现（组播）、会话与指令
REPORT_PORT = 5683    # 控制端（控制中枢）监听设备上报的端口；它对上报的确认也从这里发出
SNAPSHOT_PORT = 8080  # 取图通道（TCP）：控制中枢向设备取抓拍图的端口，约定见 docs/contracts/snapshot-image.md
SNAPSHOT_LINK_PORT = 15680  # 取图通道在中转与桥之间的那一跳所用的端口（见 tcp_forward.py）

# 往设备去的报文（U）和设备的应答（D）：类型 + 设备端口 + 控制中枢侧源端口 + 控制中枢侧源地址；
# 设备主动发出的上报（E）：类型 + 设备侧的源端口
HEADER = struct.Struct("<cHH4s")
REPORT_HEADER = struct.Struct("<cH")
