# 上游来源与许可

本项目基于 [Project-N 的 2025 课程框架](https://github.com/NJU-ProjectN/ics-pa/tree/2025) 整合。下表列出所采用的版本、分支或本地来源说明。各组件的原许可证、文件头和作者声明分别适用；没有为整个仓库另行指定统一许可。

| 上游与版本 | 本地路径、许可或来源说明 |
|---|---|
| [NEMU](https://github.com/NJU-ProjectN/nemu/tree/ics2024) · `ics2024` | [木兰宽松许可证 v2](nemu/LICENSE)；统计基线 `8e7a0fecc95b5b5d2c1f6be0ec1b703da93356c0` |
| [AbstractMachine](https://github.com/NJU-ProjectN/abstract-machine/tree/ics2024) · `ics2024` | [MIT](abstract-machine/LICENSE)，部分体系结构辅助代码含独立许可 |
| [AM kernels](https://github.com/NJU-ProjectN/am-kernels/tree/ics2021) · `ics2021` | [MIT](am-kernels/LICENSE)，各基准和测试保留原声明 |
| [Nanos-lite](https://github.com/NJU-ProjectN/nanos-lite/tree/ics2021) · `ics2021` | `nanos-lite/`，沿用上游文件声明 |
| [Navy](https://github.com/NJU-ProjectN/navy-apps/tree/ics2024) · `ics2024` | [应用与库清单](navy-apps/README.md)，含 [Newlib 3.3.0 移植说明](navy-apps/libs/libc/README.md)、[LLVM compiler-rt 许可](navy-apps/libs/compiler-rt/repo/LICENSE.TXT)和各库文件头声明 |
| [FCEUX AM](https://github.com/NJU-ProjectN/fceux-am/tree/ics2021) · `ics2021` | [GPL 许可文本](fceux-am/src/COPYING)及源文件中的版权声明；底层 FCEUX 版本见[说明](fceux-am/README.md) |
| [RISC-V Tests AM](https://github.com/NJU-ProjectN/riscv-tests-am) | [BSD 三条款](riscv-tests-am/LICENSE) |
| [RT-Thread AM](https://github.com/NJU-ProjectN/rt-thread-am) · 5.0.1 | [Apache 2.0](rt-thread-am/LICENSE)；工具及组件另见各自声明 |
| [Capstone 5.0.6](https://github.com/capstone-engine/capstone/tree/5.0.6) | 包含核心、接口和 RISC-V 后端；[Capstone](nemu/tools/capstone/repo/LICENSE.TXT) 与 [LLVM](nemu/tools/capstone/repo/LICENSE_LLVM.TXT) 许可 |
| [Spike](https://github.com/NJU-ProjectN/riscv-isa-sim) · 1.1.1-dev | [BSD 三条款](nemu/tools/spike-diff/repo/LICENSE)，其他组件见各自目录 |
| [BusyBox](https://github.com/mirror/busybox/tree/1_32_stable) · 1.32.1 | [GPL v2](navy-apps/apps/busybox/repo/LICENSE)，应用了 [Navy 适配补丁](navy-apps/apps/busybox/patch/diff.patch) |
| [SDLPAL](https://github.com/NJU-ProjectN/pal-navy) | [GPL v3 或更新版本](navy-apps/apps/pal/repo/LICENSE)、[作者](navy-apps/apps/pal/repo/docs/AUTHORS)；RV32 版 Neon Relay 链接 `palcommon.c` |
| [ONScripter](https://github.com/NJU-ProjectN/onscripter-navy)、[sdlbird](https://github.com/NJU-ProjectN/sdlbird)、[OSLab0](https://github.com/NJU-ProjectN/oslab0-collection) | [ONScripter 许可](navy-apps/apps/onscripter/repo/COPYING)、[Bird 源码说明](navy-apps/apps/bird/repo/README.txt)、[选用的 OSLab0 程序及作者](navy-apps/apps/oslab0/repo/161220016/README.md) |
| [first_nes](https://github.com/gregkrsak/first_nes/tree/c7fca8d496a7e99c9deec177bf8b99e2df301cab) | Greg M. Krsak 的 6502 源码和 Neon Ranger 图块：[Unlicense](fceux-am/nes/relay/LICENSE) |

[实验报告](REPORT.md)和[霓虹接力改编说明](fceux-am/nes/relay/README.md)记录了本地修改。商业游戏数据、上游示例 ROM 和录音均未随仓库分发。游戏关卡、NES 卡带、MKF、测试图像和静音音频在本地构建时生成。
