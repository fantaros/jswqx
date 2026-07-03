#ifndef CONFIG_H
#define CONFIG_H

// ST7735 引脚定义 (使用 VSPI)
#define TFT_CS     5
#define TFT_RST    4
#define TFT_DC     2
#define TFT_MOSI   23
#define TFT_SCLK   18

// LCD 配置
#define LCD_WIDTH  160
#define LCD_HEIGHT 80

// 原始文曲星屏幕是 160x80，每个像素 1bit
// ST7735 通常是 128x160 或 160x128，我们使用 160x80 区域

// CPU 模拟频率 (原文曲星 SPDC1016 为 5MHz)
#define CPU_FREQUENCY 5000000

// 帧率 (原文曲星为 50Hz)
#define FRAME_RATE 50

// 按键矩阵 GPIO
// 行输入 (带内部上拉)
#define KEY_ROW_PINS {25, 26, 27, 14, 12, 13, 15, 0}
// 列输出
#define KEY_COL_PINS {32, 33, 35, 34, 39, 36, 37, 38}

// 调试选项
#define DEBUG_SERIAL 1
#define DEBUG_LEVEL 1  // 0=无，1=错误，2=警告，3=信息

// ROM 文件路径 (SPIFFS/LittleFS)
#define ROM_FILE_PATH "/nc1020.fls"
#define NOR_FILE_PATH "/obj_lu.bin"

#endif // CONFIG_H
