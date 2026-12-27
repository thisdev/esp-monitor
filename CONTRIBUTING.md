# Contributing

Thanks for helping! New widgets, languages, data sources and fixes are welcome.

## Getting started

- Read [docs/architecture.md](docs/architecture.md) first, especially the memory rules: the
  ESP8266 has very little RAM and TLS needs most of it.
- Guides: [adding a device](docs/porting.md), [writing a widget](docs/writing-a-widget.md), [translating](docs/translating.md).
- Build with `pio run`; flash with `pio run -t upload` (see [docs/flashing.md](docs/flashing.md)).

## Before you open a pull request

- `pio run -e smalltv-ultra -e waveshare-amoled-18` builds without warnings from `src/`.
- `python3 scripts/i18n_check.py` passes; new texts are in English and, if you can, German.
- You tested on a device ([list](docs/devices.md)) and say on which. Widgets must fit the smallest one,
  the SmallTV-Ultra: the screen looks right on the real display (not only in the
  screenshot; the case covers the outer pixels), and `heap` in `/api/status` stays above ~25 KB
  while idle.
- `./scripts/release-check.sh` finds no secrets.
- Documentation is updated when behaviour or the API changes.

## Style

- C++: the existing style (2 spaces, 120 columns, `clang-format` with Google style is close).
  Comments and identifiers in English. Explain why, not what.
- New screens are widgets: one folder in `src/widgets/<name>/`, no changes outside it. A pull
  request for a widget should touch only its folder (plus docs, if needed).
- One data source per file pair in `src/sources/`.
- No new outgoing connections without a setting that is off by default, and a line in the
  privacy table in the README.
- No new libraries unless they clearly pay for their flash and RAM.

## Licence

By contributing you agree that your contribution is published under the [MIT license](LICENSE).
