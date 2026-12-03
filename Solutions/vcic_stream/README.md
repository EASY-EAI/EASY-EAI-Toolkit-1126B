# VCIC Stream — 车载摄像头视频流传输

基于 VCIC 车载摄像头视频接口的实时视频传输方案，支持双板协同与单板自测。

## 1. 使用方法

### 1.1 运行场景

支持两种部署方式，按实际硬件选择。

**场景一：两块板子（推荐）** — 摄像头板运行 Server，显示板运行 Client：

```bash
# 摄像头板（192.168.1.20），RK_MPI 模式；无 camera 时加 --file miaobiao.h264
sudo ./vcic_stream_server eth0 192.168.1.20 1920 1080 30 h264

# 显示板（192.168.1.30），自动发现
sudo ./vcic_stream_client auto eth0 192.168.1.30 h264
```

- 两板需在同一网段，或网线直连并配置同网段 IP；交换机需放行 SD 组播，否则改用直连：
  `sudo ./vcic_stream_client 192.168.1.20 eth0 192.168.1.30 h264`。
- 显示板需有可用屏幕与 overlay；Client 启动后自动取流并显示。
- 摄像头板没有 MIPI sensor 时用文件模式：
  `sudo ./vcic_stream_server --file miaobiao.h264 eth0 192.168.1.20 30 h264`。

#### 数据面选择：AVTP 还是 RTP

两端默认走 AVTP（IEEE 1722，二层组播）。用 `--plane rtp` 切到 RTP over UDP
（单播/组播），**两端必须同时切换**，否则收不到数据：

```bash
# 摄像头板：RTP，目的端点默认由客户端请求决定
sudo ./vcic_stream_server eth0 192.168.1.20 1920 1080 30 h264 --plane rtp
# 也可显式指定目的组播组与端口
sudo ./vcic_stream_server eth0 192.168.1.20 1920 1080 30 h264 --plane rtp \
     --rtp-dst 239.255.0.1 --rtp-port 30494

# 显示板：RTP 接收，不填组播组时使用服务端应答中的端点
sudo ./vcic_stream_client auto eth0 192.168.1.30 h264 --plane rtp
sudo ./vcic_stream_client auto eth0 192.168.1.30 h264 --plane rtp --rtp-dst 239.255.0.1
```

| 选项 | 说明 |
|------|------|
| `--plane avtp\|rtp` | 数据面类型，默认 `avtp`；须在取流前选定，两端一致 |
| `--rtp-dst <ip>` | Server：单播目的 IP 或组播组，留空则用客户端请求中的端点；Client：可选组播组，留空则用服务端应答中的端点 |
| `--rtp-port <port>` | Server：目的端口；Client：接收端口；默认 `30494`（`VCIC_RTP_PORT`） |

- `30494` 与 SOME/IP 控制面端口（30490/30491）区分开。
- `payload_type` / `ttl` / `mtu` / `ssrc` 未开放命令行，库按默认值选择
  （H.264=96、H.265=97；组播 TTL 16、单播 64；MTU 1500）。
- AVTP 的 `stream_id` / `multicast_mac` 在 RTP 模式下不参与数据面，无需两端一致。
- RTP 单播时 Client 需能解析本机 IPv4（填 `local_ip` 或依赖 `ifname`）；组播时交换机需放行该组播组。

**场景二：同一块板子（单板自测）** — Server 与 Client 同板运行，适合验证启动、
SOME/IP 控制面和参数 set/get：

```bash
# 终端 1：Server，文件模式无需 camera
sudo ./vcic_stream_server --file miaobiao.h264 eth0 192.168.1.20 30 h264

# 终端 2：Client 直连本机 IP（server_ip 与 local_ip 均用本机 eth0 地址）
sudo ./vcic_stream_client 192.168.1.20 eth0 192.168.1.20 h264
```

- 单板必须有可用屏幕与 overlay，否则 Client 初始化显示失败会直接退出。
- 同板建议使用直连 IP，不依赖 SOME/IP-SD；控制面和参数下发可正常验证。
- AVTP 二层数据能否在本机回环取决于网卡/驱动：若 Client 的 `frames` 始终为 0，
  请改用两块板子，或为两块虚拟网卡做二层互通。

### 1.2 Server 端（摄像头 / 推流端）

支持两种数据源，二选一：

**RK_MPI 模式（默认）** — 从 MIPI sensor 实时采集 + 硬件编码：

```bash
sudo ./vcic_stream_server [ifname] [local_ip] [width] [height] [framerate] [fmt]
# 示例：
sudo ./vcic_stream_server eth0 192.168.1.20 1920 1080 30 h264
```

**文件模式** — 直接读取 H.264/H.265 AnnexB 码流文件（无需 camera）：

```bash
sudo ./vcic_stream_server --file <h264_file> [ifname] [local_ip] [framerate] [fmt]
# 示例：
sudo ./vcic_stream_server --file miaobiao.h264 eth0 192.168.1.20 30 h264
```

采集启动由显示端驱动，Server 端没有终端交互命令：

> 客户端下发 `START_STREAM` 后，服务端收到第一次 feed 回调即自动启动采集；
> 客户端停流后**采集不停止**，管线持续运行，再次 `start` 直接恢复出图。
> （不做空闲停采集的原因：camera 模式下反复拆建 VI/VENC 管线存在卡死问题，
> 拆管线会挂在 `RK_MPI_VENC_GetStream` 的无限等待上；代价是停流期间持续编码。）
> 显示端第一次按下 `start` 到出画面约有 0.3~1 秒延迟（VI 使能会触发 ISP 3A 启动）。
>
> Server 运行中按 `Ctrl+C`（或发送 `SIGTERM`）退出；客户端退出不会结束 Server 进程。

### 1.3 Client 端（接收 / 显示端）

连接方式有两种：`auto`（SOME/IP-SD 自动发现）或直连（指定 `server_ip`）。

```bash
sudo ./vcic_stream_client [server_ip|auto] [ifname] [local_ip] [fmt]
# 自动发现（server_ip 省略或填 auto）：
sudo ./vcic_stream_client auto eth0 192.168.1.30 h264
# 直连（填摄像头 IP）：
sudo ./vcic_stream_client 192.168.1.20 eth0 192.168.1.30 h264
```

- `server_ip` 省略或填 `auto`：通过 SOME/IP-SD 在 `224.224.224.245:30490` 组播发现摄像头，
  `server_port` 由 OfferService 提供（客户端配置里填 0）。摄像头比显示端晚上电时会每秒重试，
  直到发现成功；`Ctrl+C` / `quit` 可中止等待。
- 自动发现时，Offer 中 `0.0.0.0`、广播地址或端口为 0 的 Endpoint 会被忽略并继续查找，
  不会向无效地址发起方法调用。
- `server_ip` 填具体 IP：直连模式，不经过 SD 发现，摄像头未启动时 `start` 直接失败。
- 自动发现要求两端 `service_id` / `instance_id` 一致，且交换机放行 SD 组播；
  组播被 IGMP snooping 拦截时请改用直连模式。
- Server 端 `local_ip` 留空（或填 `0.0.0.0`）时，库会按 `ifname` 解析本机 IPv4 作为
  SD Offer 的 Endpoint；网卡没有 IPv4 时 `VCIC_server_create` 直接失败，不会再通告 `0.0.0.0`。
- AVTP 数据面的 `stream_id` / `multicast_mac` 不参与发现，仍由两端配置保证一致。

Client 启动后自动开始取流，收到画面后自动解码显示。运行中可用终端命令控制启停：

| 命令 | 说明 |
|------|------|
| `start` | 开始取流（向摄像头下发 `START_STREAM`，摄像头随即启动采集） |
| `stop` | 停止取流（屏幕保持最后一帧；摄像头侧采集持续运行，`start` 可直接恢复） |
| `status` | 查看取流/显示统计 |
| `set <id> <hex>` | 下发摄像头参数，如 `set 3 001e8480`（bitrate = 2,000,000 bps） |
| `get <id>` | 查询摄像头参数，如 `get 3`（返回最近一次 SET 的值） |
| `quit` | 退出程序 |

> 当前 Server 端参数回调只打印并缓存收到的参数，**不会实际修改** VI/VENC，
> 用于验证 Client → Server 的参数下发链路；`get` 返回最近一次 SET 的值。

### 1.4 编译

#### 1.4.1 编译前置依赖

Client 端链接 `libdisplay.a` 时需要 libdrm 的开发文件（提供 `libdrm.so` 链接名），先安装：

```bash
sudo apt-get update && sudo apt-get install libdrm-dev -y
```

> 缺少该依赖时，编译会在链接 `vcic_stream_client` 阶段报
> `ld.gold: error: cannot find -ldrm`，以及大量 `undefined reference to 'drmMode...'`。

若安装后仍报 `cannot find -ldrm`，在板端补齐 `libdrm.so`（板端已有 `libdrm.so.2`，直接补软链接）：

```bash
sudo ln -s libdrm.so.2 /home/jango/mnt/usr/lib/aarch64-linux-gnu/libdrm.so
```

#### 1.4.2 编译命令

```bash
cd Solutions/vcic_stream
./build.sh            # 编译
./build.sh clear      # 清理编译产物
```

编译产物输出到 `Release/`，设置 `SYSROOT` 环境变量后自动拷贝到板端 `$SYSROOT/userdata/Solu/vcic_stream/`。

## 2. 前置条件

### 2.1 网络配置

两块板子通过网线连接到同一局域网（同一网段），或直接网线对接。

### 2.2 权限

AVTP 使用裸以太网 socket（Layer 2），需要 root 权限或赋予 capability：

```bash
sudo setcap cap_net_raw+ep ./vcic_stream_server
sudo setcap cap_net_raw+ep ./vcic_stream_client
```

> 走 `--plane rtp` 时数据面是普通 UDP socket，不需要 `cap_net_raw`；
> 但控制面 SOME/IP 与 AVTP 模式仍需 root 或该 capability，故上述命令照旧执行。

### 2.3 RK_MPI (Rockit) 库

两块板子都需要安装 `librockit.so`，提供 `RK_MPI_VI`、`RK_MPI_VENC`、`RK_MPI_VDEC` 等硬件编解码接口：

```bash
ls /usr/lib/librockit.so   # 确认是否已安装
```

> 文件模式下 Server 使用 `--file` 参数时无需 RK_MPI 采集管线和 MIPI sensor。Client 端仍需 RK_MPI 解码库。

### 2.4 ISP 3A 服务（仅 RK_MPI 模式）

RK_MPI 模式依赖 `rkaiq_3A.service` 负责 ISP 3A 算法初始化，运行前需确保服务已启动：

```bash
systemctl start rkaiq_3A.service
```

文件模式跳过此步骤。

### 2.5 MIPI Sensor 设备节点（仅 RK_MPI 模式）

```bash
ls /dev/video*                    # 确认设备节点
v4l2-ctl -d /dev/video23 --list-formats-ext   # 查看支持的分辨率和格式
```

## 3. VCIC 闭源库接口介绍

VCIC（Video Communication Interface for Cameras）是参考 ISO 17215-2 服务发现与控制模型实现的车载摄像头接口通信库，服务定义与序列化为自有约定，以闭源静态库形式提供（`libvcic.a`），头文件为 `vcic.h`。

### 3.1 Server 端 API（摄像头侧）

| 接口 | 说明 |
|------|------|
| `VCIC_server_create(cfg)` | 创建服务实例，配置网络接口、服务 ID、组播 MAC、编解码格式等 |
| `VCIC_server_set_data_plane(h, plane, rtp_cfg)` | 选择数据面：`VCIC_DATA_PLANE_AVTP`（默认）/ `VCIC_DATA_PLANE_RTP`；须在取流前调用，RTP 时 `rtp_cfg` 不能为 NULL |
| `VCIC_server_destroy(h)` | 销毁服务实例，释放资源 |
| `VCIC_server_register_feed(h, pObj, feed_cb)` | 注册视频帧数据源回调，域控请求取流时循环调用获取视频帧 |
| `VCIC_server_send_event(h, eventId, data, len)` | 向已订阅的域控推送事件通知（帧丢失 / 摄像头状态） |

> 注意：`vcic.h` 的服务端 API **没有**“客户端请求启停”的回调。
> START_STREAM / STOP_STREAM 由 `libvcic.a` 内部处理（自动启停取流线程），
> 应用层只能观察到：有客户端取流时 feed 回调被调用、停流后不再调用。
> 本工程用 feed 回调时间戳做心跳驱动首次启动采集；空闲不再自动停采集
> （原因见 1.2 节说明）。

### 3.2 Client 端 API（域控侧）

| 接口 | 说明 |
|------|------|
| `VCIC_client_create(cfg)` | 创建客户端实例，配置网络接口、Server IP、组播 MAC 等 |
| `VCIC_client_set_data_plane(h, plane, rtp_cfg)` | 选择数据面：`VCIC_DATA_PLANE_AVTP`（默认）/ `VCIC_DATA_PLANE_RTP`；须在取流前调用，RTP 时 `rtp_cfg` 不能为 NULL |
| `VCIC_client_destroy(h)` | 销毁客户端实例，释放资源 |
| `VCIC_client_start_stream(h, pObj, frame_cb)` | 向摄像头发送取流请求，成功后通过回调接收视频帧 |
| `VCIC_client_stop_stream(h)` | 停止取流 |
| `VCIC_client_set_param(h, param_id, data, len)` | 设置摄像头参数（分辨率 / 帧率 / 码率 / 翻转 / 编码格式 / 画质） |
| `VCIC_client_get_param(h, param_id, resp, resp_len)` | 查询摄像头参数 |
| `VCIC_client_subscribe_event(h, pObj, eventId, event_cb)` | 订阅事件通知（帧丢失 / 摄像头状态变化） |
| `VCIC_client_unsubscribe_event(h, eventId)` | 取消订阅事件 |

### 3.3 回调函数类型

| 回调类型 | 侧 | 说明 |
|----------|------|------|
| `VCIC_Feed_CB` | Server | 数据源回调，提供视频帧数据（指针 + 长度 + 是否末帧） |
| `VCIC_Frame_CB` | Client | 视频帧回调，接收视频帧（数据 + 长度 + AVTP 时间戳 + 编码格式） |
| `VCIC_Event_CB` | Client | 事件回调，接收事件通知（事件 ID + 数据） |

### 3.4 配置结构体

**VCIC_ServerConfig_t**（摄像头侧）：

| 字段 | 说明 |
|------|------|
| `ifname` | 网络接口，如 `"eth0"` |
| `local_ip` | 本机 IP；空串（或 `"0.0.0.0"`）时按 `ifname` 解析本机 IPv4 作为 SD Offer 的 Endpoint，网卡无 IPv4 时创建失败 |
| `service_id` | 服务 ID，通常 `VCIC_SERVICE_ID`（0x0101） |
| `instance_id` | 实例 ID，通常 `VCIC_INSTANCE_ID`（0x0001） |
| `app_port` | 应用端口，通常 `VCIC_APP_PORT`（30491） |
| `stream_id[8]` | AVTP 数据流 ID |
| `dst_mac[6]` | 组播目标 MAC 地址 |
| `codec` | 编解码格式：`VCIC_CODEC_H264` / `VCIC_CODEC_H265` |

**VCIC_ClientConfig_t**（域控侧）：

| 字段 | 说明 |
|------|------|
| `ifname` | 网络接口 |
| `local_ip` | 本机 IP |
| `service_id` | 服务 ID |
| `instance_id` | 实例 ID |
| `local_port` | 本地端口 |
| `server_ip` | 摄像头 SoC 的 IP；留空（`""`）表示通过 SOME/IP-SD 自动发现 |
| `server_port` | 摄像头 SoC 应用端口；自动发现时填 0，由 OfferService 提供 |
| `stream_id[8]` | 数据流 ID（需与摄像头侧一致；仅 AVTP 使用） |
| `multicast_mac[6]` | 组播 MAC（需与摄像头侧一致；仅 AVTP 使用） |

**VCIC_RtpConfig_t**（`set_data_plane` 的 RTP 参数，两端语义不同）：

| 字段 | Server | Client |
|------|--------|--------|
| `dst_ip` | 单播目的 IP 或组播组；留空用客户端请求中的端点 | 可选组播组；留空用服务端应答中的端点 |
| `dst_port` | 目的端口，0 表示 `VCIC_RTP_PORT` | 未使用 |
| `local_port` | 源端口，0 表示临时端口 | 接收端口，0 表示 `VCIC_RTP_PORT` |
| `payload_type` | 0 表示自动（H.264=96，H.265=97） | 同上 |
| `ttl` | 0 表示默认（组播 16，单播 64） | 同上 |
| `tos` | 服务类型，0 表示默认 | 同上 |
| `mtu` | 0 表示 1500 | 同上 |
| `ssrc` | 0 表示自动生成 | 0 表示采用服务端应答中的 SSRC |

### 3.5 事件与参数 ID

**事件 ID**：

| 宏 | 值 | 说明 |
|------|------|------|
| `VCIC_EVENT_FRAME_LOST` | 0x8001 | 帧丢失事件 |
| `VCIC_EVENT_CAM_STATUS` | 0x8002 | 摄像头状态变化事件 |

**参数 ID**（`VCIC_client_set_param` / `VCIC_client_get_param` 使用）：

| 宏 | 值 | 数据格式 |
|------|------|------|
| `VCIC_PARAM_RESOLUTION` | 0x0001 | `uint16_t width, uint16_t height` |
| `VCIC_PARAM_FRAMERATE` | 0x0002 | `uint8_t fps` |
| `VCIC_PARAM_BITRATE` | 0x0003 | `uint32_t bps` |
| `VCIC_PARAM_FLIP` | 0x0004 | `uint8_t`: 0=none, 1=H, 2=V, 3=HV |
| `VCIC_PARAM_CODEC` | 0x0005 | `uint8_t`: 1=H.264, 2=H.265 |
| `VCIC_PARAM_QUALITY` | 0x0006 | `uint8_t`: 1~10 |
