#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/mman.h>

#include "rga_wrapper.h"
#include "display.h"

#define IMAGE_PATH "720X1280.bgr"
#define IMG_WIDTH  720
#define IMG_HEIGHT 1280
#define IMG_BPP    3
#define IMAGE_SIZE ((size_t)IMG_WIDTH * IMG_HEIGHT * IMG_BPP)

/* 读取固定的BGR测试图像，成功返回已分配缓冲区，失败返回NULL */
static char *load_test_image(size_t *out_size)
{
    char *pbuf = (char *)malloc(IMAGE_SIZE);
    if (!pbuf) {
        printf("malloc error: %s, %d\n", __func__, __LINE__);
        return NULL;
    }

    FILE *fp = fopen(IMAGE_PATH, "r");
    if (!fp) {
        printf("fopen error: %s, %d\n", __func__, __LINE__);
        free(pbuf);
        return NULL;
    }

    int ret = fread(pbuf, 1, IMAGE_SIZE, fp);
    fclose(fp);
    if (ret != (int)IMAGE_SIZE) {
        printf("fread error: %s, %d\n", __func__, __LINE__);
        free(pbuf);
        return NULL;
    }

    if (out_size) {
        *out_size = IMAGE_SIZE;
    }
    return pbuf;
}

/* BGR888 -> BGRX8888，转换到 DMA-BUF 供 display 直接送显 */
static int prepare_display_buffer(const char *img, int *dmabuf_fd, void **buf_map, size_t *buf_size)
{
    size_t size = (size_t)IMG_WIDTH * IMG_HEIGHT * 4;

    if (0 != alloc_dmabuf(size, dmabuf_fd, buf_map)) {
        printf("alloc_dmabuf error: %s, %d\n", __func__, __LINE__);
        return -1;
    }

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
    dst.width = IMG_WIDTH;
    dst.height = IMG_HEIGHT;
    dst.hor_stride = IMG_WIDTH;
    dst.ver_stride = IMG_HEIGHT;
    dst.fd = *dmabuf_fd;
    dst.pBuf = *buf_map;

    if (0 != srcImg_ConvertTo_dstImg(&dst, &src)) {
        printf("srcImg_ConvertTo_dstImg error: %s, %d\n", __func__, __LINE__);
        munmap(*buf_map, size);
        close(*dmabuf_fd);
        *dmabuf_fd = -1;
        return -1;
    }

    *buf_size = size;
    return 0;
}

int main(int argc, char *argv[])
{
    if (0 != display_overlay_init()) {
        fprintf(stderr, "display overlay初始化失败\n");
        return -2;
    }
    printf("成功初始化display overlay层，正在显示BGR测试图像...\n");

    // 加载图像数据
    size_t image_size = 0;
    char *pbuf = load_test_image(&image_size);
    if (!pbuf) {
        display_overlay_uninit();
        return -1;
    }

    // BGR888 转换为送显格式（BGRX8888）并放入 DMA-BUF
    int dmabuf_fd = -1;
    void *buf_map = NULL;
    size_t buf_size = 0;
    if (0 != prepare_display_buffer(pbuf, &dmabuf_fd, &buf_map, &buf_size)) {
        free(pbuf);
        display_overlay_uninit();
        return -1;
    }
    free(pbuf);

    // 把图像显示在overlay层[采用拉伸缩放铺满整屏]
    if (0 != display_overlay_commit(dmabuf_fd, IMG_WIDTH, IMG_HEIGHT,
                                    DISPLAY_FMT_XRGB8888, IMG_WIDTH * 4)) {
        fprintf(stderr, "display_overlay_commit failed\n");
    }
    printf("按Ctrl+C退出\n");

    // 保持显示
    while (1) {
        // 可以考虑在这里更新图像内容
        sleep(1);
    }

    display_overlay_uninit();
    munmap(buf_map, buf_size);
    close(dmabuf_fd);

    return 0;
}
