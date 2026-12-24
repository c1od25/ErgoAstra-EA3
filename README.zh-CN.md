# ErgoAstra EA3

[English](README.md) | **简体中文** · [第三方许可清单](https://github.com/c1od25/ErgoAstra/blob/main/doc/THIRD_PARTY_LICENSES.zh-CN.md)

> [!IMPORTANT]
> 本项目文档在 AI 模型的辅助下编写，尚未完成人工修改与校对。内容可能存在错误或遗漏，请仔细甄别，并在操作前核实关键信息。后续将逐步完成人工修改与校对。

> **射频性能：尚未验证射频性能是否符合预期。** 暂不对通信距离、时延、吞吐量或可靠性作出承诺。

[贡献者环境搭建](https://github.com/c1od25/ErgoAstra/blob/main/doc/DEVELOPMENT.zh-CN.md) · [ZMK 核心改动](https://github.com/c1od25/zmk/blob/ergoastra/product/ERGOASTRA.zh-CN.md) · [共享模块](https://github.com/c1od25/ErgoAstra-Modules/blob/main/README.zh-CN.md)

## 硬件配置

EA3 采用 71 键布局，左右半区均使用 nice!nano v2（nRF52840），支持 USB、低功耗蓝牙和 2.4 GHz 三种连接模式。2.4 GHz USB 接收器（Dongle）基于 ESP32-S3，配备显示屏，界面采用 LVGL。

三端均通过[RF24 后端](https://github.com/c1od25/ErgoAstra-Modules/tree/main/modules/rf24/src)驱动外置 nRF24L01+。

```mermaid
flowchart LR
    L["左半区 · nRF52840"] -->|SPI| A["nRF24L01+"]
    R["右半区 · nRF52840"] -->|SPI| B["nRF24L01+"]
    A -->|EAP4 · 2.4 GHz| C
    B -->|EAP4 · 2.4 GHz| C
    subgraph dongle["接收器"]
        C["nRF24L01+"] -->|SPI| D["ESP32-S3"]
    end
    D -->|USB HID| H["主机"]
    D -->|LVGL| V["显示屏"]
```

**2.4 GHz 输入路径**

| 环节 | 硬件与职责 |
|---|---|
| 左右半区 | nRF52840 → SPI → 外置 nRF24L01+ |
| 接收器 | nRF24L01+ → SPI → ESP32-S3 |
| 输出 | ESP32-S3 向主机发送 USB HID 报告，并通过 LVGL 驱动显示屏。 |

PCB 设计文件和外壳三维模型将在各自设计定稿后公开。

## 键位布局与板级配置

- [默认键图](boards/shields/ergoastra_ea3/ergoastra_ea3.keymap)和[物理位置](boards/shields/ergoastra_ea3/ergoastra_ea3_layout.dtsi)。更改引脚前请核对左右两侧的设备树覆盖文件。
- [输入扩展器](src/inputs/lab_shared_inputs.c)、[模式选择器](src/lab_mode_select.c)和[指示灯](src/indicators)共用[半区配置](config)。
- [Studio 集成](studio)提供本产品的接入策略和版本信息。
- [ESP32-S3 移植](ports/esp32s3)包含板级定义、USB 与 TinyUF2 启动补丁及显示运行时。[屏幕模块](modules/dongle-screen)基于 YADS 改编。

## 固件构建

在 x86-64 Linux 或 WSL2 上按[环境指南](https://github.com/c1od25/ErgoAstra/blob/main/doc/DEVELOPMENT.zh-CN.md)准备工具。[清单](config/west.yml)固定了 ZMK 和共享模块版本。在仓库根目录运行：

```sh
./scripts/build.sh --init-key
./scripts/build.sh
```

仅在首次为新套件生成密钥时运行 `--init-key`。后续构建直接运行 `./scripts/build.sh`。左右半区和接收器共用同一密钥，迁移至新版 C 驱动时须一并更新。请勿公开密钥或 `build/images-*/{left,right,dongle}.uf2`。

检查 EA3 构建版本、角色与屏幕预设。在仓库根目录运行 `./scripts/test.sh`，无需硬件。

## 许可与署名

显示模块保留 [YADS 版权声明](modules/dongle-screen/LICENSE)和[字体许可](modules/dongle-screen/ui/src/fonts)。

原创内容采用 [MIT](LICENSE) 许可。请保留 [ZMK 声明](ZMK-LICENSE)与文件头。标注 [Apache-2.0](LICENSE-APACHE) 的文件沿用该许可。修改后的[核心消息定义](https://github.com/c1od25/ErgoAstra-Modules/blob/main/modules/studio/proto/core.proto)源自 [ZMK Studio 消息仓](https://github.com/zmkfirmware/zmk-studio-messages)，保留[上游 MIT 声明](STUDIO-MESSAGES-LICENSE)。

[来源与致谢](https://github.com/c1od25/ErgoAstra/blob/main/doc/CREDITS.zh-CN.md) · [贡献指南](CONTRIBUTING.zh-CN.md) · [安全政策](SECURITY.zh-CN.md)
