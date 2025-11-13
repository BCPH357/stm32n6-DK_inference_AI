#!/usr/bin/env python3
"""
Fix buffer addresses in network_zerodce.c to use user-allocated buffers.
This script modifies the auto-generated code to use our manually specified addresses.

User Buffer Allocation Strategy:
  - Input  buffer (Input_0_out_0):      0x34270000 (AXISRAM4)
  - Output buffer 1 (Transpose_123):    0x34350000 (AXISRAM6)
  - Output buffer 2 (Transpose_125):    0x3436B000 (AXISRAM6 + 108KB)
  - Output buffer 3 (Transpose_128):    0x90000000 (HyperRAM)
"""

import os
import shutil
from datetime import datetime

NETWORK_FILE = r"D:\stm32n6-DK_inference_AI\Appli\X-CUBE-AI\App\network_zerodce.c"

# User-defined buffer addresses
USER_INPUT_ADDR   = "0x34270000UL"  # AXISRAM4 - Input
USER_OUTPUT1_ADDR = "0x34350000UL"  # AXISRAM6 - Output 1 (enhanced image)
USER_OUTPUT2_ADDR = "0x3436B000UL"  # AXISRAM6 - Output 2 (intermediate)
USER_OUTPUT3_ADDR = "0x90000000UL"  # HyperRAM - Output 3 (curves)

def backup_file(file_path):
    """Create a timestamped backup of the file."""
    timestamp = datetime.now().strftime("%Y%m%d_%H%M%S")
    backup_path = f"{file_path}.backup_{timestamp}"
    shutil.copy2(file_path, backup_path)
    print(f"[OK] Backup created: {backup_path}")
    return backup_path

def modify_buffer_addresses(file_path):
    """Modify buffer addresses in network_zerodce.c"""

    print("\n" + "="*80)
    print("Starting buffer address modification...")
    print("="*80 + "\n")

    with open(file_path, 'r', encoding='utf-8') as f:
        lines = f.readlines()

    modifications = []
    modified_lines = []

    for i, line in enumerate(lines):
        line_num = i + 1
        modified = False

        # Check for Input_0_out_0 buffer (line ~14108)
        if '.name = "Input_0_out_0"' in line:
            # Next line should have addr_base
            if i + 1 < len(lines):
                next_line = lines[i + 1]
                if '.addr_base' in next_line:
                    old_line = next_line
                    # Replace address and comment
                    new_line = f'      .addr_base = {{(unsigned char *)({USER_INPUT_ADDR}) /* USER BUFFER - AXISRAM4 */}},\n'
                    lines[i + 1] = new_line
                    modifications.append({
                        'line': line_num + 1,
                        'buffer': 'Input_0_out_0 (Input)',
                        'old': old_line.strip(),
                        'new': new_line.strip()
                    })
                    # Also set is_user_allocated flag (5 lines down, ~14112)
                    if i + 5 < len(lines) and '.is_user_allocated' in lines[i + 5]:
                        lines[i + 5] = '      .is_user_allocated = 1,\n'
                        print(f"  [Line {line_num + 5}] Set is_user_allocated = 1 for Input_0_out_0")

        # Check for Transpose_123_out_0 buffer (line ~14848)
        elif '.name = "Transpose_123_out_0"' in line:
            if i + 1 < len(lines):
                next_line = lines[i + 1]
                if '.addr_base' in next_line:
                    old_line = next_line
                    new_line = f'      .addr_base = {{(unsigned char *)({USER_OUTPUT1_ADDR}) /* USER BUFFER - AXISRAM6 */}},\n'
                    lines[i + 1] = new_line
                    modifications.append({
                        'line': line_num + 1,
                        'buffer': 'Transpose_123_out_0 (Output 1 - Enhanced)',
                        'old': old_line.strip(),
                        'new': new_line.strip()
                    })
                    # Set is_user_allocated flag
                    if i + 5 < len(lines) and '.is_user_allocated' in lines[i + 5]:
                        lines[i + 5] = '      .is_user_allocated = 1,\n'
                        print(f"  [Line {line_num + 5}] Set is_user_allocated = 1 for Transpose_123_out_0")

        # Check for Transpose_125_out_0 buffer (line ~14872)
        elif '.name = "Transpose_125_out_0"' in line:
            if i + 1 < len(lines):
                next_line = lines[i + 1]
                if '.addr_base' in next_line:
                    old_line = next_line
                    new_line = f'      .addr_base = {{(unsigned char *)({USER_OUTPUT2_ADDR}) /* USER BUFFER - AXISRAM6 */}},\n'
                    lines[i + 1] = new_line
                    modifications.append({
                        'line': line_num + 1,
                        'buffer': 'Transpose_125_out_0 (Output 2 - Intermediate)',
                        'old': old_line.strip(),
                        'new': new_line.strip()
                    })
                    # Set is_user_allocated flag
                    if i + 5 < len(lines) and '.is_user_allocated' in lines[i + 5]:
                        lines[i + 5] = '      .is_user_allocated = 1,\n'
                        print(f"  [Line {line_num + 5}] Set is_user_allocated = 1 for Transpose_125_out_0")

        # Check for Transpose_128_out_0 buffer (line ~14896)
        elif '.name = "Transpose_128_out_0"' in line:
            if i + 1 < len(lines):
                next_line = lines[i + 1]
                if '.addr_base' in next_line:
                    old_line = next_line
                    new_line = f'      .addr_base = {{(unsigned char *)({USER_OUTPUT3_ADDR}) /* USER BUFFER - HyperRAM */}},\n'
                    lines[i + 1] = new_line
                    modifications.append({
                        'line': line_num + 1,
                        'buffer': 'Transpose_128_out_0 (Output 3 - Curves)',
                        'old': old_line.strip(),
                        'new': new_line.strip()
                    })
                    # Set is_user_allocated flag
                    if i + 5 < len(lines) and '.is_user_allocated' in lines[i + 5]:
                        lines[i + 5] = '      .is_user_allocated = 1,\n'
                        print(f"  [Line {line_num + 5}] Set is_user_allocated = 1 for Transpose_128_out_0")

    # Write modified content back
    with open(file_path, 'w', encoding='utf-8') as f:
        f.writelines(lines)

    # Print modification report
    print("\n" + "="*80)
    print("MODIFICATION REPORT")
    print("="*80)
    print(f"\nTotal modifications: {len(modifications)}")
    print("\nDetails:\n")

    for mod in modifications:
        print(f"  Buffer: {mod['buffer']}")
        print(f"  Line: {mod['line']}")
        print(f"  Old: {mod['old']}")
        print(f"  New: {mod['new']}")
        print()

    print("="*80)
    print("[OK] File modification completed successfully!")
    print("="*80)

    return len(modifications)

def main():
    print("\n" + "="*80)
    print("Fix Buffer Addresses - User Allocated Buffers")
    print("="*80)

    print(f"\nTarget file: {NETWORK_FILE}")

    if not os.path.exists(NETWORK_FILE):
        print(f"\n[ERROR] File not found: {NETWORK_FILE}")
        return 1

    print(f"\nFile size: {os.path.getsize(NETWORK_FILE):,} bytes")

    # Create backup
    backup_path = backup_file(NETWORK_FILE)

    # Modify addresses
    num_mods = modify_buffer_addresses(NETWORK_FILE)

    if num_mods == 4:
        print("\nSUCCESS: All 4 buffers modified correctly!")
        print("\nNext steps:")
        print("  1. Rebuild the project in STM32CubeIDE")
        print("  2. Flash to the board")
        print("  3. Check serial output for buffer addresses")
        print("  4. Look for 'ret=1 (WFE)' instead of 'ret=0' on first epoch")
    else:
        print(f"\nWARNING: Expected 4 modifications, got {num_mods}")
        print(f"Please check the file manually.")

    print("\n" + "="*80)
    print(f"Backup file: {backup_path}")
    print("="*80 + "\n")

    return 0

if __name__ == "__main__":
    exit(main())
