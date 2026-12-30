# Neon Relay · 霓虹接力

基础工程：[Greg M. Krsak 的 first_nes](https://github.com/gregkrsak/first_nes/tree/c7fca8d496a7e99c9deec177bf8b99e2df301cab)，版本 `c7fca8d496a7e99c9deec177bf8b99e2df301cab`。作者将代码和原创 Neon Ranger 图块以 [Unlicense](LICENSE) 发布，图块的声明见 `data/tiles/neon_ranger.inc`。下载的 GitHub 源码归档 SHA-256 为 `14cffec701b10c4e07616846747ea4ec36cd6c3f641562bad29c04bfb9a32b16`。保留的上游说明 `docs/README.md` 描述原始单房间演示。

本地改编沿用上游 6502 启动、手柄、精灵、定点物理和平台碰撞实现。`art.py` 定义三关、调色板、字形、城市天际线、宝石和尖刺，`lib/game/relay.s` 实现换关、碰撞、收集、重生和状态提示。角色每步行走 2 像素，点按即可完整跳跃。没有使用商业游戏 ROM、原画、录音或配乐。

在项目根目录执行 `./pa make -C fceux-am/nes/relay`，使用项目内的 `ca65` 和 `ld65`。`art.py tiles` 生成图块和碰撞表，汇编链接后 `art.py pack` 生成两个文件：

- `fceux-am/nes/rom/relay.nes`：mapper 0，16 KiB PRG、8 KiB CHR。NES 手柄左右移动，A 跳，B 重试，Select 暂停，Start 暂停、继续或换关。
- `fceux-am/nes/relay/build/relay.mkf`：首块为 PAL 精灵表和 RLE 帧，后面三块分别为起点、尖刺、平台范围、RGB 色表及 256×240 索引图。供 `navy-apps/apps/relay` 读取，不能替代原版《仙剑》的数据目录。该 RV32 应用链接课程 SDLPAL 的 `palcommon.c`，授权见 `navy-apps/apps/pal/repo/LICENSE`。

`./pa game` 直接启动 RV32 版。`./pa run mainargs=batch` 的 7、8 分别启动 RV32 版和 NES 版。用 A/D 或左右键移动，J 或空格跳，K 重试，P 暂停，回车继续或换关，Esc 退出。每关收集三枚宝石，踩尖刺回到起点并保留已收集的宝石。`./pa test-game` 可在无桌面的主机复查。
