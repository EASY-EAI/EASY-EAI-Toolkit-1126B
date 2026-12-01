/**
 * Copyright 2023 by Guangzhou Easy EAI Technologny Co.,Ltd.
 * website: www.easy-eai.com
 *
 * VCIC 协议常量（服务 / 方法 / 事件 / 参数 / 编解码）
 *
 * 公共 API 与内部协议实现共用这一份定义：vcic.h 包含本头，
 * 内部 someip / rtp 层只依赖本头，避免多处重复定义导致两端漂移。
 */

#ifndef VCIC_DEFS_H
#define VCIC_DEFS_H

/* 服务 / 方法 / 事件 ID */
#define VCIC_SERVICE_ID             0x0101
#define VCIC_INSTANCE_ID            0x0001

#define VCIC_METHOD_START_STREAM    0x0001
#define VCIC_METHOD_STOP_STREAM     0x0002
#define VCIC_METHOD_SET_PARAM       0x0003
#define VCIC_METHOD_GET_PARAM       0x0004

#define VCIC_EVENT_FRAME_LOST       0x8001
#define VCIC_EVENT_CAM_STATUS       0x8002

/* 参数 ID（SET_PARAM / GET_PARAM 使用） */
#define VCIC_PARAM_RESOLUTION       0x0001   /* uint16_t width, uint16_t height */
#define VCIC_PARAM_FRAMERATE        0x0002   /* uint8_t fps */
#define VCIC_PARAM_BITRATE          0x0003   /* uint32_t bps */
#define VCIC_PARAM_FLIP             0x0004   /* uint8_t: 0=none, 1=H, 2=V, 3=HV */
#define VCIC_PARAM_CODEC            0x0005   /* uint8_t: 1=H.264, 2=H.265 */
#define VCIC_PARAM_QUALITY          0x0006   /* uint8_t: 1~10 */

/* 编解码格式 */
#define VCIC_CODEC_H264             0x01
#define VCIC_CODEC_H265             0x02

#endif /* VCIC_DEFS_H */
