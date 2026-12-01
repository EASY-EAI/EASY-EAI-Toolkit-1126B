#ifndef __RK_CAPTURER_H__
#define __RK_CAPTURER_H__

#include <stdint.h>
#include <stdbool.h>
#include <string>
#include <pthread.h>

#include "frameTypes.h"

class RkCapturer
{
public:
    RkCapturer(const std::string &device, int width, int height,
               int framerate, const std::string &fmt = "h264");
    ~RkCapturer();

    /* 设置帧回调 */
    void setFrameCallback(FrameCallback cb, void *userData);

    /* 启动采集编码 */
    int start();

    /* 停止采集编码 */
    void stop();

    /* 是否正在运行 */
    bool isRunning() const { return mRunning; }

private:
    std::string   mDevice;
    int           mWidth;
    int           mHeight;
    int           mFramerate;
    std::string   mFmt;
    FrameCallback mCb;
    void         *mUserData;

    pthread_t     mStreamTid;
    volatile bool mRunning;

    int mDevId;    /* VI device ID  */
    int mPipeId;   /* VI pipe ID    */
    int mChnId;    /* VI channel ID */
    int mVencChn;  /* VENC channel  */

    bool mSysInited;       /* 是否由本模块初始化了 RK_MPI_SYS */
    bool mViDevEnabled;    /* VI dev 是否已使能 */
    bool mViChnEnabled;    /* VI chn 是否已使能 */
    bool mVencCreated;     /* VENC 是否已创建 */
    bool mBound;           /* VI→VENC 是否已绑定 */

    int viInit();
    int vencInit();
    int bindViVenc();
    void cleanup();

    static void *streamThread(void *para);
};

#endif /* __RK_CAPTURER_H__ */
