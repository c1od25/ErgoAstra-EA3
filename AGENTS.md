# ErgoAstra-EA3 contributor instructions

Read [CONTRIBUTING.md](CONTRIBUTING.md) first. Start a focused branch from `main`, inspect existing changes and preserve unrelated work.

Keep shield settings in `boards/shields/` and screen work in `modules/dongle-screen/`. Review ESP32-S3 and half configurations separately. Use Bash and Python 3.10+. For firmware builds, use the product `./scripts/build.sh` and verify the pins in `config/west.yml`. Follow [ZMK clean-room rules](https://zmk.dev/docs/development/contributing/clean-room); do not consult GPL implementations.

Run `./scripts/test.sh` from the repository root. Check EA3 build pins, roles and screen preset. Use synthetic data only. Do not include credentials, device identifiers, logs, firmware images or internal tools. Do not flash or publish as part of testing.

Review the diff for attribution and license changes. Update English and Chinese instructions together. Report AI assistance, human review, commands, results and unverified behavior.

[Host tests](https://github.com/c1od25/ErgoAstra/blob/main/doc/TESTING.md) · [Architecture and dependencies](https://github.com/c1od25/ErgoAstra/blob/main/doc/ARCHITECTURE.md) · [AI-assisted development](https://github.com/c1od25/ErgoAstra/blob/main/doc/AI_DEVELOPMENT.md)
