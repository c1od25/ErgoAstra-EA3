# ErgoAstra EA3

**English** | [简体中文](README.zh-CN.md) · [Third-party licenses](https://github.com/c1od25/ErgoAstra/blob/main/doc/THIRD_PARTY_LICENSES.md)

> [!IMPORTANT]
> This project’s documentation was written with AI assistance. Human editing and proofreading are still pending. The documentation may contain errors or omissions. Read it critically and verify key details before taking action. Human editors will revise and proofread the documents in stages.

> **RF performance:** It has not been verified that radio performance meets the intended requirements. No claims are made about range, latency, throughput or reliability.

[Contributor setup](https://github.com/c1od25/ErgoAstra/blob/main/doc/DEVELOPMENT.md) · [ZMK changes](https://github.com/c1od25/zmk/blob/ergoastra/product/ERGOASTRA.md) · [Shared modules](https://github.com/c1od25/ErgoAstra-Modules)

## Hardware

EA3 is a 71-key split keyboard with a nice!nano v2 (nRF52840) in each half. It supports USB, Bluetooth LE and a dedicated 2.4 GHz USB dongle. The ESP32-S3 dongle runs an LVGL display interface.

All three boards use the [RF24 backend](https://github.com/c1od25/ErgoAstra-Modules/tree/main/modules/rf24/src) to drive external nRF24L01+ radios.

```mermaid
flowchart LR
    L["Left · nRF52840"] -->|SPI| A["nRF24L01+"]
    R["Right · nRF52840"] -->|SPI| B["nRF24L01+"]
    A -->|EAP4 · 2.4 GHz| C
    B -->|EAP4 · 2.4 GHz| C
    subgraph dongle["Dongle"]
        C["nRF24L01+"] -->|SPI| D["ESP32-S3"]
    end
    D -->|USB HID| H["Host"]
    D -->|LVGL| V["Display"]
```

**2.4 GHz input path**

| Stage | Hardware and role |
|---|---|
| Each half | nRF52840 → SPI → external nRF24L01+ |
| Dongle | nRF24L01+ → SPI → ESP32-S3 |
| Output | ESP32-S3 sends USB HID reports to the host and drives the display with LVGL. |

PCB design files and 3D enclosure models will be published as each design is finalized.

## Keymap and board configuration

- [Default keymap](boards/shields/ergoastra_ea3/ergoastra_ea3.keymap) and [physical positions](boards/shields/ergoastra_ea3/ergoastra_ea3_layout.dtsi). Check the left and right overlays before changing a pin.
- [Input expander](src/inputs/lab_shared_inputs.c), [mode selector](src/lab_mode_select.c) and [indicators](src/indicators) share the half configuration in [config](config).
- [Studio integration](studio) provides product policy and version metadata.
- [ESP32-S3 port](ports/esp32s3) includes the board, USB and TinyUF2 startup patches and display runtime. The [screen module](modules/dongle-screen) adapts YADS.

## Firmware build

On x86-64 Linux or WSL2, follow [setup](https://github.com/c1od25/ErgoAstra/blob/main/doc/DEVELOPMENT.md) for prerequisites. [The manifest](config/west.yml) pins ZMK and shared modules. Run from the repository root:

```sh
./scripts/build.sh --init-key
./scripts/build.sh
```

Use `--init-key` once per new kit. For subsequent builds, run `./scripts/build.sh` alone. Both halves and the dongle share one key. Update all three devices together when migrating to the C driver. Keep the key and `build/images-*/{left,right,dongle}.uf2` private.

Check EA3 build pins, roles and screen preset. Run `./scripts/test.sh` at the repository root without hardware.

## Licensing and attribution

Retain the [YADS notice](modules/dongle-screen/LICENSE) and [font licenses](modules/dongle-screen/ui/src/fonts) for the display module.

Original work uses [MIT](LICENSE). Retain the [ZMK notice](ZMK-LICENSE) and file headers. Files marked [Apache-2.0](LICENSE-APACHE) retain that license. The modified [core schema](https://github.com/c1od25/ErgoAstra-Modules/blob/main/modules/studio/proto/core.proto) derives from [ZMK Studio messages](https://github.com/zmkfirmware/zmk-studio-messages) under the [upstream MIT notice](STUDIO-MESSAGES-LICENSE).

[Credits](https://github.com/c1od25/ErgoAstra/blob/main/doc/CREDITS.md) · [Contributing](CONTRIBUTING.md) · [Security](SECURITY.md)
