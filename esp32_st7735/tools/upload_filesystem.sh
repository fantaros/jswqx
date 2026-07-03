#!/bin/bash
# 上传文件系统到 ESP32

echo "=== ESP32 Filesystem Upload ==="
echo ""
echo "This script will upload the data/ directory to ESP32's LittleFS."
echo ""
echo "Prerequisites:"
echo "1. PlatformIO installed"
echo "2. ESP32 connected via USB"
echo "3. Correct board selected in platformio.ini"
echo ""

# Check if pio command exists
if ! command -v pio &> /dev/null; then
    echo "Error: PlatformIO CLI (pio) not found."
    echo "Please install PlatformIO or use Arduino IDE."
    exit 1
fi

# Check if data directory exists
if [ ! -d "data" ]; then
    echo "Error: data/ directory not found."
    exit 1
fi

echo "Uploading filesystem..."
pio tool run --target uploadfs

echo ""
echo "Done!"
