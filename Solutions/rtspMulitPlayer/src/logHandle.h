/**
 * 全局日志句柄定义
 *
 * 在 main.cpp 中初始化，各子模块通过 g_h* 句柄打印日志。
 */

#ifndef __LOG_HANDLE_H__
#define __LOG_HANDLE_H__

#include "log_manager_pro.h"

/* 各模块名称 */
#define LOG_MODULE_MAIN     "main"
#define LOG_MODULE_CAPTURE  "capture"
#define LOG_MODULE_VDEC     "vdec"
#define LOG_MODULE_ALGO     "algo"
#define LOG_MODULE_DISPLAY  "display"

/* 全局管理器句柄（在 main.cpp 中初始化） */
extern log_mgr_t    g_logMgr;
extern log_handle_t g_hMain;
extern log_handle_t g_hCapture;
extern log_handle_t g_hVdec;
extern log_handle_t g_hAlgo;
extern log_handle_t g_hDisplay;

#endif /* __LOG_HANDLE_H__ */
