//=====================  C++  =====================
#include <string>
#include <list>
//=====================   C   =====================
#include <stdio.h>
#include <sys/mman.h>
#include <unistd.h>

#include "system.h"
//=====================  PRJ  =====================
#include "system_opt.h"
#include "rga_wrapper.h"
#include "display_pro.h"
#include "analyzer.h"

using namespace cv;


static Scalar colorArray[10]={
    Scalar(0, 0, 255, 255),
    Scalar(0, 255, 0, 255),
    Scalar(139,0,0,255),
    Scalar(0,100,0,255),
    Scalar(0,139,139,255),
    Scalar(0,206,209,255),
    Scalar(255,127,0,255),
    Scalar(72,61,139,255),
    Scalar(0,255,0,255),
    Scalar(0,0,255,255),
};

/**
 * 用一次 RGA blit 完成 270° 旋转 + 缩放到窗口 + BGR888→BGRA，直接写进画布窗口区域。
 * src 是 VI 帧经 RGA 转出的 BGR888 dma-buf，dst 是整屏画布 dma-buf。
 */
static bool rgaBlitToWindow(int srcFd, int srcW, int srcH,
                            int dstFd, int dstW, int dstH, const Rect &rect)
{
    rga_info_t src, dst;

    memset(&src, 0, sizeof(rga_info_t));
    src.fd = srcFd;
    src.mmuFlag = 1;
    src.rotation = HAL_TRANSFORM_ROT_270;
    rga_set_rect(&src.rect, 0, 0, srcW, srcH, srcW, srcH, RK_FORMAT_BGR_888);

    memset(&dst, 0, sizeof(rga_info_t));
    dst.fd = dstFd;
    dst.mmuFlag = 1;
    rga_set_rect(&dst.rect, rect.x, rect.y, rect.width, rect.height,
                 dstW, dstH, RK_FORMAT_BGRA_8888);

    return 0 == c_RkRgaBlit(&src, &dst, NULL);
}

/**
 * 在画布窗口区域上绘制算法结果。源图先做 90° 逆时针旋转再缩放到窗口，
 * 因此框坐标按 (x, y) -> (y, W-1-x) 变换后再乘缩放比例。
 */
static void paint_algorithm_result(Mat &canvas, const Rect &rect,
                                   ChnResult_t result, int srcW, int srcH)
{
    if (srcW <= 0 || srcH <= 0) {
        return;
    }

    const double sx = (double)rect.width / (double)srcH;
    const double sy = (double)rect.height / (double)srcW;
    char text[256];

    for (int algoIndex = 0; algoIndex < ALGOMAXNUM; algoIndex++) {
        for (int j = 0; j < result.algoRes[algoIndex].resNumber; j++) {
            detect_result_t *det_result = &(result.algoRes[algoIndex].detect_Group.results[j]);
            if (det_result->prop < 0.4) {
                continue;
            }

            cv::Point p1(rect.x + (int)lround(det_result->box.top * sx),
                         rect.y + (int)lround((srcW - 1 - det_result->box.left) * sy));
            cv::Point p2(rect.x + (int)lround(det_result->box.bottom * sx),
                         rect.y + (int)lround((srcW - 1 - det_result->box.right) * sy));

            rectangle(canvas, p1, p2, colorArray[j % 10], 2);

            sprintf(text, "%s %.1f%%", det_result->name, det_result->prop * 100);
            putText(canvas, text, cv::Point(p1.x, p1.y - 4),
                    FONT_HERSHEY_SIMPLEX, 0.5, Scalar(255, 255, 255, 255), 1, 8);
        }
    }
}


class Analyzer
{
public:
	Analyzer(int32_t maxChn);
	~Analyzer();

    static Analyzer *instance() { return m_pSelf; }
    static void createAnalyzer(int32_t maxChn);

    // --视频资源处理
    // 1.更新某路[视频]通道图像数据
    int32_t upDateVideoChannel(int chnId, char *imgData, ImgDesc_t imgDesc);
    // 2.取某路[视频]通道图像数据地址
    vChnObject *getVideoChnObject(int chnId);
    uint8_t* videoChannelData(vChnObject *pVideoObj, int &width, int &height);
    // 3.取某路[视频]通道的分析结果
    int32_t videoChannelAnalyRes(int chnId);

    // --音频资源处理
    // 1.更新某路[音频]通道数据
    // 2.取某路[音频]通道数据地址
    // 3.取某路[音频]通道的分析结果


    bool mAnalyzeThreadWorking;
    bool mDisplayThreadWorking;
    pthread_mutex_t mVideoChnLock;
    //pthread_mutex_t mAudioChnLock;
    int32_t mMaxChnNum;
protected:
    vChnObject *createVideoChnObject(int32_t chnId, int32_t imgWidth, int32_t imgHeight);
    int32_t releaseVideoChnObject(vChnObject *pObj);
    int32_t delAllVideoChannel();

    //aChnObject *searchAudioChnObject(int chnId);
    //aChnObject *createAudioChnObject();
    //int32_t releaseAudioChnObject(aChnObject *pObj);
    //int32_t delAllAudioChannel();


private:
    static Analyzer *m_pSelf;

    // 解码器输出数据 - RGB格式
	std::list<vChnObject*> m_VideoChannellist;
	//std::list<aChnObject*> m_MediaAudioChannellist;

	pthread_t mAnalyzeTid;
	pthread_t mDisplayTid;
};

static void *imgAnalyze_thread(void *para)
{
    Analyzer *pSelf = (Analyzer *)para;

    int chnId = 0;
    Mat image;
    ChnResult_t result;
    pSelf->mAnalyzeThreadWorking = true;
    while(1){
        if(!pSelf->mAnalyzeThreadWorking){
            msleep(5);
            break;
        }

        if(NULL == pSelf){
            msleep(5);
            break;
        }

        vChnObject *pVideoObj = pSelf->getVideoChnObject(chnId);
        if(pVideoObj){
            // 取出待分析图像
            pthread_rwlock_rdlock(&pVideoObj->imgLock);
            pVideoObj->image.copyTo(image);
            pthread_rwlock_unlock(&pVideoObj->imgLock);

            // 此步骤操作会比较耗时，因此在给pVideoObj->chnResult赋值时需要重新判断pVideoObj是否存在
            result = algorithm_process(chnId, image);
        }
        pVideoObj = pSelf->getVideoChnObject(chnId);
        if(pVideoObj){
            // 其实这里还是有可能会在切(不同分辨率)流时，会导致应用崩溃
            memcpy(&pVideoObj->chnResult, &result, sizeof(ChnResult_t));
        }

        chnId++;
        chnId%=pSelf->mMaxChnNum;
        msleep(20);
    }

    pthread_exit(NULL);
}

typedef struct {
    DispDev_t dev;
    int connIndex;
    int planeHandle;
    int screenWidth;
    int screenHeight;
    int bufHandle;
    int bufFd;
    void *bufMap;
    size_t bufSize;
} DisplayCtx_t;

static int initDisplay(DisplayCtx_t *ctx)
{
    memset(ctx, 0, sizeof(*ctx));
    ctx->connIndex = -1;
    ctx->planeHandle = -1;
    ctx->bufHandle = -1;
    ctx->bufFd = -1;

    if (0 != disp_init(&ctx->dev)) {
        fprintf(stderr, "disp_init failed\n");
        return -1;
    }

    // 与 display_primary_init 的选择策略一致：第一个可用连接器的 primary 图层
    int planeId = 0;
    for (int i = 0; i < ctx->dev.connectorCount && ctx->connIndex < 0; i++) {
        if (!ctx->dev.connectors[i].enabled)
            continue;
        for (int p = 0; p < ctx->dev.connectors[i].planeCount; p++) {
            if (ctx->dev.connectors[i].planes[p].type == DISP_PLANE_TYPE_PRIMARY) {
                ctx->connIndex = i;
                planeId = ctx->dev.connectors[i].planes[p].id;
                break;
            }
        }
    }
    if (ctx->connIndex < 0) {
        fprintf(stderr, "no usable connector with primary plane\n");
        disp_uninit(&ctx->dev);
        return -1;
    }

    ctx->planeHandle = disp_init_planes(ctx->dev.connectors[ctx->connIndex].index, planeId);
    if (ctx->planeHandle < 0) {
        fprintf(stderr, "disp_init_planes failed\n");
        disp_uninit(&ctx->dev);
        return -1;
    }

    ctx->screenWidth = ctx->dev.connectors[ctx->connIndex].screenWidth;
    ctx->screenHeight = ctx->dev.connectors[ctx->connIndex].screenHeight;

    ctx->bufSize = (size_t)ctx->screenWidth * ctx->screenHeight * 4;
    if (0 != alloc_dmabuf(ctx->bufSize, &ctx->bufFd, &ctx->bufMap)) {
        fprintf(stderr, "alloc_dmabuf failed (%zu bytes)\n", ctx->bufSize);
        disp_uninit_planes(ctx->planeHandle);
        disp_uninit(&ctx->dev);
        return -1;
    }

    /*
     * 显示缓冲区只登记一次并保持存活：display_primary_commit 每帧导入后立即
     * 释放 framebuffer，本平台上会导致图层被摘下（画面不可见），因此直接用
     * display_pro 的常驻导入接口。
     */
    DispImportDesc_t desc;
    memset(&desc, 0, sizeof(desc));
    desc.dmabuf_fd = ctx->bufFd;
    desc.width = ctx->screenWidth;
    desc.height = ctx->screenHeight;
    desc.format = DISP_PIX_FMT_XRGB8888;
    desc.pitches[0] = (uint32_t)ctx->screenWidth * 4;
    ctx->bufHandle = disp_import_dmabuf(&desc);
    if (ctx->bufHandle < 0) {
        fprintf(stderr, "disp_import_dmabuf failed\n");
        munmap(ctx->bufMap, ctx->bufSize);
        close(ctx->bufFd);
        disp_uninit_planes(ctx->planeHandle);
        disp_uninit(&ctx->dev);
        return -1;
    }

    disp_plane_set_zpos(ctx->planeHandle, 0);
    disp_plane_set_src_region(ctx->planeHandle, 0, 0, ctx->screenWidth, ctx->screenHeight);
    disp_plane_set_crtc_region(ctx->planeHandle, 0, 0, ctx->screenWidth, ctx->screenHeight);
    return 0;
}

static void releaseDisplay(DisplayCtx_t *ctx)
{
    if (ctx->bufHandle >= 0)
        disp_free_buffer(ctx->bufHandle);
    if (ctx->bufFd >= 0) {
        munmap(ctx->bufMap, ctx->bufSize);
        close(ctx->bufFd);
    }
    if (ctx->planeHandle >= 0)
        disp_uninit_planes(ctx->planeHandle);
    disp_uninit(&ctx->dev);

    memset(ctx, 0, sizeof(*ctx));
    ctx->connIndex = -1;
    ctx->planeHandle = -1;
    ctx->bufHandle = -1;
    ctx->bufFd = -1;
}

static void *imgDisplay_thread(void *para)
{
    Analyzer *pSelf = (Analyzer *)para;

    DisplayCtx_t ctx;
    if (0 != initDisplay(&ctx))
        pthread_exit(NULL);

    // --无信号通道显示内容
    Mat noSignal_img = imread("./noSignal.jpg", 1);

    // 2x2 宫格布局
    const int cols = 2, rows = 2;
    int win_width = ctx.screenWidth / cols;
    int win_height = ctx.screenHeight / rows;
    Mat canvas(ctx.screenHeight, ctx.screenWidth, CV_8UC4, ctx.bufMap);

    /* 无信号图案只在启动时缩放到窗口尺寸一次，运行期仅做一次贴图 */
    Mat noSignal_win;
    if (!noSignal_img.empty()) {
        Mat rotated, scaled;
        cv::rotate(noSignal_img, rotated, cv::ROTATE_90_COUNTERCLOCKWISE);
        cv::resize(rotated, scaled, Size(win_width, win_height), 0, 0, INTER_LINEAR);
        cv::cvtColor(scaled, noSignal_win, COLOR_BGR2BGRA);
    }

    const int maxChn = pSelf->mMaxChnNum < 32 ? pSelf->mMaxChnNum : 32;
    bool chnHadVideo[32] = {false};

    /* 背景只在启动时画一次，之后每帧只覆盖有视频的窗口 */
    canvas.setTo(Scalar(0, 0, 0, 0));
    if (!noSignal_win.empty()) {
        for (int chnId = 0; chnId < maxChn; chnId++) {
            int win_x = (chnId % cols) * win_width;
            int win_y = (chnId / cols) * win_height;
            if (win_x + win_width > ctx.screenWidth || win_y + win_height > ctx.screenHeight)
                break;
            noSignal_win.copyTo(canvas(Rect(win_x, win_y, win_width, win_height)));
        }
    }

    pSelf->mDisplayThreadWorking = true;
    while(1){
        if(!pSelf->mDisplayThreadWorking){
            msleep(5);
            break;
        }

        if(NULL == pSelf){
            msleep(5);
            break;
        }

        for(int chnId = 0; chnId < maxChn; chnId++){
            int win_x = (chnId % cols) * win_width;
            int win_y = (chnId / cols) * win_height;
            if (win_x + win_width > ctx.screenWidth || win_y + win_height > ctx.screenHeight)
                break;

            Rect rect(win_x, win_y, win_width, win_height);
            vChnObject *pVideoObj = pSelf->getVideoChnObject(chnId);
            if(pVideoObj){
                ChnResult_t result;
                int srcW = 0, srcH = 0, srcFd = -1;
                pthread_rwlock_rdlock(&pVideoObj->imgLock);
                srcW = pVideoObj->image.cols;
                srcH = pVideoObj->image.rows;
                srcFd = pVideoObj->dma.fd;
                memcpy(&result, &pVideoObj->chnResult, sizeof(ChnResult_t));
                pthread_rwlock_unlock(&pVideoObj->imgLock);

                if (srcFd < 0 || !rgaBlitToWindow(srcFd, srcW, srcH,
                                                 ctx.bufFd, ctx.screenWidth, ctx.screenHeight, rect)) {
                    static bool logOnce = false;
                    if (!logOnce) {
                        fprintf(stderr, "rga blit to window failed\n");
                        logOnce = true;
                    }
                }
                paint_algorithm_result(canvas, rect, result, srcW, srcH);
                chnHadVideo[chnId] = true;
            }else if(chnHadVideo[chnId]){
                /* 该通道掉线，恢复成背景 */
                if (!noSignal_win.empty())
                    noSignal_win.copyTo(canvas(rect));
                else
                    canvas(rect).setTo(Scalar(0, 0, 0, 0));
                chnHadVideo[chnId] = false;
            }
        }

        dma_sync_cpu_to_device(ctx.bufFd);
        if (0 != disp_commit(ctx.planeHandle, ctx.bufHandle))
            fprintf(stderr, "disp_commit failed\n");

        msleep(15);
    }

    releaseDisplay(&ctx);

    pthread_exit(NULL);
}

Analyzer *Analyzer::m_pSelf = NULL;
Analyzer::Analyzer(int32_t maxChn) :
    mAnalyzeThreadWorking(false),
    mDisplayThreadWorking(false),
    mMaxChnNum(maxChn)
{
    //rga_init();

    /*初始化通道锁*/
    pthread_mutex_init(&mVideoChnLock, NULL);
    //pthread_mutex_init(&mAudioChnLock, NULL);

    /*创建线程*/
    if(0 != CreateJoinThread(imgAnalyze_thread, this, &mAnalyzeTid)){
        return ;
    }

    if(0 != CreateJoinThread(imgDisplay_thread, this, &mDisplayTid)){
        return ;
    }
}
Analyzer::~Analyzer()
{
    /*回收线程*/
    // 1，等待取流线程跑起来
    int timeOut_ms = 1000; //设置n(ms)超时，超时就不等了
    while(1){
        if(((true == mDisplayThreadWorking)&&(true == mAnalyzeThreadWorking))||(timeOut_ms <= 0)){
            break;
        }
        timeOut_ms--;
        usleep(1000);
    }
    // 2，退出线程并等待其结束
    mAnalyzeThreadWorking = false;
    // --[等待分析线程结束]--
    while(1) {
        usleep(20*1000);
        int32_t exitCode = pthread_join(mAnalyzeTid, NULL);
        if(0 == exitCode){
            break;
        }else if(0 != exitCode){
            switch (exitCode) {
                case ESRCH:  // 没有找到线程ID
                    fprintf(stderr, "imgAnalyze_thread exit: No thread with the given ID was found.\n");
                    break;
                case EINVAL: // 线程不可连接或已经有其他线程在等待它
                    fprintf(stderr, "imgAnalyze_thread exit: Thread is detached or already being waited on.\n");
                    break;
                case EDEADLK: // 死锁 - 线程尝试join自己
                    fprintf(stderr, "imgAnalyze_thread exit: Deadlock detected - thread is trying to join itself.\n");
                    break;
            }
            continue;
        }
    }
    mDisplayThreadWorking = false;
    // --[等待显示线程结束]--
    while(1) {
        usleep(20*1000);
        int32_t exitCode = pthread_join(mDisplayTid, NULL);
        if(0 == exitCode){
            break;
        }else if(0 != exitCode){
            switch (exitCode) {
                case ESRCH:  // 没有找到线程ID
                    fprintf(stderr, "imgDisplay_thread exit: No thread with the given ID was found.\n");
                    break;
                case EINVAL: // 线程不可连接或已经有其他线程在等待它
                    fprintf(stderr, "imgDisplay_thread exit: Thread is detached or already being waited on.\n");
                    break;
                case EDEADLK: // 死锁 - 线程尝试join自己
                    fprintf(stderr, "imgDisplay_thread exit: Deadlock detected - thread is trying to join itself.\n");
                    break;
            }
            continue;
        }
    }

    /*回收视频资源*/
    delAllVideoChannel();
    pthread_mutex_destroy(&mVideoChnLock);

    /*回收音频资源*/
    //delAllAudioChannel();
    //pthread_mutex_destroy(&mAudioChnLock);

    //rga_unInit();
}
void Analyzer::createAnalyzer(int32_t maxChn)
{
    if(m_pSelf == NULL) {
        m_pSelf = new Analyzer(maxChn);
   }
}

int32_t Analyzer::upDateVideoChannel(int chnId, char *imgData, ImgDesc_t imgDesc)
{
    if(chnId < 0)
        return -1;

    pthread_mutex_lock(&mVideoChnLock);
    vChnObject* targetObj = nullptr;
    for (auto it = m_VideoChannellist.begin(); it != m_VideoChannellist.end(); ++it) {
        // 找到目标对象
        if ((*it)->chnId == chnId) {
            targetObj = *it;

            // 图像信息改变，销毁原来图像缓存
            if((targetObj->image.cols != imgDesc.width)||(targetObj->image.rows != imgDesc.height)){
                if(0 == releaseVideoChnObject(targetObj)){
                    // 从链表中移除chnObj
                    it = m_VideoChannellist.erase(it);
                }else{
                    pthread_mutex_unlock(&mVideoChnLock);
                    return -2;
                }
            }

            break;
        }
    }

    // 需要创建一个[视频]通道对象
    if (!targetObj) {
        targetObj = createVideoChnObject(chnId, imgDesc.width, imgDesc.height);
        if(!targetObj)
            return -3;

        m_VideoChannellist.push_back(targetObj);
    }
    pthread_mutex_unlock(&mVideoChnLock);

    // 更新[视频]通道图像数据
    Image srcImage, dstImage;
    memset(&srcImage, 0, sizeof(srcImage));
    memset(&dstImage, 0, sizeof(dstImage));

    srcImage.fmt = rgaFmt(imgDesc.fmt);
    srcImage.width = imgDesc.width;
    srcImage.height = imgDesc.height;
    srcImage.hor_stride = imgDesc.horStride;
    srcImage.ver_stride = imgDesc.verStride;
    srcImage.rotation = HAL_TRANSFORM_ROT_0;
    srcImage.pBuf = imgData;

    dstImage.fmt = RK_FORMAT_BGR_888;
    dstImage.width = targetObj->image.cols;
    dstImage.height = targetObj->image.rows;
    dstImage.hor_stride = targetObj->image.cols;
    dstImage.ver_stride = targetObj->image.rows;
    dstImage.rotation = HAL_TRANSFORM_ROT_0;
    dstImage.fd = targetObj->dma.fd;
    dstImage.pBuf = (void *)targetObj->dma.pBuffer;

    pthread_rwlock_wrlock(&targetObj->imgLock);
    srcImg_ConvertTo_dstImg(&dstImage, &srcImage);
    pthread_rwlock_unlock(&targetObj->imgLock);
    return 0;
}

vChnObject *Analyzer::getVideoChnObject(int chnId)
{
    if(chnId < 0)
        return NULL;

    vChnObject* targetObj = nullptr;
    pthread_mutex_lock(&mVideoChnLock);
    for (auto it = m_VideoChannellist.begin(); it != m_VideoChannellist.end(); ++it) {
        // 找到目标对象
        if ((*it)->chnId == chnId) {
            targetObj = *it;
            break;
        }
    }
    pthread_mutex_unlock(&mVideoChnLock);

    return targetObj;
}


vChnObject *Analyzer::createVideoChnObject(int32_t chnId, int32_t imgWidth, int32_t imgHeight)
{
    vChnObject *newChnObj = new vChnObject;
    if (!newChnObj) {
        return NULL;
    }

    pthread_rwlock_init(&newChnObj->imgLock, nullptr);

    newChnObj->dma.pBuffer = NULL;
    newChnObj->dma.fd = -1;
    newChnObj->dma.size = imgWidth * imgHeight * 3;

    if (alloc_dmabuf((size_t)newChnObj->dma.size, &newChnObj->dma.fd, &newChnObj->dma.pBuffer) != 0) {
        fprintf(stderr, "alloc_dmabuf failed (%d bytes)\n", newChnObj->dma.size);
        pthread_rwlock_destroy(&newChnObj->imgLock);
        delete newChnObj;
        return NULL;
    }

    newChnObj->chnId = chnId;
    /* Mat 复用 dma-buf mmap 内存，与 RGA importbuffer_fd 等一致 */
    newChnObj->image = Mat(imgHeight, imgWidth, CV_8UC3, newChnObj->dma.pBuffer);
    newChnObj->image.setTo(Scalar(0, 255, 0));

    memset(&newChnObj->chnResult, 0, sizeof(ChnResult_t));
    return newChnObj;
}


int32_t Analyzer::releaseVideoChnObject(vChnObject *pObj)
{
    if(NULL == pObj)
        return -1;

    // 1. 销毁Mat资源（OpenCV会自动管理）和dma内存
    pthread_rwlock_wrlock(&pObj->imgLock);
    pObj->image.release();
    if (pObj->dma.pBuffer && pObj->dma.size > 0) {
        munmap(pObj->dma.pBuffer, pObj->dma.size);
        pObj->dma.pBuffer = NULL;
        pObj->dma.size = 0;
        close(pObj->dma.fd);
    }
    pthread_rwlock_unlock(&pObj->imgLock);

    // 2. 销毁读写锁
    pthread_rwlock_destroy(&pObj->imgLock);

    // 3. 销毁通道对象
    delete pObj;

    return 0;
}

int32_t Analyzer::delAllVideoChannel()
{
    pthread_mutex_lock(&mVideoChnLock);
    for (auto it = m_VideoChannellist.begin(); it != m_VideoChannellist.end(); ++it) {
        if(0 == releaseVideoChnObject(*it)){
            it = m_VideoChannellist.erase(it);
        }
    }
    pthread_mutex_unlock(&mVideoChnLock);
    return 0;
}


int analyzer_init(int32_t maxChn)
{
    // 创建图像分析器
    Analyzer::createAnalyzer(maxChn);

    // 模型初始化
    algorithm_init();

    return 0;
}

void analyzer_exit()
{
    Analyzer *pAnalyzer = Analyzer::instance();
    if(pAnalyzer){
        delete pAnalyzer;
    }

    // 模型初始化
    algorithm_unInit();
}

int videoOutHandle(char *imgData, ImgDesc_t imgDesc)
{
    Analyzer *pAnalyzer = Analyzer::instance();

    if(pAnalyzer){
        pAnalyzer->upDateVideoChannel(imgDesc.chnId, imgData, imgDesc);
    }

    return 0;
}
