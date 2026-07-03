# ESP32 + ST7735 文曲星模拟器 (NC1020)

这是一个将原文曲星 JavaScript 模拟器移植到 ESP32 + ST7735 LCD 平台的版本。

## 项目结构

```
esp32_st7735/
├── src/
│   ├── main.cpp        # 主程序入口
│   ├── config.h        # 硬件配置
│   ├── m65c02.h        # 6502 CPU 模拟器头文件
│   └── m65c02.cpp      # 6502 CPU 模拟器实现
├── data/
│   └── nc1020.bin      # 转换后的 ROM 文件 (需要生成)
├── tools/
│   ├── convert_rom.py          # ROM 格式转换工具
│   ├── partitions.csv          # ESP32 分区表
│   ├── build_and_upload.sh     # 编译上传脚本
│   └── upload_filesystem.sh    # 文件系统上传脚本
├── platformio.ini      # PlatformIO 配置文件
└── README.md           # 本文件
```

## 硬件要求

- **ESP32 开发板**: 如 ESP32 DevKitC, DOIT ESP32 DEVKIT V1 等
- **ST7735 LCD 显示屏**: 128x160 或 160x128 分辨率
- **微动开关 x 若干**: 用于按键 (可选，可用 ADC 方案替代)
- **杜邦线若干**

## 引脚连接

### ST7735 LCD 连接 (使用 VSPI)

| ST7735 | ESP32 | 说明 |
|--------|-------|------|
| VCC    | 3V3   | 电源正极 |
| GND    | GND   | 电源负极 |
| CS     | GPIO5 | 片选 |
| RESET  | GPIO4 | 复位 |
| DC/RS  | GPIO2 | 数据/命令选择 |
| SDA/MOSI | GPIO23 | SPI 数据 |
| SCK    | GPIO18 | SPI 时钟 |
| LED    | 3V3   | 背光 (可通过 PWM 调光) |

### 按键连接方案 A: 矩阵扫描 (8x8)

由于 ESP32 GPIO 数量有限，完整的 8x8 矩阵需要 16 个 GPIO。可以使用以下简化方案：

**行输入 (带内部上拉)**: GPIO25, 26, 27, 14, 12, 13, 15, 0
**列输出**: GPIO32, 33, 35, 34, 39, 36, 37, 38

注意：部分 GPIO (如 34-39) 只能作为输入，需要根据实际 ESP32 型号调整。

### 按键连接方案 B: ADC 分压识别

使用单个 ADC 引脚读取不同按键的分压值，可以大大减少 GPIO 使用量。

## 软件安装

### 方法一：使用 PlatformIO (推荐)

1. **安装 PlatformIO IDE**
   
   可以通过 VS Code 扩展安装:
   ```bash
   # 在 VS Code 中搜索并安装 "PlatformIO IDE" 扩展
   ```

   或使用命令行:
   ```bash
   pip install platformio
   ```

2. **准备 ROM 文件**
   
   将原始的文曲星 ROM 文件 (`nc1020.fls`) 放到 `rom/` 目录，然后运行转换:
   ```bash
   cd esp32_st7735
   python3 tools/convert_rom.py ../rom/nc1020.fls data/nc1020.bin
   ```

3. **编译和上传**
   
   使用提供的脚本一键完成:
   ```bash
   cd esp32_st7735
   ./tools/build_and_upload.sh
   ```

   或手动执行:
   ```bash
   # 编译
   pio run
   
   # 上传固件
   pio run --target upload
   
   # 上传文件系统 (包含 ROM)
   pio run --target uploadfs
   ```

4. **串口监视**
   ```bash
   pio device monitor
   ```

### 方法二：使用 Arduino IDE

1. **安装 ESP32 板支持**
   
   在 Arduino IDE 中添加 ESP32 板管理器 URL:
   ```
   https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json
   ```
   
   然后在工具 -> 开发板 -> 开发板管理器中搜索 "ESP32" 并安装。

2. **安装依赖库**
   
   - Adafruit GFX Library
   - Adafruit ST7735 and ST7789 Library

3. **打开项目**
   
   用 Arduino IDE 打开 `src/main.cpp`

4. **修改配置**
   
   根据实际接线修改 `src/config.h` 中的引脚定义

5. **上传代码**
   
   选择正确的开发板和端口，点击上传

6. **上传文件系统**
   
   使用 [ESP32 Sketch Data Upload](https://github.com/me-no-dev/arduino-esp32fs-plugin) 工具上传 `data/` 目录

## ROM 文件说明

原文曲星 ROM 文件格式需要转换才能在 ESP32 上使用：

1. **原始格式**: `.fls` 文件，每 8KB 为一个 bank
2. **目标格式**: 交换每个 bank 内的前后 4KB

转换工具会自动处理这个过程。

## 配置选项

在 `src/config.h` 中可以修改以下配置:

```cpp
// LCD 引脚
#define TFT_CS     5
#define TFT_RST    4
#define TFT_DC     2
#define TFT_MOSI   23
#define TFT_SCLK   18

// LCD 分辨率
#define LCD_WIDTH  160
#define LCD_HEIGHT 80

// CPU 频率 (原文曲星为 5MHz)
#define CPU_FREQUENCY 5000000

// 帧率
#define FRAME_RATE 50
```

## 已知限制

1. **CPU 模拟不完整**: 当前实现仅包含基本的 6502 指令集子集，需要完整移植所有 256 条指令
2. **声音模拟未实现**: 原文曲星的音频功能尚未移植
3. **网络功能未实现**: NC1020 的网络功能暂不支持
4. **定时器精度**: 部分定时器精度可能与原机有差异
5. **按键数量**: 受限于 ESP32 GPIO 数量，可能无法实现全部按键

## 后续开发建议

1. **完整 6502 指令集**: 从原始 JavaScript 代码完整移植所有指令
2. **优化显示刷新**: 使用 DMA 或双缓冲提高显示性能
3. **添加更多按键**: 使用移位寄存器或 I2C GPIO 扩展芯片
4. **保存状态**: 添加存档/读档功能
5. **声音支持**: 使用 I2S DAC 或 PWM 实现音频输出

## 调试

启用串口调试输出:

```cpp
// 在 config.h 中设置
#define DEBUG_SERIAL 1
#define DEBUG_LEVEL 3  // 0=无，1=错误，2=警告，3=信息
```

查看启动信息:

```bash
pio device monitor
```

## 致谢

- 原始项目：http://bbs.emsky.net/viewthread.php?tid=33474
- 原文曲星模拟器作者
- ESP32 Arduino 核心开发者
- Adafruit 图形库开发者

## 许可证

本项目基于原始 JavaScript 模拟器移植，遵循相同的开源许可。
