#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <poll.h>
#include <vector>
#include <time.h>
#include <semaphore.h>
#include <pthread.h>
#include <atomic>

#include "log_manager_pro.h"
#include "vcic.h"
#include "rkDecoder.h"
#include "display.h"          /* display_overlay_init, display_overlay_commit, display_overlay_uninit */

/* ======================== 日志句柄 ======================== */
static log_mgr_t    g_logMgr   = LOG_MGR_INVALID;
static log_handle_t h_client   = LOG_HANDLE_INVALID;
static log_handle_t h_dec      = LOG_HANDLE_INVALID;
static log_handle_t h_display  = LOG_HANDLE_INVALID;

/* ======================== 全局状态 ======================== */
static volatile sig_atomic_t g_running = 1;
/* 是否已进入关闭流程（用于二次 Ctrl+C 强制退出） */
static volatile sig_atomic_t g_shuttingDown = 0;

/* AVTP / VCIC 配置（必须与 Server 一致） */
static const uint8_t STREAM_ID[8] = {0x00, 0x1B, 0x21, 0xFF, 0xFE, 0x00, 0x00, 0x01};
static const uint8_t MCAST_MAC[6] = {0x91, 0xE0, 0xF0, 0x00, 0x0E, 0x80};

/* 服务端 IP：空串表示通过 SOME/IP-SD 自动发现 */
static char g_serverIp[16] = "";

/* 数据面：默认 AVTP，可用 --plane rtp 切换；RTP 参数留 0 由库取默认值 */
static VCIC_DataPlane_t g_plane     = VCIC_DATA_PLANE_AVTP;
static char             g_rtpDstIp[16] = "";
static uint16_t         g_rtpPort      = 0;

/* 帧重组缓冲区 */
static std::vector<uint8_t> g_reassemblyBuf;
static pthread_mutex_t g_reassemblyMutex = PTHREAD_MUTEX_INITIALIZER;

/* RkDecoder 解码器 */
static RkDecoder *g_pDecoder = NULL;

/* VCIC Client 实例 */
static VCIC_Client *g_vcicClient = NULL;

/* 当前是否在取流（终端命令线程与主线程共享） */
static std::atomic<int> g_streamActive(0);

/* 取流启停控制锁：自动发现模式下主线程与终端线程可能同时调用 start */
static pthread_mutex_t g_ctrlMutex = PTHREAD_MUTEX_INITIALIZER;

/* 统计计数 */
static uint32_t g_frag_cnt  = 0;
static uint32_t g_byte_cnt  = 0;
static uint32_t g_frame_cnt = 0;
static uint32_t g_disp_cnt  = 0;

/* ======================== 信号处理 ======================== */
/* 第一次信号 → 优雅关闭（设置 g_running=0）
 * 第二次信号 → 强制退出（说明清理阶段卡死，直接 _exit） */
static void on_signal(int sig)
{
    (void)sig;
    if (g_shuttingDown) {
        /* 已经在关闭流程中，再次收到信号 → 强制退出 */
        _exit(128 + sig);
    }
    g_shuttingDown = 1;
    g_running = 0;
}

/* ======================== 解码回调 → zero-copy 屏幕显示 ======================== */
/* 直接把解码输出的 NV12 DMA-BUF 提交到 overlay 图层（支持 NV12 缩放），
 * 回调返回后解码器即可复用该缓冲。 */
static void onDecoded(int dmabuf_fd, int width, int height,
                      int hor_stride, int ver_stride, void *userData)
{
    (void)userData;
    (void)ver_stride;

    if (dmabuf_fd < 0 || width <= 0 || height <= 0) {
        return;
    }

    int ret = display_overlay_commit(dmabuf_fd, width, height,
                                     DISPLAY_FMT_NV12, hor_stride);
    if (ret != 0) {
        if ((g_disp_cnt % 300) == 0) {
            PRINT_ERROR(h_display, "display_overlay_commit failed ret=%d (%dx%d fd=%d pitch=%d)\n",
                        ret, width, height, dmabuf_fd, hor_stride);
        }
        return;
    }

    g_disp_cnt++;
    PRINT_DEBUG(h_dec, "onDecoded: frame=%u %dx%d fd=%d\n",
               g_disp_cnt, width, height, dmabuf_fd);
    if ((g_disp_cnt % 300) == 1) {
        PRINT_INFO(h_client, "[client]: displayed frame %u (%dx%d fd=%d)\n",
                   g_disp_cnt, width, height, dmabuf_fd);
    }
}

/* ======================== VCIC 帧回调 → 重组 → 解码 ======================== */
static int32_t on_vcic_frame(void *pObj, const uint8_t *data, uint32_t len,
                              uint32_t avtp_ts, uint8_t isLastFrag, uint8_t codec)
{
    (void)pObj;
    (void)avtp_ts;
    (void)codec;

    g_frag_cnt++;
    g_byte_cnt += len;

    pthread_mutex_lock(&g_reassemblyMutex);

    /* 追加分片到重组缓冲区 */
    if (data && len > 0) {
        g_reassemblyBuf.insert(g_reassemblyBuf.end(), data, data + len);
    }

    /* 收到最后一帧分片 → 重组完成，推送解码 */
    if (isLastFrag) {
        g_frame_cnt++;

        if (g_pDecoder && g_pDecoder->isRunning() && !g_reassemblyBuf.empty()) {
            g_pDecoder->pushData(g_reassemblyBuf.data(),
                                 (uint32_t)g_reassemblyBuf.size());
        }

        g_reassemblyBuf.clear();
    }

    pthread_mutex_unlock(&g_reassemblyMutex);

    /* 每 30 个分片打印一次统计 */
    if ((g_frag_cnt % 30) == 1) {
        PRINT_DEBUG(h_client, "on_vcic_frame: frag#%u len=%u ts=0x%08x last=%u | "
               "frames=%u bytes=%u displayed=%u\n",
               g_frag_cnt, len, avtp_ts, isLastFrag,
               g_frame_cnt, g_byte_cnt, g_disp_cnt);
    }

    return 0;
}

/* ======================== VCIC 事件回调 ======================== */
static int32_t on_cam_status(void *pObj, uint16_t eventId,
                             const uint8_t *data, uint32_t len)
{
    (void)pObj;
    if (len >= 2) {
        PRINT_DEBUG(h_client, "[client]: event CAM_STATUS(0x%04x) len=%u streaming=%u status=0x%02x\n",
                    eventId, len, data[0], data[1]);
    } else {
        PRINT_DEBUG(h_client, "[client]: event CAM_STATUS(0x%04x) len=%u\n", eventId, len);
    }
    return 0;
}

static int32_t on_frame_lost(void *pObj, uint16_t eventId,
                             const uint8_t *data, uint32_t len)
{
    (void)pObj;
    if (data && len > 0) {
        char hexbuf[64] = {0};
        int pos = 0;
        for (uint32_t i = 0; i < len && i < 16; i++) {
            pos += snprintf(hexbuf + pos, sizeof(hexbuf) - pos, " %02x", data[i]);
        }
        PRINT_ERROR(h_client, "[client]: event FRAME_LOST(0x%04x) len=%u raw:%s\n", eventId, len, hexbuf);
    } else {
        PRINT_ERROR(h_client, "[client]: event FRAME_LOST(0x%04x) len=%u\n", eventId, len);
    }

    /* 丢帧时清空重组缓冲区，避免残留数据导致解码错误 */
    pthread_mutex_lock(&g_reassemblyMutex);
    g_reassemblyBuf.clear();
    pthread_mutex_unlock(&g_reassemblyMutex);

    return 0;
}

/* ======================== 取流启停（显示端控制） ======================== */

/* 启动取流：清掉上次残留的分片后向摄像头发送 START_STREAM。
 * 返回 0=成功, -1=失败 */
static int client_start_stream(void)
{
    if (!g_vcicClient) {
        return -1;
    }

    pthread_mutex_lock(&g_ctrlMutex);

    pthread_mutex_lock(&g_reassemblyMutex);
    g_reassemblyBuf.clear();
    pthread_mutex_unlock(&g_reassemblyMutex);

    if (VCIC_client_start_stream(g_vcicClient, NULL, on_vcic_frame) != 0) {
        PRINT_ERROR(h_client, "[client]: VCIC_client_start_stream failed\n");
        pthread_mutex_unlock(&g_ctrlMutex);
        return -1;
    }

    pthread_mutex_unlock(&g_ctrlMutex);

    g_streamActive = 1;
    PRINT_INFO(h_client, "[client]: stream started\n");
    return 0;
}

/* 启动取流（自动发现模式容忍服务端晚于客户端上电）：
 *   - 直连模式：一次失败即返回 -1，保持原行为
 *   - 自动发现模式：start_stream 内部最多等 3s 发现，失败后每秒重试，
 *     直到成功或 g_running 被 Ctrl+C / quit 清掉 */
static int client_start_stream_wait(void)
{
    int announced = 0;

    while (g_running) {
        if (client_start_stream() == 0) {
            return 0;
        }

        if (g_serverIp[0] != '\0') {
            return -1;
        }

        if (!announced) {
            fprintf(stderr, "[client]: server not discovered yet, waiting for SD OfferService...\n");
            PRINT_INFO(h_client, "[client]: waiting for VCIC server via SOME/IP-SD...\n");
            announced = 1;
        }

        poll(NULL, 0, 1000);
    }

    return -1;
}

/* 停止取流：摄像头最多再过 2s 空闲超时后关闭采集。
 * 屏幕上保持最后一帧，不主动清图层 */
static void client_stop_stream(void)
{
    if (!g_vcicClient || !g_streamActive.load()) {
        return;
    }

    pthread_mutex_lock(&g_ctrlMutex);
    VCIC_client_stop_stream(g_vcicClient);
    pthread_mutex_unlock(&g_ctrlMutex);
    g_streamActive = 0;

    pthread_mutex_lock(&g_reassemblyMutex);
    g_reassemblyBuf.clear();
    pthread_mutex_unlock(&g_reassemblyMutex);

    PRINT_INFO(h_client, "[client]: stream stopped (last frame kept)\n");
}

/* ======================== 参数命令辅助 ======================== */
static const char *vcic_ret_str(int32_t ret)
{
    switch (ret) {
    case 0:                    return "OK";
    case VCIC_ERR_PARAM_ID:    return "unsupported param id";
    case VCIC_ERR_PARAM_LEN:   return "invalid param length";
    case VCIC_ERR_PARAM_VALUE: return "invalid param value";
    case VCIC_ERR_STATE:       return "state not allowed";
    case VCIC_ERR_INTERNAL:    return "internal error / no param callback";
    case VCIC_ERR_TRANSPORT:   return "transport error / timeout";
    default:                   return "unknown error";
    }
}

static int parse_hex_payload(const char *s, uint8_t *out, uint32_t maxLen,
                             uint32_t *outLen)
{
    size_t n = strlen(s);
    if (n == 0 || (n % 2) != 0 || (n / 2) > maxLen) {
        return -1;
    }
    for (size_t i = 0; i < n / 2; i++) {
        unsigned int v = 0;
        if (sscanf(s + i * 2, "%2x", &v) != 1) {
            return -1;
        }
        out[i] = (uint8_t)v;
    }
    *outLen = (uint32_t)(n / 2);
    return 0;
}

static void print_param_resp(const char *tag, uint16_t id, int32_t ret,
                             const uint8_t *data, uint32_t len)
{
    if (ret != 0) {
        len = 0;
    }
    printf("[client]: %s id=0x%04x ret=%d (%s) len=%u data=",
           tag, id, ret, vcic_ret_str(ret), len);
    for (uint32_t i = 0; i < len; i++) {
        printf("%02x", data[i]);
    }
    printf("\n");
}

/* ======================== 终端命令线程 ======================== */
static void *terminal_thread(void *para)
{
    (void)para;
    char cmd[64];
    struct pollfd pfd;
    pfd.fd = STDIN_FILENO;
    pfd.events = POLLIN;

    printf("\n命令: start | stop | status | set <id> <hex> | get <id> | quit\n> ");
    fflush(stdout);

    while (g_running) {
        int ret = poll(&pfd, 1, 1000);
        if (ret <= 0) {
            continue;
        }

        if (fgets(cmd, sizeof(cmd), stdin) == NULL) break;

        cmd[strcspn(cmd, "\r\n")] = '\0';

        if (strcmp(cmd, "start") == 0) {
            client_start_stream();
        } else if (strcmp(cmd, "stop") == 0) {
            client_stop_stream();
        } else if (strcmp(cmd, "status") == 0) {
            printf("[client]: streaming=%d frags=%u frames=%u bytes=%u displayed=%u\n",
                   g_streamActive.load(), g_frag_cnt, g_frame_cnt, g_byte_cnt, g_disp_cnt);
        } else if (strcmp(cmd, "set") == 0 || strncmp(cmd, "set ", 4) == 0) {
            unsigned int id = 0;
            char hex[33] = {0};
            uint8_t buf[16];
            uint32_t len = 0;

            if (!g_vcicClient) {
                printf("[client]: VCIC client not ready\n");
            } else if (sscanf(cmd, "set %x %32s", &id, hex) != 2) {
                printf("用法: set <param_id_hex> <value_hex>  例: set 3 001e8480\n");
            } else if (parse_hex_payload(hex, buf, sizeof(buf), &len) != 0) {
                printf("参数值需为偶数长度十六进制，最多 %u 字节\n",
                       (unsigned)sizeof(buf));
            } else {
                int32_t ret = VCIC_client_set_param(g_vcicClient, (uint16_t)id,
                                                    buf, len);
                printf("[client]: SET id=0x%04x len=%u ret=%d (%s)\n",
                       id, len, ret, vcic_ret_str(ret));
                PRINT_INFO(h_client, "[client]: SET param id=0x%04x len=%u ret=%d\n",
                           id, len, ret);
            }
        } else if (strcmp(cmd, "get") == 0 || strncmp(cmd, "get ", 4) == 0) {
            unsigned int id = 0;
            uint8_t resp[VCIC_PARAM_RESP_MAX_LEN];
            uint32_t respLen = sizeof(resp);

            if (!g_vcicClient) {
                printf("[client]: VCIC client not ready\n");
            } else if (sscanf(cmd, "get %x", &id) != 1) {
                printf("用法: get <param_id_hex>  例: get 3\n");
            } else {
                int32_t ret = VCIC_client_get_param(g_vcicClient, (uint16_t)id,
                                                    resp, &respLen);
                print_param_resp("GET", (uint16_t)id, ret, resp, respLen);
                PRINT_INFO(h_client, "[client]: GET param id=0x%04x ret=%d len=%u\n",
                           id, ret, respLen);
            }
        } else if (strcmp(cmd, "quit") == 0 || strcmp(cmd, "q") == 0) {
            g_running = 0;
            break;
        } else if (cmd[0] != '\0') {
            printf("未知命令: %s\n", cmd);
            printf("可用命令: start | stop | status | set <id> <hex> | get <id> | quit\n");
        }

        printf("> ");
        fflush(stdout);
    }

    return NULL;
}

/* ======================== 选项解析 ======================== */
/* 从 argv 中取出 --plane / --rtp-dst / --rtp-port，其余参数原位压缩，
 * 位置参数解析逻辑保持不变。返回压缩后的参数个数。 */
static int parse_plane_options(int argc, char *argv[])
{
    int out = 1;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--plane") == 0 && i + 1 < argc) {
            g_plane = (strcmp(argv[++i], "rtp") == 0)
                          ? VCIC_DATA_PLANE_RTP : VCIC_DATA_PLANE_AVTP;
        } else if (strcmp(argv[i], "--rtp-dst") == 0 && i + 1 < argc) {
            strncpy(g_rtpDstIp, argv[++i], sizeof(g_rtpDstIp) - 1);
        } else if (strcmp(argv[i], "--rtp-port") == 0 && i + 1 < argc) {
            g_rtpPort = (uint16_t)atoi(argv[++i]);
        } else {
            argv[out++] = argv[i];
        }
    }

    return out;
}

/* ======================== main ======================== */
int main(int argc, char *argv[])
{
    const char *server_ip = "";   /* 空串 = SOME/IP-SD 自动发现 */
    const char *ifname    = "eth0";
    const char *local_ip  = "";
    const char *fmt       = "h264";
    pthread_t  termTid    = 0;

    argc = parse_plane_options(argc, argv);

    printf("Usage: %s [server_ip|auto] [ifname] [local_ip] [fmt]\n", argv[0]);
    printf("  server_ip : VCIC server address; omit or 'auto' = SOME/IP-SD discovery\n");
    printf("  ifname    : network interface (default eth0)\n");
    printf("  local_ip  : optional local bind IP (default any)\n");
    printf("  fmt       : h264|h265 (default h264, must match server)\n");
    printf("  --plane   : avtp|rtp (default avtp)\n");
    printf("  --rtp-dst : optional RTP multicast group (default: from server response)\n");
    printf("  --rtp-port: RTP recv port (default: %d)\n", VCIC_RTP_PORT);

    if (argc >= 2 && strcmp(argv[1], "auto") != 0) server_ip = argv[1];
    if (argc >= 3) ifname = argv[2];
    if (argc >= 4) local_ip = argv[3];
    if (argc >= 5) fmt = argv[4];

    strncpy(g_serverIp, server_ip, sizeof(g_serverIp) - 1);

    /* 确保 stdout/stderr 无缓冲，便于调试 */
    setvbuf(stdout, NULL, _IONBF, 0);
    setvbuf(stderr, NULL, _IONBF, 0);

    /* 初始化日志系统 */
    g_logMgr = log_manager_init("/userdata/logs/vcic_stream_client.ini");
    h_client  = log_register(g_logMgr, "client");
    h_dec     = log_register(g_logMgr, "dec");
    h_display = log_register(g_logMgr, "display");

    PRINT_INFO(h_client, "[client]: libvcic API version 0x%08x\n", VCIC_get_api_version());
    fprintf(stderr, "[client]: libvcic API version 0x%08x\n", VCIC_get_api_version());

    /* 使用 sigaction 替代 signal，不设 SA_RESTART 以确保中断系统调用 */
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = on_signal;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;  /* 不设 SA_RESTART，让 poll/sleep 被信号中断 */
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);

    /* 屏蔽 SIGINT/SIGTERM，使后续子线程继承屏蔽，
     * 信号只投递到主线程 */
    sigset_t blockMask;
    sigemptyset(&blockMask);
    sigaddset(&blockMask, SIGINT);
    sigaddset(&blockMask, SIGTERM);
    pthread_sigmask(SIG_BLOCK, &blockMask, NULL);

    /* ---------------- 初始化屏幕显示（overlay 图层，支持 zero-copy NV12） ---------------- */
    fprintf(stderr, "[client]: initializing display...\n");
    PRINT_INFO(h_client, "[client]: initializing display...\n");

    if (0 != display_overlay_init()) {
        fprintf(stderr, "[client]: display_overlay_init failed\n");
        PRINT_ERROR(h_client, "[client]: display_overlay_init failed\n");
        return -1;
    }
    fprintf(stderr, "[client]: display initialized\n");

    /* ---------------- 初始化 RkDecoder 解码器 ---------------- */
    fprintf(stderr, "[client]: initializing RK_MPI decoder (%s)...\n", fmt);
    PRINT_INFO(h_client, "[client]: initializing RK_MPI decoder (%s)...\n", fmt);
    g_pDecoder = new RkDecoder(fmt);
    g_pDecoder->setDecodedCallback(onDecoded, NULL);
    if (g_pDecoder->start() != 0) {
        fprintf(stderr, "[client]: RkDecoder start failed\n");
        PRINT_ERROR(h_client, "[client]: RkDecoder start failed\n");
        delete g_pDecoder;
        g_pDecoder = NULL;
        display_overlay_uninit();
        return -1;
    }
    fprintf(stderr, "[client]: RkDecoder started OK\n");

    /* ---------------- 创建 VCIC Client ---------------- */
    VCIC_ClientConfig_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    strncpy(cfg.ifname, ifname, sizeof(cfg.ifname) - 1);
    if (local_ip[0] != '\0')
        strncpy(cfg.local_ip, local_ip, sizeof(cfg.local_ip) - 1);
    cfg.service_id   = VCIC_SERVICE_ID;
    cfg.instance_id  = VCIC_INSTANCE_ID;
    cfg.local_port   = 30492;  /* 客户端本地端口，避免与 server 冲突 */
    strncpy(cfg.server_ip, g_serverIp, sizeof(cfg.server_ip) - 1);
    /* 空串走 SD 自动发现时端口由 OfferService 提供 */
    cfg.server_port  = (g_serverIp[0] != '\0') ? VCIC_APP_PORT : 0;
    memcpy(cfg.stream_id, STREAM_ID, 8);
    memcpy(cfg.multicast_mac, MCAST_MAC, 6);

    if (g_serverIp[0] != '\0') {
        fprintf(stderr, "[client]: creating VCIC client (server=%s:%u if=%s local=%s)...\n",
                g_serverIp, cfg.server_port, ifname, local_ip[0] ? local_ip : "auto");
    } else {
        fprintf(stderr, "[client]: creating VCIC client (server=auto via SOME/IP-SD if=%s local=%s)...\n",
                ifname, local_ip[0] ? local_ip : "auto");
    }
    g_vcicClient = VCIC_client_create(&cfg);
    if (!g_vcicClient) {
        fprintf(stderr, "[client]: VCIC_client_create failed\n");
        PRINT_ERROR(h_client, "[client]: VCIC_client_create failed\n");
        goto cleanup_decoder;
    }
    fprintf(stderr, "[client]: VCIC client created OK\n");

    /* 数据面在 start_stream 之前选定；AVTP 为库默认值，无需调用 */
    if (g_plane == VCIC_DATA_PLANE_RTP) {
        VCIC_RtpConfig_t rtp;
        memset(&rtp, 0, sizeof(rtp));
        if (g_rtpDstIp[0] != '\0')
            strncpy(rtp.dst_ip, g_rtpDstIp, sizeof(rtp.dst_ip) - 1);
        rtp.local_port = g_rtpPort;
        int32_t ret = VCIC_client_set_data_plane(g_vcicClient, VCIC_DATA_PLANE_RTP, &rtp);
        if (ret != 0) {
            fprintf(stderr, "[client]: VCIC_client_set_data_plane(RTP) failed ret=%d\n", ret);
            PRINT_ERROR(h_client, "[client]: VCIC_client_set_data_plane(RTP) failed ret=%d\n", ret);
            VCIC_client_destroy(g_vcicClient);
            g_vcicClient = NULL;
            goto cleanup_decoder;
        }
        fprintf(stderr, "[client]: data plane RTP (group=%s port=%u)\n",
                g_rtpDstIp[0] ? g_rtpDstIp : "from server response",
                g_rtpPort ? g_rtpPort : VCIC_RTP_PORT);
    }

    /* 订阅事件 */
    VCIC_client_subscribe_event(g_vcicClient, NULL, VCIC_EVENT_CAM_STATUS, on_cam_status);
    VCIC_client_subscribe_event(g_vcicClient, NULL, VCIC_EVENT_FRAME_LOST, on_frame_lost);

    if (g_serverIp[0] != '\0') {
        PRINT_INFO(h_client, "[client]: VCIC Client connected to %s:%u\n",
                   g_serverIp, cfg.server_port);
    } else {
        PRINT_INFO(h_client, "[client]: VCIC Client created, server via SOME/IP-SD\n");
    }

    /* ---------------- 终端命令线程 ----------------
     * 必须在解除信号屏蔽之前创建，使其继承屏蔽，
     * 把 Ctrl+C 留给主线程处理
     */
    pthread_create(&termTid, NULL, terminal_thread, NULL);

    /* 主线程解除屏蔽 —— 确保信号只投递到主线程 */
    pthread_sigmask(SIG_UNBLOCK, &blockMask, NULL);

    /* ---------------- 启动取流 ----------------
     * 自动发现模式下摄像头可能比显示端晚上电，失败会每秒重试
     * （start_stream 内部每次最多等 3s 发现），Ctrl+C / quit 可中止等待。
     */
    fprintf(stderr, "[client]: starting stream...\n");
    if (client_start_stream_wait() != 0) {
        if (g_running) {
            fprintf(stderr, "[client]: VCIC_client_start_stream failed\n");
            PRINT_ERROR(h_client, "[client]: VCIC_client_start_stream failed\n");
            g_running = 0;
        }
        goto shutdown;
    }

    fprintf(stderr, "[client]: stream started, waiting for video frames...\n\n");
    PRINT_INFO(h_client, "[client]: stream started, waiting for video frames...\n\n");

    /* ---------------- 主循环 ---------------- */
    while (g_running) {
        /* 用 poll 替代 sleep，信号到达时立即返回 */
        poll(NULL, 0, 2000);
        if (g_frame_cnt > 0) {
            PRINT_INFO(h_client, "[client]: stats: frags=%u frames=%u bytes=%u displayed=%u\n",
                   g_frag_cnt, g_frame_cnt, g_byte_cnt, g_disp_cnt);
            PRINT_DEBUG(h_client, "main loop alive: frags=%u frames=%u bytes=%u displayed=%u\n",
                   g_frag_cnt, g_frame_cnt, g_byte_cnt, g_disp_cnt);
        } else {
            PRINT_DEBUG(h_client, "main loop alive: waiting for frames...\n");
        }
    }

shutdown:
    /* ---------------- 清理 ---------------- */
    fprintf(stderr, "[client]: shutting down... (再按 Ctrl+C 可强制退出)\n");
    PRINT_INFO(h_client, "[client]: shutting down...\n");
    if (termTid) {
        pthread_join(termTid, NULL);
    }
    client_stop_stream();

    if (g_vcicClient) {
        VCIC_client_unsubscribe_event(g_vcicClient, VCIC_EVENT_CAM_STATUS);
        VCIC_client_unsubscribe_event(g_vcicClient, VCIC_EVENT_FRAME_LOST);
        VCIC_client_destroy(g_vcicClient);
        g_vcicClient = NULL;
    }
    fprintf(stderr, "[client]: VCIC Client stopped\n");
    PRINT_INFO(h_client, "[client]: VCIC Client stopped\n");

cleanup_decoder:
    if (g_pDecoder) {
        g_pDecoder->stop();
        delete g_pDecoder;
        g_pDecoder = NULL;
    }

    display_overlay_uninit();
    fprintf(stderr, "[client]: display released\n");
    PRINT_INFO(h_client, "[client]: display released\n");

    return 0;
}
