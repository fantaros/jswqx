#!/usr/bin/env python3
"""
文曲星 ROM 转换工具
将原始的 .fls 文件转换为 ESP32 可用的二进制格式
"""

import sys
import os

def convert_fls_to_bin(fls_path, output_path):
    if not os.path.exists(fls_path):
        print(f"Error: File not found: {fls_path}")
        return False
    
    with open(fls_path, 'rb') as f:
        data = f.read()
    
    print(f"Input file: {fls_path}")
    print(f"File size: {len(data)} bytes ({len(data) // 1024} KB)")
    
    if len(data) % 0x8000 != 0:
        print(f"Warning: File size is not a multiple of 32KB")
    
    output_data = bytearray()
    
    for i in range(0, len(data), 0x8000):
        bank = data[i:i+0x8000]
        if len(bank) < 0x8000:
            bank = bank + b'\xFF' * (0x8000 - len(bank))
        
        first_4k = bank[0:0x4000]
        second_4k = bank[0x4000:0x8000]
        
        output_data.extend(second_4k)
        output_data.extend(first_4k)
    
    with open(output_path, 'wb') as f:
        f.write(output_data)
    
    print(f"Output file: {output_path}")
    print(f"Output size: {len(output_data)} bytes")
    print("Conversion complete!")
    
    return True

def main():
    if len(sys.argv) < 3:
        print("Usage: python convert_rom.py <input.fls> <output.bin>")
        sys.exit(1)
    
    input_file = sys.argv[1]
    output_file = sys.argv[2]
    
    if convert_fls_to_bin(input_file, output_file):
        sys.exit(0)
    else:
        sys.exit(1)

if __name__ == "__main__":
    main()
