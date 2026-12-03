/**
 * Copyright 2023 by Guangzhou Easy EAI Technologny Co.,Ltd.
 * website: www.easy-eai.com
 *
 * VCIC (Video Communication Interface for Cameras)
 * 车载摄像头接口库公共 API
 *
 * 参考 ISO 17215-2 的服务发现与控制模型实现，服务定义与序列化为自有约定，
 * 未通过 ISO 17215-5 一致性测试，不声明符合或兼容该标准。
 */

#ifndef VCIC_H
#define VCIC_H

#include <stdint.h>
#include <stdbool.h>

/* 服务 / 方法 / 事件 / 参数 ID 及编解码格式（与内部协议实现共用） */
#include "vcic_defs.h"

#if defined(__cplusplus)
extern "C" {
#endif

/* ========================================================================
 *  常量定义
 * ======================================================================== */

/* GET_PARAM 响应总长度上限（param_id 2B + 参数值），与 Client 接收缓冲一致 */
#define VCIC_PARAM_RESP_MAX_LEN     256

/* 参数设置/查询及 Client 调用的返回码 */
#define VCIC_ERR_PARAM_ID           (-1)     /* 参数 ID 不支持 */
#define VCIC_ERR_PARAM_LEN          (-2)     /* 参数长度/格式错误 */
#define VCIC_ERR_PARAM_VALUE        (-3)     /* 参数值越界 */
#define VCIC_ERR_STATE              (-4)     /* 当前状态不允许（如取流中修改结构性参数） */
#define VCIC_ERR_INTERNAL           (-5)     /* 回调未注册 / 内部错误 */
#define VCIC_ERR_TRANSPORT          (-6)     /* 请求发送失败 / 超时 / 应答无效 */

/* API 版本：高 16 位主版本，低 16 位次版本（0x00010001 即 1.1）
 * 递增规则：新增接口时次版本 +1；删除或修改函数签名、枚举值、结构体布局时
 * 主版本 +1；仅修复缺陷且接口不变时不递增，用发布版本号区分。 */
#define VCIC_API_VERSION            0x00010001u

/* 数据面类型 */
typedef enum {
    VCIC_DATA_PLANE_AVTP = 0,   /* 默认：IEEE 1722 CVF，二层组播 */
    VCIC_DATA_PLANE_RTP  = 1    /* RTP over UDP，支持单播/组播 */
} VCIC_DataPlane_t;

/* RTP 数据面配置（plane == VCIC_DATA_PLANE_RTP 时使用） */
typedef struct {
    char     dst_ip[16];      /* Server: 单播目的 IP 或组播组地址；留空则用客户端请求中的端点
                               * Client: 可选组播组地址；留空则使用服务端应答中的端点 */
    uint16_t dst_port;        /* Server: 目的端口，0 表示 VCIC_RTP_PORT；Client: 未使用 */
    uint16_t local_port;      /* Server: 源端口，0 表示临时端口；Client: 接收端口，0 表示 VCIC_RTP_PORT */
    uint8_t  payload_type;    /* 0 表示自动：H.264=96，H.265=97 */
    uint8_t  ttl;             /* 0 表示默认（组播 16，单播 64） */
    uint8_t  tos;
    uint16_t mtu;             /* 0 表示 1500 */
    uint32_t ssrc;            /* Server: 0 表示自动生成；Client: 0 表示采用服务端应答中的 SSRC */
} VCIC_RtpConfig_t;

/* 摄像头状态码 */
#define VCIC_STATUS_OK              0x00
#define VCIC_STATUS_ERROR           0x01
#define VCIC_STATUS_LOST_FRAME      0x02
#define VCIC_STATUS_RECOVERED       0x03

/* 默认应用端口 */
#define VCIC_APP_PORT               30491
/* RTP 数据面默认端口（SOME/IP 使用 30490/30491） */
#define VCIC_RTP_PORT               30494

/* ========================================================================
 *  配置结构体
 * ======================================================================== */

/* 摄像头侧配置（SoC 端：提供视频流） */
typedef struct {
    char     ifname[16];           /* 网络接口，如 "eth0" */
    char     local_ip[16];         /* 本机 IP，空串则按 ifname 解析本机 IPv4（无 IPv4 时 create 失败） */
    uint16_t service_id;           /* 服务 ID，通常 VCIC_SERVICE_ID */
    uint16_t instance_id;          /* 实例 ID，通常 VCIC_INSTANCE_ID */
    uint16_t app_port;             /* 应用端口，通常 VCIC_APP_PORT */
    uint8_t  stream_id[8];         /* 数据流 ID */
    uint8_t  dst_mac[6];           /* 组播目标 MAC */
    uint8_t  codec;                /* VCIC_CODEC_H264 / VCIC_CODEC_H265 */
} VCIC_ServerConfig_t;

/* 域控侧配置（Host 端：接收视频流） */
typedef struct {
    char     ifname[16];           /* 网络接口 */
    char     local_ip[16];         /* 本机 IP */
    uint16_t service_id;           /* 服务 ID */
    uint16_t instance_id;          /* 实例 ID */
    uint16_t local_port;           /* 本地端口 */
    char     server_ip[16];        /* 摄像头 SoC IP，空串则通过 SOME/IP-SD 自动发现 */
    uint16_t server_port;          /* 摄像头 SoC 应用端口（自动发现时由 SD Offer 提供） */
    uint8_t  stream_id[8];         /* 数据流 ID（需与摄像头侧一致） */
    uint8_t  multicast_mac[6];     /* 组播 MAC（需与摄像头侧一致） */
} VCIC_ClientConfig_t;

/* ========================================================================
 *  回调函数类型
 * ======================================================================== */

/* 视频帧回调（域控侧收到视频帧时调用） */
typedef int32_t (*VCIC_Frame_CB)(void *pObj, const uint8_t *data, uint32_t len,
                                  uint32_t avtp_ts, uint8_t isLastFrag,
                                  uint8_t codec);

/* 事件回调（帧丢失 / 摄像头状态变化） */
typedef int32_t (*VCIC_Event_CB)(void *pObj, uint16_t eventId,
                                  const uint8_t *data, uint32_t len);

/* 视频帧数据源回调（摄像头侧提供视频数据） */
typedef int32_t (*VCIC_Feed_CB)(void *pObj, uint8_t **data, uint32_t *len,
                                 uint8_t *isLastFrag);

/* 参数设置/查询操作类型 */
typedef enum {
    VCIC_PARAM_OP_SET = 0,   /* Client 下发参数 */
    VCIC_PARAM_OP_GET = 1    /* Client 查询参数 */
} VCIC_ParamOp_t;

/*
 * 参数回调（Server 侧）
 *
 * pObj     : 注册时透传的用户对象
 * op       : SET / GET
 * param_id : VCIC_PARAM_xxx
 * data/len : SET 时为参数值；GET 时为 NULL/0
 * resp     : GET 时的输出缓冲（库已预留 param_id 前缀，回调只填写参数值）；
 *            SET 时为 NULL
 * resp_len : 入：resp 缓冲容量；出：实际写入的参数值长度
 *
 * 返回 0 成功；负数使用 VCIC_ERR_xxx，库会映射回 Client。
 * 回调在 SOME/IP 分发线程中同步调用，须尽快返回，不得阻塞等待硬件重配置。
 */
typedef int32_t (*VCIC_Param_CB)(void *pObj, VCIC_ParamOp_t op,
                                 uint16_t param_id,
                                 const uint8_t *data, uint32_t len,
                                 uint8_t *resp, uint32_t *resp_len);

/* ========================================================================
 *  通用 API
 * ======================================================================== */

/* 返回库的 API 版本，格式见 VCIC_API_VERSION */
uint32_t VCIC_get_api_version(void);

/* ========================================================================
 *  摄像头侧 API（Server — SoC 端）
 * ======================================================================== */

typedef struct VCIC_Server VCIC_Server;

/**
 * 创建摄像头侧 VCIC 服务实例
 *
 * @cfg : 配置参数
 * 返回：非 NULL 成功，NULL 失败
 */
VCIC_Server *VCIC_server_create(const VCIC_ServerConfig_t *cfg);

/**
 * 选择数据面类型（默认 VCIC_DATA_PLANE_AVTP）
 *
 * 必须在 start_stream 之前调用；流运行中调用返回 VCIC_ERR_STATE。
 * plane 为 RTP 时 rtp_cfg 不能为 NULL，库会拷贝配置。
 *
 * @plane   : VCIC_DATA_PLANE_AVTP / VCIC_DATA_PLANE_RTP
 * @rtp_cfg : RTP 参数（AVTP 时可传 NULL）
 * 返回：0 成功，-1 参数/句柄无效，VCIC_ERR_STATE 当前不允许修改
 */
int32_t VCIC_server_set_data_plane(VCIC_Server *h, VCIC_DataPlane_t plane,
                                   const VCIC_RtpConfig_t *rtp_cfg);

/**
 * 销毁服务实例，释放所有资源
 */
void VCIC_server_destroy(VCIC_Server *h);

/**
 * 注册视频帧数据源回调
 * 当域控请求取流时，VCIC 会循环调用此回调获取视频帧数据
 *
 * @pObj    : 透传给回调的用户对象
 * @feed_cb : 数据源回调
 */
int32_t VCIC_server_register_feed(VCIC_Server *h, void *pObj, VCIC_Feed_CB feed_cb);

/**
 * 注册/替换参数设置与查询回调
 *
 * 未注册回调时，Client 的 SET_PARAM / GET_PARAM 返回 VCIC_ERR_INTERNAL。
 * 回调在 SOME/IP 分发线程中同步调用；注册/注销与回调互斥，
 * 但不得在回调内部调用本函数或 VCIC_server_destroy（会死锁）。
 *
 * @pObj : 透传给回调的用户对象
 * @cb   : 参数回调；传 NULL 表示注销
 * 返回：0 成功，-1 失败
 */
int32_t VCIC_server_register_param_cb(VCIC_Server *h, void *pObj, VCIC_Param_CB cb);

/**
 * 向所有已订阅的域控推送事件通知
 *
 * @eventId : VCIC_EVENT_FRAME_LOST / VCIC_EVENT_CAM_STATUS
 * @data    : 事件数据
 * @len     : 数据长度
 */
int32_t VCIC_server_send_event(VCIC_Server *h, uint16_t eventId,
                                const uint8_t *data, uint32_t len);

/* ========================================================================
 *  域控侧 API（Client — Host 端）
 * ======================================================================== */

typedef struct VCIC_Client VCIC_Client;

/**
 * 创建域控侧 VCIC 客户端实例
 *
 * @cfg : 配置参数
 * 返回：非 NULL 成功，NULL 失败
 */
VCIC_Client *VCIC_client_create(const VCIC_ClientConfig_t *cfg);

/**
 * 选择数据面类型（默认 VCIC_DATA_PLANE_AVTP）
 *
 * 必须在 start_stream 之前调用；流运行中调用返回 VCIC_ERR_STATE。
 * RTP 单播模式要求 local_ip 或 ifname 能解析出本机 IPv4；
 * 组播模式可将 dst_ip 填为组播组地址。
 *
 * @plane   : VCIC_DATA_PLANE_AVTP / VCIC_DATA_PLANE_RTP
 * @rtp_cfg : RTP 参数（AVTP 时可传 NULL）
 * 返回：0 成功，-1 参数/句柄无效，VCIC_ERR_STATE 当前不允许修改
 */
int32_t VCIC_client_set_data_plane(VCIC_Client *h, VCIC_DataPlane_t plane,
                                   const VCIC_RtpConfig_t *rtp_cfg);

/**
 * 销毁客户端实例，释放所有资源
 */
void VCIC_client_destroy(VCIC_Client *h);

/**
 * 启动视频流
 * 向摄像头发送取流请求，成功后开始接收视频帧
 *
 * @pObj     : 透传给回调的用户对象
 * @frame_cb : 视频帧回调
 * 返回：0 成功，-1 失败
 */
int32_t VCIC_client_start_stream(VCIC_Client *h, void *pObj, VCIC_Frame_CB frame_cb);

/**
 * 停止视频流
 */
int32_t VCIC_client_stop_stream(VCIC_Client *h);

/**
 * 设置摄像头参数
 *
 * @param_id : VCIC_PARAM_RESOLUTION / FRAMERATE / BITRATE / ...
 * @data     : 参数值（格式取决于 param_id）
 * @len      : 参数值长度
 */
int32_t VCIC_client_set_param(VCIC_Client *h, uint16_t param_id,
                                const uint8_t *data, uint32_t len);

/**
 * 查询摄像头参数
 *
 * @param_id : 要查询的参数 ID
 * @resp     : 输出缓冲
 * @resp_len : 输入为缓冲大小，输出为实际长度
 */
int32_t VCIC_client_get_param(VCIC_Client *h, uint16_t param_id,
                                uint8_t *resp, uint32_t *resp_len);

/**
 * 订阅事件通知
 *
 * @pObj     : 透传给回调的用户对象
 * @eventId  : VCIC_EVENT_FRAME_LOST / VCIC_EVENT_CAM_STATUS
 * @event_cb : 事件回调
 */
int32_t VCIC_client_subscribe_event(VCIC_Client *h, void *pObj, uint16_t eventId,
                                     VCIC_Event_CB event_cb);

/**
 * 取消订阅事件
 */
int32_t VCIC_client_unsubscribe_event(VCIC_Client *h, uint16_t eventId);

#if defined(__cplusplus)
}
#endif

#endif /* VCIC_H */
