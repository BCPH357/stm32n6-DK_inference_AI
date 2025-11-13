#!/usr/bin/env python3
"""
Script to change Zero-DCE optimization from O1 to O2 (Time optimization)
This is a quick test to see if O2 reduces memory reuse and fixes the inference failure.

Usage:
    python change_to_O2.py

What it does:
    1. Backs up DK_TUTO.ioc
    2. Changes NeuralARTProfile from "n6-allmems-O1" to "n6-allmems-O2"
    3. Saves the modified file

After running this script:
    1. Open DK_TUTO.ioc in STM32CubeMX
    2. Click "Generate Code"
    3. Build and test the project
"""

import os
import shutil
from datetime import datetime

# File paths
IOC_FILE = "DK_TUTO.ioc"
BACKUP_DIR = "backups"

# The hash for the zero-dce model
ZERODCE_HASH = "5b16038bc79485ba8463914652475be155c4db94df773f256c33a86429541d6c"

def create_backup(file_path):
    """Create a timestamped backup of the file"""
    if not os.path.exists(BACKUP_DIR):
        os.makedirs(BACKUP_DIR)

    timestamp = datetime.now().strftime("%Y%m%d_%H%M%S")
    backup_name = f"{os.path.basename(file_path)}.backup_{timestamp}_before_O2"
    backup_path = os.path.join(BACKUP_DIR, backup_name)

    shutil.copy2(file_path, backup_path)
    print(f"✅ Backup created: {backup_path}")
    return backup_path

def change_optimization_to_O2(file_path):
    """Change optimization from O1 to O2 in .ioc file"""
    print(f"\n📝 Reading {file_path}...")

    with open(file_path, 'r', encoding='utf-8') as f:
        content = f.read()

    print(f"   File size: {len(content)} bytes")

    # Find the line to modify
    old_line = f"STMicroelectronics.X-CUBE-AI.10.2.0_Appli.NeuralARTProfile-{ZERODCE_HASH}=n6-allmems-O1"
    new_line = f"STMicroelectronics.X-CUBE-AI.10.2.0_Appli.NeuralARTProfile-{ZERODCE_HASH}=n6-allmems-O2"

    if old_line not in content:
        print(f"\n❌ ERROR: Could not find the O1 configuration line")
        print(f"   Expected: {old_line}")

        # Try to find what's actually there
        search_pattern = f"NeuralARTProfile-{ZERODCE_HASH}"
        if search_pattern in content:
            # Find the full line
            lines = content.split('\n')
            for line in lines:
                if search_pattern in line:
                    print(f"   Found instead: {line}")
        else:
            print(f"   Could not find any NeuralARTProfile for Zero-DCE model")

        return False

    # Make the replacement
    modified_content = content.replace(old_line, new_line)

    # Verify the change was made
    if modified_content == content:
        print(f"\n❌ ERROR: Content was not modified")
        return False

    # Write the modified content
    print(f"\n💾 Writing modified file...")
    with open(file_path, 'w', encoding='utf-8') as f:
        f.write(modified_content)

    print(f"✅ Successfully changed optimization from O1 to O2")
    print(f"\n📋 Change summary:")
    print(f"   FROM: n6-allmems-O1 (Default optimization)")
    print(f"   TO:   n6-allmems-O2 (Time optimization)")

    return True

def main():
    print("="*70)
    print("  Zero-DCE Optimization Change: O1 → O2")
    print("="*70)

    # Check if file exists
    if not os.path.exists(IOC_FILE):
        print(f"\n❌ ERROR: {IOC_FILE} not found")
        print(f"   Current directory: {os.getcwd()}")
        print(f"   Please run this script from the project root directory")
        return 1

    # Create backup
    backup_path = create_backup(IOC_FILE)

    # Make the change
    success = change_optimization_to_O2(IOC_FILE)

    if not success:
        print(f"\n⚠️  Restoring from backup...")
        shutil.copy2(backup_path, IOC_FILE)
        print(f"✅ Original file restored")
        return 1

    # Success message
    print("\n" + "="*70)
    print("✅ Configuration updated successfully!")
    print("="*70)
    print("\n📌 NEXT STEPS:")
    print("   1. Open DK_TUTO.ioc in STM32CubeMX")
    print("   2. Click 'Generate Code' button")
    print("   3. Build the project in STM32CubeIDE")
    print("   4. Flash and test on the STM32N6 board")
    print()
    print("🔍 What to expect:")
    print("   - O2 optimization focuses on speed, not memory")
    print("   - May reduce aggressive memory reuse")
    print("   - Memory usage might increase slightly")
    print("   - If inference still fails, try Option 2 (User Buffers)")
    print()
    print("📊 To revert:")
    print(f"   Restore from: {backup_path}")
    print("="*70)

    return 0

if __name__ == "__main__":
    exit(main())
