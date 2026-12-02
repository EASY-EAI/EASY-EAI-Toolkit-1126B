<br/>
<br/>


[中文](README.md)

<br />
<br />

If you first come into contact with this project. You can do:  
[reference the Quick Start Guide](https://www.easy-eai.com/document_details/27/1097)

If you have extensive experience in embedded C development. You can do:  
[reference the EASYEAI development Example](https://www.easy-eai.com/document_details/27/1150)  
[reference the API development manual](https://www.easy-eai.com/document_details/27/1132)


How to use：  
[1] - Clone this Git Storage to Local   
[2] - Enter the corresponding (Demo/Solution) directory of this repository: ./build.sh   
[3] - The relevant (Demo/Solution) will be generated under Release/ in the specific directory


important update log:
---
> 2026-12-02 :
> * update easyeai-api
>     * netProtocol_api
>         * [update] vcic (add RTP data plane and camera parameter callback API)
>         * [update] rtsp_client (SETUP on SDP control URL, add keepalive)
>     * media_api
>         * [update] display (rewrite with connector/plane enumeration API)
> * update Demo
>     * [update] media-display (adapt to new display API)
> * update Solution
>     * [update] vcic_stream (support RTP data plane, SD auto discovery and parameter control)
>     * [update] rtspIPCamera (remove person-detect OSD overlay, stream VI straight to VENC)
>     * [update] rtspMulitPlayer (unify log handles, switch display to overlay zero-copy API)
>     * [update] app-bsd (enable BSD inference, overlay detections on a resident canvas)
>
> 2026-10-24 :
> * update easyeai-api
>     * algorithm_api
>         * [new] lane_detect
> * update Demo
>     * [new] algorithm-lane_detect
>
> 2026-09-14 :
> * update easyeai-api
>     * media_api
>         * [update] aov
> * update Solution
>     * [update] aov
>
> 2026-08-26 :
> * update easyeai-api
>     * netProtocol_api
>         * [new] rtsp_client
> * update Solution
>     * [new] vcic_stream
>     * [update] rtspIPCamera
>     * [update] rtspMulitPlayer
>
> 2026-08-22 :
> * Release EASY-EAI-Toolkit-1126B-0.2.3
> * Support Ubuntu 22.04 and Ubuntu 24.04 firmware
> * update easyeai-api
>     * common_api
>         * [new] log_manager_pro
>     * netProtocol_api
>         * [new] vcic
> * update Demo
>     * [new] netProtocol-vcic
> * update Solution
>     * [update] rtspIPCamera
>
> 2026-08-05 :
> * Release EASY-EAI-Toolkit-1126B-0.2.2
> * update easyeai-api
>     * algorithm_api
>         * [update] bsd
>         * [update] car_detect
>         * [update] face_detect
>         * [update] face_landmark98
>         * [update] face_recognition
>         * [update] fire_detect
>         * [update] gsetures_detect
>         * [update] helmet_detect
>         * [update] lpr
>         * [update] ocr
>         * [update] person_detect
>         * [update] person_pose
>         * [update] speech_recognition
>     * common_api
>         * [update] ipc
>         * [update] log_manager
>     * media_api
>         * [update] display
>         * [update] lmo_adapter
>
> 2026-07-22 :
> * Release EASY-EAI-Toolkit-1126B-0.2.1
> * update easyeai-api
>     * media_api
>         * [update] lmo_adapter
> * update Solution
>     * [new] dis
>
> 2026-07-13 :
> * Release EASY-EAI-Toolkit-1126B-0.2.0
> * update easyeai-api
>     * media_api
>         * [new] aov
>         * [new] lmo_adapter
>         * [remove] rockit_adapter
>         * [remove] sdcard_recorder
> * update Solution
>     * [update] aov
>     * [update] avs
>     * [update] aiisp(black light)
>
> 2026-05-26 :
> * Release EASY-EAI-Toolkit-1126B-0.1.2
> * update easyeai-api
>     * common_api
>         * [new] data_queue
>     * netProtocol_api
>         * [new] rtsp
>     * media_api
>         * [new] rockit_adapter
>         * [new] sdcard_recorder
>         * [remove] rk_mpi
>         * [remove] rkadk
> * update Solution
>     * [update] aov
>     * [new] avs
>     * [new] aiisp(black light)
>
> 2026-05-08 :
> * Release EASY-EAI-Toolkit-1126B-0.1.1
> * update easyeai-api
>     * media_api
>         * [update] display
> * update Demo
>     * [new] media-rga
>
> 2026-04-29 :
> * Release EASY-EAI-Toolkit-1126B-0.1.0
> * update easyeai-api
>     * media_api
>         * [update] display
>         * [update] rga_wrapper
> * update Demo
>     * [new] media-display
> * update Solution
>     * [update] rtspIPCamera
>     * [update] rtspMulitPlayer
>     * [update] detect-Person
>     * [new] app-bsd
> * update UiSolution
>     * [update] QDemo
>
> 2026-04-10 :
> * Release EASY-EAI-Toolkit-1126B-0.0.9
> * update easyeai-api
>     * algorithm_api
>         * [new] bsd
> * update Demo
>     * [new] algorithm-bsd
>
> 2026-04-09 :
> * Release EASY-EAI-Toolkit-1126B-0.0.8
> * update easyeai-api
>     * media_api
>         * [new] display
> * update UiSolution
>     * [update] QDemo
>
> 2026-03-13 :
> * Release EASY-EAI-Toolkit-1126B-0.0.7
> * update Solution
>     * [update] rtspMulitPlayer
>     * [new] detect-Person
>
> 2026-02-01 :
> * Release EASY-EAI-Toolkit-1126B-0.0.6
> * update easyeai-api
>     * algorithm_api
>         * [new] gestures
> * update Demo
>     * [new] algorithm-gestures
>
> 2025-12-15 :
> * Release EASY-EAI-Toolkit-1126B-0.0.5
> * update easyeai-api
>     * algorithm_api
>         * [new] face_landmark98
>
> 2025-12-03 :
> * Release EASY-EAI-Toolkit-1126B-0.0.4
> * update easyeai-api
>     * algorithm_api
>         * [update] person_detect
>         * [update] helmet_detect
>         * [update] fire_detect
>         * [update] car_detect
>         * [new] geometry
>     * media_api
>         * [new] jpeg
> * update Solution
>     * [new] AOV(always on video)
>
> 2025-11-10 :
> * Release EASY-EAI-Toolkit-1126B-0.0.3
> * update easyeai-api
>     * algorithm_api
>         * [new] lpr
> * update Demo
>     * [new] algorithm-lpr
>
> 2025-09-16 :
> * Release EASY-EAI-Toolkit-1126B-0.0.2
> * update easyeai-api
>     * algorithm_api
>         * [new] car_detect
>         * [new] face_detect
>         * [new] face_recognition
>         * [new] fire_detect
>         * [new] helmet_detect
>         * [new] ocr
>         * [new] person_detect
>         * [new] person_pose
>         * [new] qrdecode
>         * [new] speech_recognition
>     * netProtocol_api
>         * [new] mqtt
> * update Demo
>     * [new] algorithm-car
>     * [new] algorithm-face_detect
>     * [new] algorithm-face_recognition
>     * [new] algorithm-fire
>     * [new] algorithm-helmet
>     * [new] algorithm-ocr
>     * [new] algorithm-person
>     * [new] algorithm-person_pose
>     * [new] algorithm-qrdecode
>     * [new] algorithm-speech_recognition
>     * [new] netProtocol-mqtt
>
> 2025-09-09 :
> * Release EASY-EAI-Toolkit-1126B-0.0.1
> * update easyeai-api
>     * common_api
>         * [remove] gst_opt
>         * [remove] http
>         * [update] log_manager
>         * [remove] modbus
>         * [remove] rk_mpi
>     * netProtocol_api
>         * [new] http
>         * [new] modbus
>     * media_api
>         * [new] gst_opt
>         * [new] rk_mpi
>         * [new] rga
> * update Demo
>     * [rename] netProtocol-http
>     * [rename] netProtocol-modbus
> * update Solution
>     * [new] rtspMulitPlayer
>
> 2025-08-05 :
> * Release EASY-EAI-Toolkit-1126B-0.0.0
> * update easyeai-api
>     * common_api
>         * [new] base64
>         * [new] font_engine
>         * [new] gst_opt
>         * [new] http
>         * [new] ini_wrapper
>         * [new] ipc
>         * [new] json
>         * [new] log_manager
>         * [new] modbus
>         * [new] qrcode
>         * [new] rk_mpi
>         * [new] system_opt
> * update Demo
>     * [new] common-base64
>     * [new] common-font_engine
>     * [new] common-http
>     * [new] common-ini
>     * [new] common-modbus
>     * [new] common-qrcode
>     * [new] common-system_opt
> * update Solution
>     * [new] rtspIPCamera
>
> 2025-08-05 : 
> * create this project