#ifndef M65C02_H
#define M65C02_H

#include <stdint.h>
#include <stddef.h>

// 内存映射区域定义
#define MAP_0000 0
#define MAP_2000 1
#define MAP_4000 2
#define MAP_6000 3
#define MAP_8000 4
#define MAP_A000 5
#define MAP_C000 6
#define MAP_E000 7

class M65C02Context {
public:
    uint8_t* ram;           // 64KB RAM
    uint8_t** memmap;       // 8 个 8KB 内存区域指针
    bool* io_read_map;      // IO 读映射表
    bool* io_write_map;     // IO 写映射表
    
    // IO 回调函数指针类型
    typedef uint8_t (*io_read_func)(uint16_t addr);
    typedef void (*io_write_func)(uint16_t addr, uint8_t value);
    
    io_read_func io_read;
    io_write_func io_write;
    
    uint32_t cycles;
    uint8_t reg_a;
    uint8_t reg_x;
    uint8_t reg_y;
    uint16_t reg_pc;
    uint16_t reg_sp;
    
    // 状态标志
    uint8_t flag_c;  // Carry
    uint8_t flag_z;  // Zero
    uint8_t flag_i;  // Interrupt disable
    uint8_t flag_d;  // Decimal mode
    uint8_t flag_b;  // Break
    uint8_t flag_u;  // Unused (always 1)
    uint8_t flag_v;  // Overflow
    uint8_t flag_n;  // Negative
    
    uint8_t irq;
    uint8_t nmi;
    uint8_t wai;
    uint8_t stp;
    
    uint8_t _code;
    uint16_t _addr;
    uint8_t _tmp1;
    uint8_t _tmp2;
    
    uint32_t _counters[256];
    
    M65C02Context();
    ~M65C02Context();
    
    uint8_t get_reg_ps();
    void set_reg_ps(uint8_t ps);
    
    void execute();
    void doIrq();
    void doNmi();
    void reset();
    
private:
    uint8_t read_mem(uint16_t addr);
    void write_mem(uint16_t addr, uint8_t value);
    uint16_t get_addr_zp();
    uint16_t get_addr_abs();
    uint16_t get_addr_ind_x();
    uint16_t get_addr_ind_y();
    
    // 指令执行函数表
    static void (*op_func_tbl[256])(M65C02Context* ctx);
};

#endif // M65C02_H
