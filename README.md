<br/>
<br/>


[English](README_EN.md)

<br />
<br />

如果您初次接触本项目，您可以：  
[查阅入门(快速上手)指南](https://www.easy-eai.com/document_details/27/1097)

如果您具备丰富的嵌入式C语言开发经验，您可以：  
[查阅EASYEAI开发实例](https://www.easy-eai.com/document_details/27/1150)  
[查阅API开发手册](https://www.easy-eai.com/document_details/27/1132)


使用方法：  
[1] - 克隆本GitHub仓库   
[2] - 进入具体的(demo/solution)目录执行：./build.sh   
[3] - 则会在具体的(demo/solution)目录的Release/下生成相关的可执行程序

重要更新：
---
> 2026-12-02 :
> * 更新 easyeai-api
>     * 网络协议组件api
>         * [更新] vcic（新增 RTP 数据面、摄像头参数回调接口）
>         * [更新] rtsp_client（SETUP 改用 SDP control 地址，新增保活）
>     * 多媒体组件api
>         * [更新] display（重写为连接器/图层枚举接口）
> * 新增【Api单例】
>     * [更新] media-display（适配新版 display 接口）
> * 更新【开发实例】
>     * [更新] vcic_stream（支持 RTP 数据面、自动发现、参数控制）
>     * [更新] rtspIPCamera（移除 OSD 人员检测叠加，改为 VI 直连 VENC 推流）
>     * [更新] rtspMulitPlayer（统一日志句柄，显示改用 overlay 零拷贝接口）
>     * [更新] app-bsd（启用 BSD 推理，整屏常驻画布叠加检测框）
>
> 2026-10-24 :
> * 更新 easyeai-api
>     * 算法组件api
>         * [新增] lane_detect
> * 新增【Api单例】
>     * [新增] algorithm-lane_detect
>
> 2026-09-14 :
> * 更新 easyeai-api
>     * 多媒体组件api
>         * [更新] aov
> * 更新【开发实例】
>     * [更新] aov
>
> 2026-08-26 :
> * 更新 easyeai-api
>     * 网络协议组件api
>         * [新增] rtsp_client
> * 新增【开发实例】
>     * [新增] vcic_stream
> * 更新【开发实例】
>     * [更新] rtspIPCamera
>     * [更新] rtspMulitPlayer
>
> 2026-08-22 :
> * 发布 EASY-EAI-Toolkit-1126B-0.2.3
> * 兼容 Ubuntu 22.04 和 Ubuntu 24.04 固件
> * 更新 easyeai-api
>     * 通用组件api
>         * [新增] 日志管理
>     * 网络协议组件api
>         * [新增] vcic
> * 新增【Api单例】
>     * [新增] netProtocol-vcic
> * 更新【开发实例】
>     * [更新] rtspIPCamera
>
> 2026-08-05 :
> * 发布 EASY-EAI-Toolkit-1126B-0.2.2
> * 更新 easyeai-api
>     * 算法组件api
>         * [更新] bsd
>         * [更新] car_detect
>         * [更新] face_detect
>         * [更新] face_landmark98
>         * [更新] face_recognition
>         * [更新] fire_detect
>         * [更新] gsetures_detect
>         * [更新] helmet_detect
>         * [更新] lpr
>         * [更新] ocr
>         * [更新] person_detect
>         * [更新] person_pose
>         * [更新] speech_recognition
>     * 通用组件api
>         * [更新] 进程间通信
>         * [更新] 日志管理
>     * 多媒体组件api
>         * [更新] display
>         * [更新] lmo_adapter
>
> 2026-07-22 :
> * 发布 EASY-EAI-Toolkit-1126B-0.2.1
> * 更新 easyeai-api
>     * 多媒体组件api
>         * [更新] lmo_adapter
> * 更新【开发实例】
>     * [新增] dis
>
> 2026-07-13 :
> * 发布 EASY-EAI-Toolkit-1126B-0.2.0
> * 更新 easyeai-api
>     * 多媒体组件api
>         * [新增] aov
>         * [新增] lmo_adapter
>         * [移除] rockit_adapter
>         * [移除] sdcard_recorder
> * 更新【开发实例】
>     * [更新] aov
>     * [更新] avs
>     * [更新] aiisp(黑光)
>
> 2026-05-26 :
> * 发布 EASY-EAI-Toolkit-1126B-0.1.2
> * 更新 easyeai-api
>     * 通用组件api
>         * [新增] data_queue
>     * 网络协议组件api
>         * [新增] rtsp
>     * 多媒体组件api
>         * [新增] rockit_adapter
>         * [新增] sdcard_recorder
>         * [移除] rk_mpi
>         * [移除] rkadk
> * 更新【开发实例】
>     * [更新] aov
>     * [新增] avs
>     * [新增] aiisp(黑光)
>
> 2026-05-08 :
> * 发布 EASY-EAI-Toolkit-1126B-0.1.1
> * 更新 easyeai-api
>     * 多媒体组件api
>         * [更新] display
> * 新增【Api单例】
>     * [新增] media-rga
>
> 2026-04-29 :
> * 发布 EASY-EAI-Toolkit-1126B-0.1.0
> * 更新 easyeai-api
>     * 多媒体组件api
>         * [更新] display
>         * [更新] rga_wrapper
> * 新增【Api单例】
>     * [新增] media-display
> * 更新【开发实例】
>     * [更新] rtspIPCamera
>     * [更新] rtspMulitPlayer
>     * [更新] detect-Person
>     * [新增] app-bsd
> * 更新【UI开发实例】
>     * [更新] QDemo
>
> 2026-04-10 :
> * 发布 EASY-EAI-Toolkit-1126B-0.0.9
> * 更新 easyeai-api
>     * 算法组件api
>         * [新增] bsd
> * 新增【Api单例】
>     * [新增] algorithm-bsd
>
> 2026-04-09 :
> * 发布 EASY-EAI-Toolkit-1126B-0.0.8
> * 更新 easyeai-api
>     * 多媒体组件api
>         * [新增] display
> * 更新【UI开发实例】
>     * [更新] QDemo
>
> 2026-03-13 :
> * 发布 EASY-EAI-Toolkit-1126B-0.0.7
> * 新增【开发实例】
>     * [更新] rtspMulitPlayer
>     * [新增] detect-Person
>
> 2026-02-01 :
> * 发布 EASY-EAI-Toolkit-1126B-0.0.6
> * 更新 easyeai-api
>     * 算法组件api
>         * [新增] gestures
> * 新增【Api单例】
>     * [新增] algorithm-gestures
>
> 2025-12-15 :
> * 发布 EASY-EAI-Toolkit-1126B-0.0.5
> * 更新 easyeai-api
>     * 算法组件api
>         * [新增] face_landmark98
>
> 2025-12-03 :
> * 发布 EASY-EAI-Toolkit-1126B-0.0.4
> * 更新 easyeai-api
>     * 算法组件api
>         * [更新] person_detect
>         * [更新] helmet_detect
>         * [更新] fire_detect
>         * [更新] car_detect
>         * [新增] geometry
>     * 多媒体组件api
>         * [新增] jpeg
> * 新增【开发实例】
>     * [新增] AOV(always on video)
>
> 2025-11-10 :
> * 发布 EASY-EAI-Toolkit-1126B-0.0.3
> * 更新 easyeai-api
>     * 算法组件api
>         * [新增] lpr
> * 新增【Api单例】
>     * [新增] algorithm-lpr
>
> 2025-09-16 :
> * 发布 EASY-EAI-Toolkit-1126B-0.0.2
> * 更新 easyeai-api
>     * 算法组件api
>         * [新增] car_detect
>         * [新增] face_detect
>         * [新增] face_recognition
>         * [新增] fire_detect
>         * [新增] helmet_detect
>         * [新增] ocr
>         * [新增] person_detect
>         * [新增] person_pose
>         * [新增] qrdecode
>         * [新增] speech_recognition
>     * 网络协议组件api
>         * [新增] mqtt
> * 新增【Api单例】
>     * [新增] algorithm-car
>     * [新增] algorithm-face_detect
>     * [新增] algorithm-face_recognition
>     * [新增] algorithm-fire
>     * [新增] algorithm-helmet
>     * [新增] algorithm-ocr
>     * [新增] algorithm-person
>     * [新增] algorithm-person_pose
>     * [新增] algorithm-qrdecode
>     * [新增] algorithm-speech_recognition
>     * [新增] netProtocol-mqtt
>
> 2025-09-09 :
> * 发布 EASY-EAI-Toolkit-1126B-0.0.1
> * 更新 easyeai-api
>     * 通用组件api
>         * [移出] gst_opt
>         * [移出] http
>         * [更新] log_manager
>         * [移出] modbus
>         * [移出] rk_mpi
>     * 网络协议组件api
>         * [新增] http
>         * [新增] modbus
>     * 多媒体组件api
>         * [新增] gst_opt
>         * [新增] rk_mpi
>         * [新增] rga
> * 新增【Api单例】
>     * [重命名] netProtocol-http
>     * [重命名] netProtocol-modbus
> * 新增【开发实例】
>     * [新增] rtspMulitPlayer
>
> 2025-08-05 :
> * 发布 EASY-EAI-Toolkit-1126B-0.0.0
> * 更新 easyeai-api
>     * 通用组件api
>         * [新增] base64
>         * [新增] font_engine
>         * [新增] gst_opt
>         * [新增] http
>         * [新增] ini_wrapper
>         * [新增] ipc
>         * [新增] json
>         * [新增] log_manager
>         * [新增] modbus
>         * [新增] qrcode
>         * [新增] rk_mpi
>         * [新增] system_opt
> * 新增【Api单例】
>     * [新增] common-base64
>     * [新增] common-font_engine
>     * [新增] common-http
>     * [新增] common-ini
>     * [新增] common-modbus
>     * [新增] common-qrcode
>     * [新增] common-system_opt
> * 新增【开发实例】
>     * [新增] rtspIPCamera
>
> 2025-08-05 : 
> * 创建本项目