#ifndef __FILE_CAPTURER_H__
#define __FILE_CAPTURER_H__

#include <stdint.h>
#include <stdbool.h>
#include <string>
#include <vector>
#include <pthread.h>

#include "frameTypes.h"     /* 复用 FrameDesc_t / FrameCallback 类型定义 */

class FileCapturer
{
public:
    FileCapturer(const std::string &filePath, int framerate,
                 const std::string &fmt = "h264");
    ~FileCapturer();

    /* 设置帧回调（与 RkCapturer 接口一致） */
    void setFrameCallback(FrameCallback cb, void *userData);

    /* 启动读取线程（读取文件 + 解析 + 循环回调） */
    int start();

    /* 停止读取线程 */
    void stop();

    /* 是否正在运行 */
    bool isRunning() const { return mRunning; }

    /* 获取已解析的帧数 */
    size_t frameCount() const { return mFrames.size(); }

private:
    std::string      mFilePath;
    int              mFramerate;
    std::string      mFmt;
    FrameCallback    mCb;
    void            *mUserData;

    pthread_t        mThread;
    volatile bool    mRunning;

    /* 解析后的 Access Unit 列表 */
    std::vector<std::vector<uint8_t> > mFrames;

    /* 读取文件并解析 */
    int loadFile();

    /* AnnexB 码流解析 → Access Unit 列表 */
    int parseAnnexB(const uint8_t *data, size_t size);

    /* 读取线程入口 */
    static void *readThread(void *para);
};

#endif /* __FILE_CAPTURER_H__ */
