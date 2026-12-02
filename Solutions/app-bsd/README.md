# app-bsd

盲区检测（BSD, Blind Spot Detection）演示：四路 AHD 摄像头取帧，2×2 宫格铺屏显示，并运行 `bsd_person.model` 在画面上绘制检测框。

## 1. 编译前置

### 1.1 主机侧（交叉编译机）

| 项目 | 要求 |
|------|------|
| 操作系统 | Ubuntu 22.04 / 24.04（x86_64） |
| 交叉编译器 | `aarch64-linux-gnu-gcc` / `aarch64-linux-gnu-g++` |
| CMake | ≥ 3.10 |
| 环境变量 `SYSROOT` | 指向 NFS 挂载的板端 rootfs（默认 `/mnt`） |

确认环境变量已生效：

```bash
echo $SYSROOT
```

输出应为 `/mnt`。若为空，需先挂载板端 rootfs 到 `/mnt`。

### 1.2 板端 rootfs（通过 NFS 挂载到 `/mnt`）

| 包名 | 作用 |
|------|------|
| `libdrm-dev` | 提供 `libdrm.so` 及 `drmMode*` API，链接 `libdisplay.a` 所需 |

安装命令（在板端终端执行）：

```bash
apt-get update && apt-get install -y libdrm-dev
```

## 2. 编译

在主机侧 `Solutions/app-bsd/` 目录下执行：

```bash
./build.sh
```

产物为 `Release/app-bsd`，并自动复制到板端 `/userdata/Solu/app-bsd/`。

清除编译产物：

```bash
./build.sh clear
```

## 3. 板端运行

模型文件不参与编译，首次部署需单独推到板端与可执行文件同目录：

```bash
adb push bsd_person.model /userdata/Solu/app-bsd/
```

在板端终端运行：

```bash
cd /userdata/Solu/app-bsd
./app-bsd
```

程序以 2×2 宫格铺满屏幕，无信号通道显示 `noSignal.jpg` 背景图（该图与可执行文件同目录，可用 `./build.sh cpres` 连同可执行文件一起复制到板端），`Ctrl+C` 退出。显示层需要 DRM master 权限，若桌面 compositor 占用图层需先停止。
