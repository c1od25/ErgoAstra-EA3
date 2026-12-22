# ErgoAstra EA3

[English](README.md) | **简体中文**

> [!IMPORTANT]
> 本项目当前所有文档均由 AI 模型编写，尚未完成人工修改与校对。内容可能存在错误或遗漏，请仔细甄别，并在操作前核实关键信息。后续将逐步完成人工修改与校对。

> **射频性能：尚未验证射频性能是否符合预期。** 暂不对通信距离、时延、吞吐量或可靠性作出承诺。

[贡献者环境搭建](https://github.com/c1od25/ErgoAstra/blob/main/DEVELOPMENT.zh-CN.md) · [ZMK 核心改动](https://github.com/c1od25/zmk/blob/ergoastra/product/ERGOASTRA.zh-CN.md) · [共享模块](https://github.com/c1od25/ErgoAstra-Modules/blob/main/README.zh-CN.md)

EA3 的两个 nRF52840 半区使用外置 nRF24L01 无线芯片，接收器使用 ESP32-S3。两半与接收器共用一套 71 键位布局。

**PCB 设计与外壳三维模型：** EA3 的可编辑源文件目前尚未公开。我们将在各项设计完善后分别公开相应的源文件。

## 源码导读

- [默认键图](boards/shields/ea3_rf24_v1/ea3_rf24_v1.keymap)和[物理位置](boards/shields/ea3_rf24_v1/layout_71.dtsi)。更改引脚前请核对左右两侧的设备树覆盖文件。
- [输入扩展器](src/inputs/lab_shared_inputs.c)、[模式选择器](src/lab_mode_select.c)和[指示灯](src/indicators)共用[半区配置](config)。
- [Studio 集成](studio)扩展了接收器消息定义并提供 CDC 传输。
- [ESP32-S3 移植](ports/esp32s3)包含板级定义、USB 与 TinyUF2 启动补丁及显示运行时。[屏幕模块](modules/dongle-screen)基于 YADS 改编。

## 公开范围与许可

在 x86-64 Linux 或 WSL2 上按[环境指南](https://github.com/c1od25/ErgoAstra/blob/main/DEVELOPMENT.zh-CN.md)准备工具。[清单](config/west.yml)固定了 ZMK 和共享模块版本。在仓库根目录运行：

```sh
./scripts/build.sh --init-key
./scripts/build.sh
```

每套新设备只初始化一次，三端共用同一密钥。请勿公开 `build/images-*/{left,right,dongle}.uf2` 或密钥。EA3 使用 GPL-2.0-only 的 RF24 适配层。请保留 [YADS 声明](modules/dongle-screen/LICENSE)和[字体许可](modules/dongle-screen/ui/src/fonts)。

原创内容采用 [MIT](LICENSE) 许可。请保留 [ZMK 声明](ZMK-LICENSE)与文件头。标注 [Apache-2.0](LICENSE-APACHE) 的文件沿用该许可。修改后的[核心消息定义](studio/proto/core.proto)源自 [ZMK Studio 消息仓](https://github.com/zmkfirmware/zmk-studio-messages)，保留[上游 MIT 声明](STUDIO-MESSAGES-LICENSE)。

[来源与致谢](https://github.com/c1od25/ErgoAstra/blob/main/CREDITS.zh-CN.md) · [贡献指南](CONTRIBUTING.zh-CN.md) · [安全政策](SECURITY.zh-CN.md)
