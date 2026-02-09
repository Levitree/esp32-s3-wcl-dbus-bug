#!/usr/bin/env python3
"""Generate C header from TEE binary blob."""

import subprocess
import sys
import re

def get_symbol_offset(elf_file, symbol_name, base_addr):
    """Extract symbol address from ELF and calculate offset from base."""
    try:
        result = subprocess.run(
            ['xtensa-esp32s3-elf-nm', elf_file],
            capture_output=True, text=True, check=True
        )
        for line in result.stdout.splitlines():
            parts = line.split()
            if len(parts) >= 3 and parts[2] == symbol_name:
                addr = int(parts[0], 16)
                return addr - base_addr
    except Exception as e:
        print(f"Warning: Could not extract {symbol_name}: {e}", file=sys.stderr)
    return None

def main():
    if len(sys.argv) != 4:
        print(f"Usage: {sys.argv[0]} <input.bin> <input.elf> <output.h>", file=sys.stderr)
        sys.exit(1)

    bin_file = sys.argv[1]
    elf_file = sys.argv[2]
    output_file = sys.argv[3]

    base_addr = 0x600FE000

    with open(bin_file, 'rb') as f:
        data = f.read()

    # Extract key symbol offsets from ELF
    entry_check_offset = get_symbol_offset(elf_file, '_xt_syscall_exc', base_addr)

    with open(output_file, 'w') as f:
        f.write("/* Auto-generated TEE blob data */\n")
        f.write("#pragma once\n")
        f.write("#include <stdint.h>\n\n")
        f.write(f"#define TEE_BLOB_LOAD_ADDR 0x{base_addr:08X}\n")
        f.write(f"#define TEE_BLOB_SIZE {len(data)}\n")
        if entry_check_offset is not None:
            f.write(f"#define TEE_ENTRY_CHECK_OFFSET 0x{entry_check_offset:03X}\n")
        f.write("\n")
        f.write(f"static const uint32_t tee_blob_size = {len(data)};\n\n")
        f.write("static const uint8_t tee_blob_data[] = {\n")

        for i, byte in enumerate(data):
            if i % 12 == 0:
                f.write("    ")
            f.write(f"0x{byte:02x}")
            if i < len(data) - 1:
                f.write(", ")
            if (i + 1) % 12 == 0:
                f.write("\n")

        if len(data) % 12 != 0:
            f.write("\n")
        f.write("};\n")

if __name__ == "__main__":
    main()
