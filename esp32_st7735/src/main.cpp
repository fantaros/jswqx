/*
 * ESP32 + ST7735 文曲星模拟器 (NC1020)
 * 
 * 基于原始 JavaScript 模拟器移植
 * Original: http://bbs.emsky.net/viewthread.php?tid=33474
 */

#include <Arduino.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <FS.h>
#include <LittleFS.h>

#include "config.h"

// 硬件 SPI 引脚定义
#define TFT_CS_PIN   5
#define TFT_RST_PIN  4
#define TFT_DC_PIN   2
#define TFT_MOSI_PIN 23
#define TFT_SCLK_PIN 18

// 创建显示屏对象 (使用硬件 SPI)
Adafruit_ST7735 tft = Adafruit_ST7735(TFT_CS_PIN, TFT_DC_PIN, TFT_RST_PIN);

// 内存配置
#define RAM_SIZE 65536      // 64KB
#define ROM_SIZE 0x8000     // 32KB per volume
#define NOR_SIZE 0x40000    // 256KB

// 全局内存
static uint8_t ram[RAM_SIZE];
static uint8_t* rom_volume0 = nullptr;
static uint8_t* nor_flash = nullptr;

// LCD 缓冲区 (160x80, 1bpp)
static uint8_t lcd_buffer[160 * 80 / 8];
static uint16_t lcd_start_addr = 0;
static bool lcd_enabled = false;

// 按键矩阵状态 (8x8)
static uint8_t keypad_matrix[8][8];

// 键盘 GPIO 引脚
const int key_row_pins[] = {25, 26, 27, 14, 12, 13, 15, 0};
const int key_col_pins[] = {32, 33, 35, 34, 39, 36, 37, 38};

// IO 寄存器定义
#define IO_BANK_SWITCH    0x00
#define IO_INT_ENABLE     0x01
#define IO_TIMER0_VALUE   0x02
#define IO_INT_STATUS     0x01
#define IO_TIMER1_VAL     0x03
#define IO_GENERAL_CTRL   0x04
#define IO_CLOCK_CTRL     0x05
#define IO_LCD_CONFIG     0x06
#define IO_PORT_CONFIG    0x07
#define IO_PORT0_DATA     0x08
#define IO_PORT1_DATA     0x09
#define IO_ROA_BBS        0x0A
#define IO_PORT3_DATA     0x0B
#define IO_TIMER01_CTRL   0x0C
#define IO_VOLUME_ID      0x0D
#define IO_LCD_SEGMENT    0x0D
#define IO_DAC_DATA       0x0E
#define IO_ZP_BSW         0x0F
#define IO_PORT0_DIR      0x0F

// 内存映射指针 (8 个 8KB 区域)
static uint8_t* memmap[8];

// 银行切换变量
static uint8_t current_bank = 0;
static uint8_t* may4000ptr = nullptr;

// 定时器相关
static bool timer0_started = false;
static uint32_t timer0_start_cycles = 0;
static uint8_t timer0_value = 0;

// CPU 频率和帧率
#define CPU_FREQ 5000000
#define FRAME_RATE 50
#define CYCLES_PER_FRAME (CPU_FREQ / FRAME_RATE)

// 函数声明
void init_memmap();
void switch_4000_to_bfff();
void fill_c000_bios_bank(uint8_t* volume_array);
uint8_t read_io(uint16_t addr);
void write_io(uint16_t addr, uint8_t value);
void update_lcd_pixel(uint16_t addr, uint8_t value);
void scan_keypad();
bool load_rom_from_fs();
void draw_lcd_frame();

// ============================================================
// 内存映射初始化
// ============================================================
void init_memmap() {
    // 映射 RAM 区域
    memmap[0] = &ram[0x0000];   // 0000-1FFF
    memmap[1] = &ram[0x2000];   // 2000-3FFF
    memmap[2] = &ram[0x4000];   // 4000-5FFF
    memmap[3] = &ram[0x6000];   // 6000-7FFF
    memmap[4] = &ram[0x8000];   // 8000-9FFF
    memmap[5] = &ram[0xA000];   // A000-BFFF
    memmap[6] = &ram[0xC000];   // C000-DFFF
    memmap[7] = &ram[0xE000];   // E000-FFFF
    
    // 初始化 IO 区域
    ram[IO_TIMER01_CTRL] = 0x28;
    ram[0x1B] = 0;  // PWM data
    ram[IO_INT_ENABLE] = 0;
    ram[IO_GENERAL_CTRL] = 0;
    ram[IO_CLOCK_CTRL] = 0;
    ram[IO_PORT0_DATA] = 0;
    ram[IO_BANK_SWITCH] = 0;
    ram[IO_PORT1_DATA] = 0;
    
    // 设置初始银行
    may4000ptr = rom_volume0 ? &rom_volume0[0] : &ram[0x4000];
    switch_4000_to_bfff();
}

void switch_4000_to_bfff() {
    if (!may4000ptr) return;
    
    memmap[2] = &may4000ptr[0x0000];   // 4000-5FFF
    memmap[3] = &may4000ptr[0x2000];   // 6000-7FFF
    memmap[4] = &may4000ptr[0x4000];   // 8000-9FFF
    memmap[5] = &may4000ptr[0x6000];   // A000-BFFF
}

void fill_c000_bios_bank(uint8_t* vol) {
    if (!vol) return;
    // BIOS bank 映射到 C000-DFFF
    memcpy(&ram[0xC000], &vol[0], 0x2000);
}

// ============================================================
// IO 读写
// ============================================================
uint8_t read_io(uint16_t addr) {
    switch (addr) {
        case 0x00:
            return ram[IO_BANK_SWITCH];
        case 0x02:
            if (timer0_started) {
                uint32_t elapsed = (ESP.getCycleCount() - timer0_start_cycles);
                timer0_value = (elapsed * 255 / CPU_FREQ) & 0xFF;
            }
            return timer0_value;
        default:
            return ram[addr];
    }
}

void write_io(uint16_t addr, uint8_t value) {
    switch (addr) {
        case 0x00:
            // 银行切换
            if (ram[IO_BANK_SWITCH] != value) {
                if (value < 0x20) {
                    // NOR flash bank
                    if (nor_flash) {
                        may4000ptr = &nor_flash[value * 0x8000];
                    }
                } else if (value >= 0x80 && rom_volume0) {
                    // ROM bank
                    may4000ptr = &rom_volume0[value * 0x8000];
                }
                switch_4000_to_bfff();
                ram[IO_BANK_SWITCH] = value;
            }
            break;
            
        case 0x05:
            // 时钟控制
            if ((ram[IO_CLOCK_CTRL] & 0x08) && ((value & 0x0F) == 0)) {
                // LCD off
                lcd_enabled = false;
            } else if (value & 0x08) {
                lcd_enabled = true;
            }
            ram[IO_CLOCK_CTRL] = value;
            break;
            
        case 0x06:
            // LCD 起始地址
            if (lcd_start_addr == 0) {
                lcd_start_addr = ((ram[IO_LCD_CONFIG] & 0x03) << 12) | (value << 4);
                Serial.printf("LCD start addr: 0x%04X\n", lcd_start_addr);
            }
            ram[IO_LCD_CONFIG] = value;
            ram[IO_PORT1_DATA] &= 0xFE;
            break;
            
        case 0x08:
            // 端口 0 - 键盘列扫描
            ram[IO_PORT3_DATA] &= 0xFE;
            break;
            
        case 0x09:
            // 端口 1 - 键盘行读取
            {
                uint8_t col = value & 0x07;
                uint8_t row_data = 0;
                for (int r = 0; r < 8; r++) {
                    if (keypad_matrix[r][col]) {
                        row_data |= (1 << r);
                    }
                }
                ram[IO_PORT1_DATA] = row_data;
            }
            break;
            
        case 0x0A:
            // ROA/BBS 银行切换
            {
                uint8_t roabbs = value & 0x0F;
                // 这里需要根据 ROA 位切换 C000 区域
                ram[IO_ROA_BBS] = value;
            }
            break;
            
        case 0x0C:
            // 定时器控制
            ram[IO_TIMER01_CTRL] = value;
            break;
            
        case 0x0D:
            // Volume ID / LCD segment 控制
            ram[IO_VOLUME_ID] = value;
            break;
            
        case 0x0F:
            // Zero page 银行切换
            ram[IO_ZP_BSW] = value;
            break;
            
        default:
            // LCD 缓冲区写入
            if (addr >= lcd_start_addr && addr < lcd_start_addr + 1600) {
                update_lcd_pixel(addr, value);
            }
            ram[addr] = value;
            break;
    }
}

// ============================================================
// LCD 更新
// ============================================================
void update_lcd_pixel(uint16_t addr, uint8_t value) {
    uint16_t offset = addr - lcd_start_addr;
    uint8_t row = offset / 20;
    uint8_t col = offset % 20;
    
    if (row >= 80 || col >= 20) return;
    
    // 每个字节包含 8 个像素
    lcd_buffer[row * 20 + col] = value;
}

void draw_lcd_frame() {
    if (!lcd_enabled) {
        tft.fillScreen(ST77XX_BLACK);
        return;
    }
    
    // 遍历 LCD 缓冲区并绘制到 ST7735
    for (int y = 0; y < 80; y++) {
        for (int x = 0; x < 160; x++) {
            uint8_t byte_val = lcd_buffer[y * 20 + (x / 8)];
            uint8_t pixel = (byte_val >> (7 - (x % 8))) & 0x01;
            
            // ST7735 是彩色 LCD，使用黑白显示
            if (pixel) {
                tft.drawPixel(x, y, ST77XX_WHITE);
            } else {
                tft.drawPixel(x, y, ST77XX_BLACK);
            }
        }
    }
}

// ============================================================
// 键盘扫描
// ============================================================
void scan_keypad() {
    // 初始化列引脚为输出
    for (int i = 0; i < 8; i++) {
        pinMode(key_col_pins[i], OUTPUT);
        digitalWrite(key_col_pins[i], HIGH);
    }
    
    // 初始化行引脚为输入带上拉
    for (int i = 0; i < 8; i++) {
        pinMode(key_row_pins[i], INPUT_PULLUP);
    }
    
    // 逐列扫描
    for (int col = 0; col < 8; col++) {
        // 激活当前列 (低电平)
        digitalWrite(key_col_pins[col], LOW);
        delayMicroseconds(10);
        
        // 读取所有行
        for (int row = 0; row < 8; row++) {
            keypad_matrix[row][col] = !digitalRead(key_row_pins[row]);
        }
        
        // 关闭当前列
        digitalWrite(key_col_pins[col], HIGH);
    }
}

// ============================================================
// ROM 加载
// ============================================================
bool load_rom_from_fs() {
    if (!LittleFS.begin()) {
        Serial.println("LittleFS mount failed");
        return false;
    }
    
    File rom_file = LittleFS.open(ROM_FILE_PATH, "r");
    if (!rom_file) {
        Serial.printf("ROM file not found: %s\n", ROM_FILE_PATH);
        return false;
    }
    
    size_t rom_size = rom_file.size();
    Serial.printf("ROM size: %d bytes\n", rom_size);
    
    rom_volume0 = (uint8_t*)malloc(rom_size);
    if (!rom_volume0) {
        Serial.println("Failed to allocate ROM memory");
        rom_file.close();
        return false;
    }
    
    size_t read_bytes = rom_file.read(rom_volume0, rom_size);
    Serial.printf("Read %d bytes from ROM\n", read_bytes);
    
    rom_file.close();
    
    // 尝试加载 NOR flash
    File nor_file = LittleFS.open(NOR_FILE_PATH, "r");
    if (nor_file) {
        size_t nor_size = nor_file.size();
        nor_flash = (uint8_t*)malloc(nor_size);
        if (nor_flash) {
            nor_file.read(nor_flash, nor_size);
            Serial.printf("Loaded NOR flash: %d bytes\n", nor_size);
        }
        nor_file.close();
    }
    
    return true;
}

// ============================================================
// 简化 CPU 执行循环
// ============================================================
volatile uint32_t cpu_cycles = 0;
volatile uint16_t reg_pc = 0;
volatile uint8_t reg_a = 0, reg_x = 0, reg_y = 0;
volatile uint16_t reg_sp = 0x01FF;
volatile uint8_t flag_z = 0, flag_n = 0, flag_c = 0, flag_i = 0;

// 简化的内存读取
uint8_t cpu_read_mem(uint16_t addr) {
    if (addr < 0x40 || addr >= 0x4000) {
        // IO 区域或 RAM
        if (addr < 0x40) {
            return read_io(addr);
        }
        return ram[addr];
    }
    // 使用内存映射
    return memmap[addr >> 13][addr & 0x1FFF];
}

void cpu_write_mem(uint16_t addr, uint8_t value) {
    if (addr < 0x40 || addr >= 0x4000) {
        if (addr < 0x40) {
            write_io(addr, value);
            return;
        }
    }
    // LCD 缓冲区特殊处理
    if (addr >= lcd_start_addr && addr < lcd_start_addr + 1600) {
        update_lcd_pixel(addr, value);
    }
    ram[addr] = value;
}

// 最简化的 6502 指令执行 (仅支持基本指令集用于启动)
void cpu_execute_one() {
    uint8_t opcode = cpu_read_mem(reg_pc);
    reg_pc = (reg_pc + 1) & 0xFFFF;
    
    // 简化的指令解码 - 实际项目需要完整实现
    switch (opcode) {
        case 0x00: // BRK
            reg_pc = (reg_pc + 1) & 0xFFFF;
            ram[reg_sp--] = reg_pc >> 8;
            ram[reg_sp--] = reg_pc & 0xFF;
            ram[reg_sp--] = 0x30;  // flags
            flag_i = 1;
            reg_pc = (cpu_read_mem(0xFFFF) << 8) | cpu_read_mem(0xFFFE);
            cpu_cycles += 7;
            break;
            
        case 0xA9: // LDA #imm
            reg_a = cpu_read_mem(reg_pc++);
            flag_z = (reg_a == 0);
            flag_n = reg_a & 0x80;
            cpu_cycles += 2;
            break;
            
        case 0xA2: // LDX #imm
            reg_x = cpu_read_mem(reg_pc++);
            flag_z = (reg_x == 0);
            flag_n = reg_x & 0x80;
            cpu_cycles += 2;
            break;
            
        case 0xA0: // LDY #imm
            reg_y = cpu_read_mem(reg_pc++);
            flag_z = (reg_y == 0);
            flag_n = reg_y & 0x80;
            cpu_cycles += 2;
            break;
            
        case 0x8D: // STA abs
            {
                uint16_t addr = cpu_read_mem(reg_pc) | (cpu_read_mem(reg_pc + 1) << 8);
                reg_pc += 2;
                cpu_write_mem(addr, reg_a);
                cpu_cycles += 4;
            }
            break;
            
        case 0x4C: // JMP abs
            reg_pc = cpu_read_mem(reg_pc) | (cpu_read_mem(reg_pc + 1) << 8);
            cpu_cycles += 3;
            break;
            
        case 0xEA: // NOP
            cpu_cycles += 2;
            break;
            
        default:
            // 未知指令，跳过
            cpu_cycles += 1;
            break;
    }
}

// ============================================================
// Arduino 设置和循环
// ============================================================
unsigned long last_frame_time = 0;
uint32_t frame_cycles = 0;

void setup() {
    Serial.begin(115200);
    delay(1000);
    
    Serial.println("\n=== ESP32 Wenquxing Emulator ===");
    Serial.println("Initializing hardware...");
    
    // 初始化 LCD
    tft.initR(INITR_BLACKTAB);
    tft.setRotation(1);  // 横向
    tft.fillScreen(ST77XX_BLACK);
    tft.setTextSize(1);
    tft.setTextColor(ST77XX_GREEN);
    tft.setCursor(0, 0);
    tft.println("Wenquxing NC1020");
    tft.println("ESP32 Port");
    
    // 加载 ROM
    Serial.println("Loading ROM...");
    if (!load_rom_from_fs()) {
        tft.setTextColor(ST77XX_RED);
        tft.println("ROM load failed!");
        tft.println("Please upload ROM files");
        tft.println("to LittleFS using tool.");
        while (1) {
            delay(1000);
        }
    }
    
    // 初始化内存映射
    init_memmap();
    
    // 初始化键盘引脚
    for (int i = 0; i < 8; i++) {
        pinMode(key_col_pins[i], OUTPUT);
        digitalWrite(key_col_pins[i], HIGH);
        pinMode(key_row_pins[i], INPUT_PULLUP);
    }
    
    // 从复位向量获取初始 PC
    reg_pc = (cpu_read_mem(0xFFFD) << 8) | cpu_read_mem(0xFFFC);
    
    Serial.printf("Reset vector: 0x%04X\n", reg_pc);
    Serial.println("Emulation started!");
    
    tft.fillScreen(ST77XX_BLACK);
    tft.setTextColor(ST77XX_WHITE);
    tft.setCursor(0, 0);
    tft.println("Running...");
    
    last_frame_time = micros();
}

void loop() {
    // 计算帧时间
    unsigned long current_time = micros();
    unsigned long elapsed = current_time - last_frame_time;
    
    // 目标帧率 50Hz = 20ms per frame
    if (elapsed >= 20000) {
        last_frame_time = current_time;
        
        // 扫描键盘
        scan_keypad();
        
        // 更新 LCD 显示
        draw_lcd_frame();
        
        // 重置周期计数器
        frame_cycles = 0;
    }
    
    // 执行 CPU 指令直到达到本帧周期数
    uint32_t target_cycles = frame_cycles + (CYCLES_PER_FRAME / 1000);  // 每 loop 迭代执行一小部分
    
    while (frame_cycles < target_cycles) {
        cpu_execute_one();
        frame_cycles++;
    }
    
    // 让出一点时间给其他任务
    delayMicroseconds(100);
}
