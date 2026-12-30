# keyjitter

[![Firmware](https://github.com/olemd/keyjitter/actions/workflows/firmware.yml/badge.svg)](https://github.com/olemd/keyjitter/actions/workflows/firmware.yml)

A small USB device that sits between your keyboard and your computer and hides
your typing rhythm.

    keyboard ──USB──> RP2040 running keyjitter ──USB──> computer

**Status: early draft.** The firmware compiles and its timing logic passes
simulated tests, but it has not yet been run on real hardware.

## Why

How long you hold each key, and how long you take to move between keys, forms a
pattern that can identify you. This is called keystroke dynamics. A web page
can measure it with ordinary JavaScript, even if you use a VPN or Tor.

keyjitter discards your timing and sends the same keys, in the same order, with
random timing instead. It works with any operating system and needs no software
on the computer.

It does **not** hide what you write, how you phrase it, or that you are using
something like this. See [Limits](#limits).

## Two modes, one trade-off

Hiding rhythm costs latency, so there are two firmware images:

| | Batch (default) | Fast |
|---|---|---|
| Key hold time | hidden | hidden |
| Rhythm between keys | mostly hidden | **still visible** over enough text |
| Added latency, average | about 1.2 s | about 0.16 s |
| Use it when | anonymity matters | you only need to disrupt simple checks |

Figures are simulated, at 130 ms per key. If you type more slowly, batch mode
needs longer limits to work well: see the [measurements](docs/design.md#measurements).

## Get started

You need an [Adafruit Feather RP2040 with USB Type A Host](https://www.adafruit.com/product/5723).
Other RP2040 boards need a build with different pins.

1. Download `keyjitter-batch.uf2` or `keyjitter-fast.uf2` from
   [Releases](https://github.com/olemd/keyjitter/releases), or build it yourself.
2. Hold BOOTSEL while plugging the board into the computer. A USB drive appears.
3. Copy the `.uf2` file to it. The board restarts as a keyboard.
4. Plug your keyboard into the board.

**Turn protection on or off:** hold left Ctrl + right Ctrl and press Esc. The LED is
lit while protection is on. It is always on after power-up.

## Build (Debian/Ubuntu)

    sudo apt install cmake ninja-build gcc g++ git python3 \
      gcc-arm-none-eabi libnewlib-arm-none-eabi libstdc++-arm-none-eabi-newlib
    cmake -B build -G Ninja      # downloads pinned dependencies
    cmake --build build          # creates build/keyjitter.uf2
    ./test/run.sh                # timing tests, no hardware needed

Every default in [`src/config.h`](src/config.h) can be overridden:

    cmake -B build -G Ninja -DKJ_BATCH_IDLE_US=600000 -DKJ_BATCH_MAX_US=4000000

CMake remembers overrides. Add `-U 'KJ_*'` to return to the defaults.

## Limits

- Long pauses, word choice, typos and mouse movement still identify you.
- The output looks artificial. It hides who you are, not that you are hiding.
- Batch mode leaks a little, and more text reveals more.
- A compromised computer can still read what you type.
- Up to 6 ordinary keys at once. No media keys or built-in pointing devices.

## Documentation

[Design and rationale](docs/design.md) covers why it uses an RP2040, how the
timing works, what was measured and what was rejected.

## Releasing

Push a version tag. GitHub Actions tests, builds and publishes both images:

    git tag v0.1.0 && git push origin v0.1.0

`v0.*` and suffixed tags such as `v1.0.0-rc1` are marked as pre-releases.

You can also create the release on GitHub with a new `v*` tag. The workflow then
adds the images a few minutes later, and you choose the pre-release setting yourself.

## License

[MIT](LICENSE). The firmware images also contain pico-sdk, TinyUSB,
Pico-PIO-USB and newlib. Their notices are in `LICENSES.txt` on each release.
