# Astra 大人！一小时速通 NJU-ICS-PA2025

从 RV32IM 指令解释器到抢占式多任务，包含 NEMU、AbstractMachine、Nanos-lite、Navy 应用和可在两条执行路径上通关的《霓虹接力》。

[实验报告](REPORT.md) · [PDF](REPORT.pdf) · [离线 HTML](REPORT.html) · [验收摘要](results/summary.txt) · [游戏摘要](results/game-summary.txt) · [源码与许可](NOTICE.md)

本项目按照 [NJU ICS 2025 实验手册](https://nju-projectn.github.io/ics-pa-gitbook/ics2025/)实现，开发与测试有 AI 辅助。提交记录按源码与文档归档。测试结果来自本地运行；课程考核和作业提交请遵守所在课程的要求。

## 快速开始

在 Ubuntu 24.04 x86-64 上，准备 Python 3.12、Pillow、`libsndfile1` 和 DejaVu Sans 字体。首次初始化使用 Ubuntu 软件源（含 universe）和 GitHub 下载依赖，解包到本项目的 `.local-toolchain/`，无需 sudo。源码已包含所需的子项目。

```bash
git clone https://github.com/superlearnerG/Bow-down-before-the-almighty-Astra-NJU-ICS-PA-2025.git
cd Bow-down-before-the-almighty-Astra-NJU-ICS-PA-2025
bash init.sh tools
./pa build
./pa run                     # 有桌面时打开 SDL 窗口
```

无桌面时可用 `./pa test-game` 或 `./pa test-full`。原始日志由测试在 `results/` 生成，仓库保留摘要和截图。

## 游戏 Bonus：霓虹接力（Neon Relay）

有桌面时，在项目根目录执行 **`./pa game`**，窗口出现后即可操作。每关有三枚金色宝石，碰到后会填入右上角的空槽。第一关向右跳，第二关从右向左，第三关要折返。踩到尖刺会回到本关起点，保留已收集的宝石。第三关出现 `ALL CLEAR!` 后可以重玩。

| 操作 | 按键 |
|---|---|
| 左右移动 | `A` / `D` 或 `←` / `→` |
| 跳跃 | `J` 或空格，可同时按方向键 |
| 暂停、继续 | `P` |
| 换关、通关后重玩、暂停后继续 | `Enter` |
| 重置当前关卡 | `K` |
| 退出 | `Esc` 或 `Q` |

`./pa game` 直接启动 `/bin/relay`，退出时结束本次模拟。也可以用 `./pa run mainargs=batch`，按 **7** 玩 RV32 版（使用 PAL 的资源读取和绘图代码，带动作音效），按 **8** 玩 FCEUX 的 NES 版（无声、速度取决于模拟性能），退出回菜单。默认桌面 `./pa run` 下先按 F2 再选 7 或 8，切到 F1、F3 再按 F2 可以返回游戏，退出回 NTerm。NTerm 中也可直接输入 `relay` 或 `fceux relay.nes`。

![第一关跳跃](results/relay-jump.png) ![第三关通关](results/relay-clear.png)

无桌面时用 **`./pa test-game`** 自动操作两版，查看[游戏验收摘要](results/game-summary.txt)和截图。[改编说明与上游许可](fceux-am/nes/relay/README.md)记录所用的公有领域 `first_nes` 源码。关卡和美术在本地构建，无需下载商业数据。课件里的《仙剑》网盘链接已失效，这里的 MKF 只供本游戏使用。

## 常用命令

完成初始化后，从项目根目录运行以下命令。构建使用项目私有的 GCC 13、交叉工具链、cc65、SDL2 和随源码提供的 Newlib。

```bash
./pa build                   # 构建宿主 NEMU、Navy 文件系统和 Nanos-lite
./pa run                     # 有桌面时打开 SDL 窗口；关窗口结束
./pa run mainargs=batch      # 单任务菜单，程序退出后回菜单
./pa game                    # 直接玩霓虹接力，等价于 ./pa run mainargs=/bin/relay
./pa test-game               # 两版游戏按键回放、截图、前台切换
./pa run mainargs=/bin/file-test
./pa run mainargs=trace:/bin/dummy
./pa test                    # 无窗口、无声测试
./pa test-full               # 完整回归，包括 Spike、GDB、RT-Thread、嵌套 NEMU 和磁盘
python3 tests/cold.py        # 临时目录重新构建并运行系统测试，复用本地工具链
./pa nwm                     # 仅宿主 Linux：启动 Navy 窗口管理器
./pa report                  # 重排本地报告并验证 PDF 文本
```

`./pa run` 会更新镜像。`mainargs` 未指定时在 F1 运行 NTerm，在 F2 运行菜单，在 F3 运行 NSlider（J/K 翻页）；后台 `/bin/hello` 占约 1/10 时间片。NTerm 支持 `echo hello`、`file-test`、`wc /share/files/num`、`printenv`、`typing-game` 等。普通程序输出到**启动 NEMU 的终端**，运行完返回 NTerm；图形程序用 SDL 窗口。`threads` 测试两个内核线程；`coop` 测试设备访问主动让出 CPU。以 `/` 开头的 `mainargs` 是单程序入口，程序退出时将状态交给 NEMU。时钟、键盘、后台 hello 和桌面等本来就会持续运行。

无桌面时 `./pa` 选用 SDL dummy。也可显式选用 `SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy`。在无窗口环境里建议使用 `test` 或 `test-full`，它们会注入按键、限制指令数、保存帧缓冲、校验结果。`./pa` 后接任意命令，命令只在项目的子进程环境中执行，工作目录为项目根目录。例如：

```bash
./pa make -C nemu menuconfig
./pa make -C nemu
./pa nemu/build/riscv32-nemu-interpreter
./pa make -C am-kernels/tests/cpu-tests ARCH=riscv32-nemu run
./pa make -C am-kernels/tests/am-tests ARCH=riscv32-nemu run mainargs=i
./pa make -C am-kernels/benchmarks/microbench ARCH=riscv32-nemu run mainargs=test
./pa make -C fceux-am ARCH=riscv32-nemu run mainargs=relay  # ./pa build 后，直接在 AM 跑卡带
./pa make -C navy-apps/tests/file-test ISA=riscv32 VME=1 app
./pa make -C nanos-lite ARCH=riscv32-nemu update
./pa make -C nanos-lite ARCH=riscv32-nemu run
./pa make count
```

`./pa build/run/test` 会应用 `nemu/configs/pa_defconfig`。自定义配置请用子项目 `make`。`./pa spike` 生成参考模型，AM 的 `run` 可加 `DIFF=1`。直接启动 NEMU 时把 `-b`、`-l 日志路径`、`-e ELF路径`（可重复）、`-d nemu/tools/spike-diff/build/riscv32-spike-so` 放在镜像之前。调试时去掉 `-b`：

```text
help
x 4 $pc
w $pc == 0x80000008
c
info r
d 0
si
ring
q
```

`save/load [路径]` 保存 CPU、指令计数和物理内存，使用同一构建恢复；外设、磁盘和宿主时间不回滚。`key A RETURN` 依次点按两键；`key +D J` 按住 D 并点按 J，`key -D` 松开 D；`screen results/frame.ppm` 导出实际帧缓冲。`NEMU_NO_IRQ=1` 只用于确定性调试，不适用于抢占式桌面。`NEMU_RTC_IPUS=16` 可让客户机的运行时间寄存器按每 16 条指令一微秒推进，供单程序回放使用；默认使用宿主计时。`./pa run DISK=1` 以 `navy-apps/build/ramdisk.img` 作 512 字节块设备，重新打包会覆盖这份镜像。若要保留写入，先复制镜像，用 `diskimg=副本路径 ./pa nemu/build/riscv32-nemu-interpreter -b nanos-lite/build/nanos-lite-riscv32-nemu.bin` 启动已经构建的磁盘版。

## 资源与范围

- 默认演示使用项目自己的十页课程幻灯片。`tests/fixtures.py` 制作单色 PPU 诊断 ROM、静音 OGG、三个采样的 WAV、纯色 PNG、MKF 色块与 ONS 诊断脚本。F2 菜单中按右箭头后选 4 可以运行 ONS 自测。`./pa run mainargs=/bin/pal-io` 和 `./pa run mainargs=/bin/bird-io` 可独立验证引擎资源接口。
- 保留 PAL、Bird、FCEUX、ONScripter 入口。没有提供商业游戏数据、音乐或原版 ROM。若有授权数据，PAL 文件放在 `navy-apps/apps/pal/repo/data/`（保留配置，文件名注意大小写），Bird 数据放在 `navy-apps/apps/bird/repo/res/`，NES 卡带放在 `fceux-am/nes/rom/`（`relay.nes` 是自动生成文件），ONS 脚本及资源放在 `navy-apps/fsimg/share/games/ons/`。重新 `./pa run` 后可在 F1 用 `pal --skip`、`bird`、`fceux /share/test/ppu.nes`、`onscripter -r /share/games/ons/`。需要大画幅时在 NEMU 的 VGA 选项选择 800×600，并直接用子项目 `make` 启动。大型资源用 `DISK=1`。原版《仙剑》的剧情及音频尚未验证。
- RV32IM + 所需 Zicsr、Sv32、时钟中断，教学级 M/U 和固定容量 VFS。仅运行可信实验程序；没有实现通用 Linux ABI、进程间隔离防护、浮点硬件、完整 POSIX 或多核。`native` 相关验证使用独立目录，以免覆盖 RV32 用户镜像。

## 本地依赖

`bash init.sh tools` 重新解包 `.local-toolchain/debs/` 中的 Ubuntu 软件包；缺包时调用 `apt-get download`。源码统计另用固定版本的 NEMU 归档，首次下载时验证 SHA-256。重排报告需要 Noto CJK、markdown-it-py、Chrome 和 pdftotext。`./pa` 只设置子进程的环境变量。若移动整个工作区，请重新构建（`.d`、thin archive 和 Spike 的 configure 文件可能含原路径）。`tests/cold.py` 在临时目录中复制源码，仅共享私有工具链，检查系统能否重新构建。
