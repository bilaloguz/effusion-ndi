#!/bin/bash
set -e
NDI_TAR="Install_NDI_SDK_v6_Linux.tar.gz"
TARGET_DIR="./vendor/ndi_sdk"
TEMP_DIR="ndi_temp"

if [ ! -f "$NDI_TAR" ]; then
    echo "Error: $NDI_TAR not found."
    exit 1
fi

echo "--- Installing NDI SDK ---"
mkdir -p $TEMP_DIR
tar -xf $NDI_TAR -C $TEMP_DIR
cd $TEMP_DIR
chmod +x Install_NDI_SDK_v6_*.sh
yes | ./Install_NDI_SDK_v6_*.sh > /dev/null
cd ..
mkdir -p $TARGET_DIR
mv "$TEMP_DIR/NDI SDK for Linux/include" "$TARGET_DIR/"
mv "$TEMP_DIR/NDI SDK for Linux/lib" "$TARGET_DIR/"
rm -rf $TEMP_DIR
echo "Success: NDI SDK extracted."
