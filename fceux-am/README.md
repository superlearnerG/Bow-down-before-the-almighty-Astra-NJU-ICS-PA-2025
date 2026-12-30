# FCEUX

Nintendo Entertainment System模拟器, 可以正确运行大多数ROM.
移植自 https://github.com/TASVideos/fceux ,
git commit版本为`ed4f5d0000e17b6ae88c4e93e2f9e0695dbceac0`.

本项目将其移植到[AM](https://github.com/NJU-ProjectN/abstract-machine)环境中,
完整程度不同的IOE可以支持不同的功能:
* 只有时钟: 可通过注释`src/config.h`中的`HAS_GUI`宏来运行字符模式
* 添加键盘: 可在字符模式下操作
* 添加绘图: 可运行图形模式
* 添加声音: 可播放游戏音效

## 运行方式

本工作区包含 [Neon Relay](nes/relay/README.md) 的源码。在项目根目录执行以下命令，可用 AM 裸机运行卡带：

```bash
./pa make -C fceux-am/nes/relay
./pa make -C fceux-am ARCH=riscv32-nemu run mainargs=relay
```

`nes/rom/` 中其他自有卡带可按 `xxx.nes` 命名，裸机用 `mainargs=xxx` 选择。Navy 版从文件系统读取，执行 `./pa run mainargs=batch` 选 8，或在 NTerm 中输入 `fceux relay.nes`。

## 操作方式

* U / P — SELECT
* I / Enter — START
* J / 空格 — A键
* K — B键
* W/S/A/D 或方向键 — UP/DOWN/LEFT/RIGHT
* Q / Esc — 退出
