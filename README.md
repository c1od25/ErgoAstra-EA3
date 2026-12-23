# ErgoAstra EA3

**English** | [简体中文](README.zh-CN.md)

> [!IMPORTANT]
> AI models wrote all current project documentation. Human editing and proofreading are still pending. The documentation may contain errors or omissions. Read it critically and verify key details before taking action. Human editors will revise and proofread the documents in stages.

> **RF performance:** It has not been verified that radio performance meets the intended requirements. No claims are made about range, latency, throughput or reliability.

[Contributor setup](https://github.com/c1od25/ErgoAstra/blob/main/DEVELOPMENT.md) · [ZMK changes](https://github.com/c1od25/zmk/blob/ergoastra/product/ERGOASTRA.md) · [Shared modules](https://github.com/c1od25/ErgoAstra-Modules)

EA3 pairs two nRF52840 halves with external nRF24L01 radios and an ESP32-S3 receiver. Both halves and the receiver share the same 71-position layout.

**PCB designs and 3D enclosure models:** The editable source files for EA3 are not yet public. We will publish the files for each design once it is complete.

## Source map

- [Default keymap](boards/shields/ea3_rf24_v1/ea3_rf24_v1.keymap) and [physical positions](boards/shields/ea3_rf24_v1/layout_71.dtsi). Check the left and right overlays before changing a pin.
- [Input expander](src/inputs/lab_shared_inputs.c), [mode selector](src/lab_mode_select.c) and [indicators](src/indicators) share the half configuration in [config](config).
- [Studio integration](studio) extends the receiver schema and provides the CDC transport.
- [ESP32-S3 port](ports/esp32s3) includes the board, USB and TinyUF2 startup patches and display runtime. The [screen module](modules/dongle-screen) adapts YADS.

## Scope and licensing

On x86-64 Linux or WSL2, follow [setup](https://github.com/c1od25/ErgoAstra/blob/main/DEVELOPMENT.md) for prerequisites. [The manifest](config/west.yml) pins ZMK and shared modules. Run from the repository root:

```sh
./scripts/build.sh --init-key
./scripts/build.sh
```

Initialize once per new kit. Reuse its key for all three roles. Keep `build/images-*/{left,right,dongle}.uf2` and the key private. Update all three roles together when switching to the MIT C radio driver. Retain the [YADS notice](modules/dongle-screen/LICENSE) and [font licenses](modules/dongle-screen/ui/src/fonts).

Original work uses [MIT](LICENSE). Retain the [ZMK notice](ZMK-LICENSE) and file headers. Files marked [Apache-2.0](LICENSE-APACHE) retain that license. The modified [core schema](studio/proto/core.proto) derives from [ZMK Studio messages](https://github.com/zmkfirmware/zmk-studio-messages) under the [upstream MIT notice](STUDIO-MESSAGES-LICENSE).

[Credits](https://github.com/c1od25/ErgoAstra/blob/main/CREDITS.md) · [Contributing](CONTRIBUTING.md) · [Security](SECURITY.md)
