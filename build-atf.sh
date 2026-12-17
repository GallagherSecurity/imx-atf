#!/bin/bash

set -e

# export ARCH=aarch64
if [[ "$1" == "clean" ]]; then
    rm -rf build/
fi
export CROSS_COMPILE=/home/chaol/tools/aarch64-gallagher-linux-gnu_sdk-buildroot/bin/aarch64-linux-

make PLAT=imx95 IMX95_BL2=1 SPD=opteed TRUSTED_BOARD_BOOT=1 \
     MBEDTLS_DIR=/home/chaol/work/x20-repo/download/mbedtls \
     DEBUG=1 LOG_LEVEL=40 bl2
# make PLAT=imx95 SPD=opteed DEBUG=1 LOG_LEVEL=40 bl2
# make PLAT=imx95 bl31