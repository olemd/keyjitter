#!/bin/sh
# Build both firmware variants plus license notices and checksums into dist/.
set -eu
cd "$(dirname "$0")/.."
rm -rf dist && mkdir dist
cmake -B build -G Ninja -U 'KJ_*'
cmake --build build
cp build/keyjitter.uf2 dist/keyjitter-batch.uf2
cmake -B build -G Ninja -DKJ_BATCH_IDLE_US=0
cmake --build build
cp build/keyjitter.uf2 dist/keyjitter-fast.uf2

# The images contain third-party code whose licenses require these notices.
sdk=${PICO_SDK_PATH:-build/_deps/pico_sdk-src}
pio=${PICO_PIO_USB_PATH:-build/_deps/pico_pio_usb-src}
for f in LICENSE "$sdk/LICENSE.TXT" "$sdk/lib/tinyusb/LICENSE" "$pio/LICENSE" \
         /usr/share/doc/libnewlib-arm-none-eabi/copyright; do
  printf '\n===== %s =====\n\n' "${f#build/_deps/}"
  cat "$f"
done > dist/LICENSES.txt
(cd dist && sha256sum -- *.uf2 LICENSES.txt > SHA256SUMS)
