#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/mman.h>

#include "rga_wrapper.h"
#include "display_pro.h"

#define IMAGE_PATH "720X1280.bgr"
#define IMG_WIDTH  720
#define IMG_HEIGHT 1280
#define IMG_BPP    3
#define IMAGE_SIZE ((size_t)IMG_WIDTH * IMG_HEIGHT * IMG_BPP)

#define NUM_WINDOWS 3
#define WIN_WIDTH   360
#define WIN_HEIGHT  640

/* 读取 720X1280 BGR888 测试图到 CPU 缓冲区 */
static char *load_test_image(size_t *out_size)
{
    char *pbuf = (char *)malloc(IMAGE_SIZE);
    if (!pbuf) {
        fprintf(stderr, "malloc failed (%zu bytes)\n", IMAGE_SIZE);
        return NULL;
    }

    FILE *fp = fopen(IMAGE_PATH, "rb");
    if (!fp) {
        perror(IMAGE_PATH);
        free(pbuf);
        return NULL;
    }

    if (fread(pbuf, 1, IMAGE_SIZE, fp) != IMAGE_SIZE) {
        fprintf(stderr, "fread %s: expected %zu bytes\n", IMAGE_PATH, IMAGE_SIZE);
        fclose(fp);
        free(pbuf);
        return NULL;
    }
    fclose(fp);

    if (out_size)
        *out_size = IMAGE_SIZE;
    return pbuf;
}

/* 用 RGA 把整幅 BGR888 缩放成窗口大小的 BGRX8888，写入显示缓冲区。
 * 本平台 primary 图层不支持缩小，窗口缩放必须预先在 RGA 完成。 */
static int scale_image_to_buffer(const char *img, int buffer_handle)
{
    DispBufferInfo_t info;
    if (0 != disp_get_buffer_info(buffer_handle, &info))
        return -1;

    Image src, dst;
    memset(&src, 0, sizeof(src));
    memset(&dst, 0, sizeof(dst));
    src.fmt = RK_FORMAT_BGR_888;
    src.width = IMG_WIDTH;
    src.height = IMG_HEIGHT;
    src.hor_stride = IMG_WIDTH;
    src.ver_stride = IMG_HEIGHT;
    src.fd = -1;
    src.pBuf = (void *)img;

    dst.fmt = RK_FORMAT_BGRX_8888;
    dst.width = WIN_WIDTH;
    dst.height = WIN_HEIGHT;
    dst.hor_stride = info.fbStride / 4;
    dst.ver_stride = WIN_HEIGHT;
    dst.fd = info.dmabuf_fd;
    dst.pBuf = info.pFramebuffer;

    return srcImg_ConvertTo_dstImg(&dst, &src);
}

static int plane_has_format(const DispPlane_t *plane, DispPixFmt_t fmt)
{
    for (int i = 0; i < plane->formatCount; i++) {
        if (plane->formats[i] == fmt)
            return 1;
    }
    return 0;
}

/* 选择第一个可用连接器（已连接、有有效模式且分配到 CRTC） */
static int select_connector(const DispDev_t *dev)
{
    for (int i = 0; i < dev->connectorCount; i++) {
        if (dev->connectors[i].enabled)
            return i;
    }
    return -1;
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;

    int ret = -1;
    char *pbuf = NULL;
    int plane_handles[NUM_WINDOWS];
    int buf_handles[NUM_WINDOWS];
    DispDev_t dev;

    for (int i = 0; i < NUM_WINDOWS; i++) {
        plane_handles[i] = -1;
        buf_handles[i] = -1;
    }
    memset(&dev, 0, sizeof(dev));

    // 1.提前加载测试图像
    pbuf = load_test_image(NULL);
    if (!pbuf)
        goto exit;

    // 2.初始化 DRM 显示设备，枚举连接器及其可用图层
    if (0 != disp_init(&dev)) {
        fprintf(stderr, "disp_init failed\n");
        goto exit;
    }

    int conn_index = select_connector(&dev);
    if (conn_index < 0) {
        fprintf(stderr, "no usable connector\n");
        goto exit2;
    }
    fprintf(stderr, "connector #%d: %dx%d@%d, planes=%d\n",
            conn_index,
            dev.connectors[conn_index].screenWidth,
            dev.connectors[conn_index].screenHeight,
            dev.connectors[conn_index].screenRefresh,
            dev.connectors[conn_index].planeCount);

    // 3.每个窗口占用一个图层：先按窗口大小申请缓冲区并缩放图像，再按 1:1 提交
    int plane_count = 0;
    for (int i = 0; i < dev.connectors[conn_index].planeCount && plane_count < NUM_WINDOWS; i++) {
        const DispPlane_t *plane = &dev.connectors[conn_index].planes[i];
        if (plane->type == DISP_PLANE_TYPE_CURSOR)
            continue;
        if (!plane_has_format(plane, DISP_PIX_FMT_XRGB8888))
            continue;

        int handle = disp_init_planes(dev.connectors[conn_index].index, plane->id);
        if (handle < 0) {
            fprintf(stderr, "disp_init_planes(id=%u) failed\n", plane->id);
            continue;
        }

        int win_x, win_y;
        if (plane_count == 0) {
            win_x = 300;
            win_y = 400;
        } else if (plane_count == 1) {
            win_x = 200;
            win_y = 150;
        } else {
            win_x = 50;
            win_y = 300;
        }

        int buffer = disp_alloc_buffer(WIN_WIDTH, WIN_HEIGHT, DISP_PIX_FMT_XRGB8888);
        if (buffer < 0) {
            fprintf(stderr, "disp_alloc_buffer failed\n");
            disp_uninit_planes(handle);
            continue;
        }
        if (0 != scale_image_to_buffer(pbuf, buffer)) {
            fprintf(stderr, "scale image to window failed\n");
            disp_free_buffer(buffer);
            disp_uninit_planes(handle);
            continue;
        }

        disp_plane_set_zpos(handle, (uint32_t)plane_count);
        disp_plane_set_src_region(handle, 0, 0, WIN_WIDTH, WIN_HEIGHT);
        disp_plane_set_crtc_region(handle, win_x, win_y, WIN_WIDTH, WIN_HEIGHT);
        plane_handles[plane_count] = handle;
        buf_handles[plane_count] = buffer;
        plane_count++;
    }
    if (plane_count <= 0) {
        fprintf(stderr, "no usable XRGB8888 plane\n");
        goto exit2;
    }
    fprintf(stderr, "using %d plane(s)\n", plane_count);

    // 4.一次提交让所有图层在同一 vsync 切换，确认叠放顺序按 zpos 生效
    if (0 != disp_commit_multi(plane_handles, buf_handles, plane_count, 0))
        fprintf(stderr, "disp_commit_multi failed (errno=%d)\n", errno);
    else
        ret = 0;

    printf("按 Ctrl+C 退出\n");
    while (1) {
        sleep(1);
    }

exit2:
    for (int i = 0; i < NUM_WINDOWS; i++) {
        if (buf_handles[i] >= 0)
            disp_free_buffer(buf_handles[i]);
        if (plane_handles[i] >= 0)
            disp_uninit_planes(plane_handles[i]);
    }
    disp_uninit(&dev);
exit:
    free(pbuf);
    return ret;
}
