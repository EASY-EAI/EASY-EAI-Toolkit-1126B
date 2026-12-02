//=====================  C++  =====================
#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
//======================  C  ======================
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
//=====================  PRJ  =====================
#include "capturer/capturer.h"
#include "analyzer/analyzer.h"

#define ARRAY_SIZE(x) (sizeof(x) / sizeof((x)[0]))
/* loaction 为 cif 采集节点号：转接板插第一路 MIPI 时 CH0~CH3 对应 video2~video5 */
static const SrcCfg_t SrcCfg_tab[] = {
	{
		.srcType   = "AHD",
		.loaction  = "2",
		.videoEncType = "NV12",
		.audioEncType = "null",
	}, {
		.srcType   = "AHD",
		.loaction  = "3",
		.videoEncType = "NV12",
		.audioEncType = "null",
	}, {
		.srcType   = "AHD",
		.loaction  = "4",
		.videoEncType = "NV12",
		.audioEncType = "null",
	}, {
		.srcType   = "AHD",
		.loaction  = "5",
		.videoEncType = "NV12",
		.audioEncType = "null",
	}
};



static volatile sig_atomic_t g_exitRequested = 0;
static void handleSigInt(int signo)
{
    (void)signo;
    g_exitRequested = 1;
}
int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    setvbuf(stderr, NULL, _IONBF, 0);

    struct sigaction act={0};
    sigemptyset(&act.sa_mask);
    act.sa_handler = handleSigInt;
    act.sa_flags = 0;
    if (sigaction(SIGINT, &act, NULL) != 0) {
        perror("sigaction(SIGINT)");
        return -1;
    }
    
    int ret = -1;
    int chnNums = ARRAY_SIZE(SrcCfg_tab);
    if(chnNums <= 0){
        return -1;
    }
    
    /* Initialize algotithm model */
    ret = analyzer_init(chnNums);
    if(0 != ret){
        printf("Initialize algotithm model faild ! ret = %d\n", ret);
        return ret;
    }

    
    Capturer *pCapturer[32] = {NULL};
    for(int i = 0; i <chnNums; i++) {
        pCapturer[i] = new Capturer(i, SrcCfg_tab[i]);
        if(pCapturer[i]){
            if(0 != pCapturer[i]->init()){
                printf("playChn[%d] init faild\n", i);
                delete pCapturer[i];
                pCapturer[i] = NULL;
            }
        }
    }

    while (!g_exitRequested) {
        sleep(1);
    }
    printf("SIGINT received, shutting down...\n");

    for(int i = 0; i <chnNums; i++) {
        if(pCapturer[i]){
            delete pCapturer[i];
            pCapturer[i] = NULL;
        }
    }

    analyzer_exit();

    //sleep(3);

    return 0;
}

