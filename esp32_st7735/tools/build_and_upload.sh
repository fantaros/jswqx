#!/bin/bash
# 编译并上传 ESP32 文曲星模拟器

echo "=== ESP32 Wenquxing Emulator Build & Upload ==="
echo ""

cd "$(dirname "$0")/.."

# Check if pio command exists
if ! command -v pio &> /dev/null; then
    echo "Error: PlatformIO CLI (pio) not found."
    echo "Please install PlatformIO:"
    echo "  pip install platformio"
    echo "Or use PlatformIO IDE"
    exit 1
fi

# Step 1: Convert ROM if needed
if [ -f "rom/nc1020.fls" ] && [ ! -f "data/nc1020.bin" ]; then
    echo "Step 1: Converting ROM..."
    python3 tools/convert_rom.py rom/nc1020.fls data/nc1020.bin
fi

# Step 2: Build project
echo ""
echo "Step 2: Building project..."
pio run

if [ $? -ne 0 ]; then
    echo "Build failed!"
    exit 1
fi

# Step 3: Upload firmware
echo ""
echo "Step 3: Uploading firmware..."
pio run --target upload

# Step 4: Upload filesystem
echo ""
echo "Step 4: Uploading filesystem..."
pio run --target uploadfs

echo ""
echo "=== All done! ==="
echo "The ESP32 should now boot into the Wenquxing emulator."
echo "Open Serial Monitor to see debug output:"
echo "  pio device monitor"
