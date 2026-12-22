#!/bin/bash
# Regenerate the STATIC payload .ld (and inject it into the board link script), rebuild the image and run it on QEMU.
set -e
DIR="$(cd "$(dirname "$0")" && pwd)"
OHOS_ROOT="$(cd "$DIR/../../../../../.." && pwd)"

cd "$DIR"
# Default: split (TEXT/DATA) mode.
# Pass "--no-split" to this script for the whole-segment (ALL) flavor.
SPLIT_ARG="${SPLIT_ARG:---split}"
python3 gen_static_ld.py --cc arm-none-eabi-gcc \
    --arch-flags "-mcpu=cortex-m4 -mthumb -mfpu=vfpv4 -mfloat-abi=hard" \
    $SPLIT_ARG \
    --src-dir lib --out-dir static_ld

cd "$OHOS_ROOT"
# Wipe out/ completely (fresh GN + config.h + all objects), then re-activate the
# product: deleting out/ also deletes out/ohos_config.json that hb build needs.
rm -rf out
bash kernel/liteos_m/vendor/st/stm32f407vet6_mini/switch_product.sh
LITEOS_CONFIG=stm32_test_dynload.config hb build
