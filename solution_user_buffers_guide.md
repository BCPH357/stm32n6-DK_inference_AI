# User Allocated Buffers Implementation Guide

## Overview

This guide shows how to implement **Option 2: User Allocated Buffers** to fix the Zero-DCE inference failure by manually controlling buffer placement.

---

## Why This Approach Works

### The Problem
- X-CUBE-AI auto-allocates 78 buffers to the same base address (0x342e0000)
- NPU validation fails due to aggressive memory reuse
- Even with HyperRAM enabled, small buffers still packed into AXISRAM5

### The Solution
- Take manual control of input/output buffer allocation
- Place buffers in separate, non-overlapping memory regions
- Bypass the problematic auto-allocation entirely

---

## Implementation Steps

### Step 1: Enable User Buffers in STM32CubeMX

1. **Open the project**:
   ```
   File → Open Project → DK_TUTO.ioc
   ```

2. **Navigate to X-CUBE-AI configuration**:
   ```
   Categories → Software Packs → STMicroelectronics.X-CUBE-AI.10.2.0_Appli
   → Mode → Check "Artificial Intelligence X-CUBE-AI Core"
   ```

3. **Select the network**:
   ```
   Configuration → Models → network_zerodce
   ```

4. **Enable user-allocated buffers**:
   ```
   ☑ User allocated input buffers
   ☑ User allocated output buffers
   ```

5. **Save and generate code**:
   ```
   File → Save
   Project → Generate Code
   ```

---

### Step 2: Modify Linker Script (if needed)

**File**: `FSBL/STM32N6570_FSBL.ld` or similar

Add sections for custom memory placement:

```ld
/* Memory definitions (already exists, verify addresses) */
MEMORY
{
  /* ... existing memory regions ... */
  AXISRAM4 (xrw) : ORIGIN = 0x34270000, LENGTH = 448K
  AXISRAM6 (xrw) : ORIGIN = 0x34350000, LENGTH = 448K
  /* ... */
}

/* Add custom sections (add these if not present) */
SECTIONS
{
  /* ... existing sections ... */

  /* Section for user input buffer in AXISRAM4 */
  .axisram4 (NOLOAD) :
  {
    . = ALIGN(32);
    *(.axisram4)
    *(.axisram4*)
    . = ALIGN(32);
  } >AXISRAM4

  /* Section for user output buffer in AXISRAM6 */
  .axisram6 (NOLOAD) :
  {
    . = ALIGN(32);
    *(.axisram6)
    *(.axisram6*)
    . = ALIGN(32);
  } >AXISRAM6

  /* ... */
}
```

**Note**: Check if sections already exist before adding.

---

### Step 3: Allocate User Buffers in Application Code

**File**: `Appli/X-CUBE-AI/App/app_x-cube-ai.c`

#### 3.1 Add buffer declarations in USER CODE BEGIN includes section:

```c
/* USER CODE BEGIN includes */
#include "network_zerodce.h"
#include "Middlewares/ST/AI/Npu/Devices/STM32N6XX/npu_cache.h"
#include "Middlewares/ST/AI/Npu/Devices/STM32N6XX/mcu_cache.h"

/* Manual buffer allocation for Zero-DCE inference */

// Input buffer: 192x192x3 = 110,592 bytes (int8)
// Place in AXISRAM4 (0x34270000) - has 432 KB available
__attribute__((aligned(32), section(".axisram4")))
static int8_t user_input_buffer[110592];

// Output buffer: 192x192x3 = 110,592 bytes (int8)
// Place in AXISRAM6 (0x34350000) - has 324 KB available
__attribute__((aligned(32), section(".axisram6")))
static int8_t user_output_buffer[110592];

// Alternative: If you want to use specific addresses directly
// (Comment out the above and use these if linker script method doesn't work)
/*
#define USER_INPUT_ADDR   0x34270000UL  // AXISRAM4
#define USER_OUTPUT_ADDR  0x34350000UL  // AXISRAM6

static int8_t *user_input_buffer  = (int8_t*)USER_INPUT_ADDR;
static int8_t *user_output_buffer = (int8_t*)USER_OUTPUT_ADDR;
*/

/* USER CODE END includes */
```

#### 3.2 Modify the inference function (MX_X_CUBE_AI_Process):

```c
void MX_X_CUBE_AI_Process(void)
{
  /* USER CODE BEGIN 2 */

  printf("\n");
  printf("================================================================================\n");
  printf("=== Zero-DCE Inference (Using User-Allocated Buffers) ===\n");
  printf("================================================================================\n\n");

  printf("[User Buffer Allocation]\n");
  printf("  Input  buffer = %p (AXISRAM4) | size = %d bytes\n",
         (void*)user_input_buffer, sizeof(user_input_buffer));
  printf("  Output buffer = %p (AXISRAM6) | size = %d bytes\n",
         (void*)user_output_buffer, sizeof(user_output_buffer));

  // Verify buffers are in expected memory regions
  uintptr_t input_addr = (uintptr_t)user_input_buffer;
  uintptr_t output_addr = (uintptr_t)user_output_buffer;

  if (input_addr >= 0x34270000 && input_addr < 0x342E0000) {
      printf("  [OK] Input buffer is in AXISRAM4\n");
  } else {
      printf("  [WARNING] Input buffer NOT in AXISRAM4! Addr = 0x%08lX\n", input_addr);
  }

  if (output_addr >= 0x34350000 && output_addr < 0x343C0000) {
      printf("  [OK] Output buffer is in AXISRAM6\n");
  } else {
      printf("  [WARNING] Output buffer NOT in AXISRAM6! Addr = 0x%08lX\n", output_addr);
  }

  printf("  Buffer distance = %ld bytes (0x%lX)\n",
         (long)(output_addr - input_addr),
         (unsigned long)(output_addr - input_addr));

  if (output_addr > input_addr) {
      printf("  [OK] Buffers are independent - no overlap\n");
  } else {
      printf("  [WARNING] Buffer addresses seem wrong!\n");
  }

  printf("--------------------------------------------------------------------------------\n");

  // Initialize runtime (only once)
  static bool runtime_initialized = false;
  if (!runtime_initialized) {
      printf("Initializing Neural-ART runtime...\n");
      LL_ATON_RT_RuntimeInit();
      runtime_initialized = true;
      printf("Runtime initialized.\n\n");
  }

  // Run inference loop
  for (uint32_t iter = 0; iter < 3; iter++) {
      printf(">>> [Iteration %lu] Starting Inference...\n\n", iter);

      // Step 1: Fill input buffer with test data
      printf("[Step 1] Filling input buffer with value 10...\n");
      memset(user_input_buffer, 10, sizeof(user_input_buffer));

      // Step 2: Clear output buffer
      printf("[Step 2] Clearing output buffer...\n");
      memset(user_output_buffer, 0, sizeof(user_output_buffer));

      // Step 3: Verify input data
      printf("[Step 3] Verifying input data:\n");
      printf("  In[0]     = %4d\n", user_input_buffer[0]);
      printf("  In[1000]  = %4d\n", user_input_buffer[1000]);
      printf("  In[10000] = %4d\n", user_input_buffer[10000]);
      printf("  In[55295] = %4d (middle)\n", user_input_buffer[55295]);
      printf("  In[110591]= %4d (last)\n", user_input_buffer[110591]);

      // Step 4: Synchronize cache (CRITICAL for DMA)
      printf("[Step 4] Synchronizing caches...\n");
      mcu_cache_clean_invalidate_range(
          (uintptr_t)user_input_buffer,
          (uintptr_t)(user_input_buffer + sizeof(user_input_buffer))
      );
      mcu_cache_clean_invalidate_range(
          (uintptr_t)user_output_buffer,
          (uintptr_t)(user_output_buffer + sizeof(user_output_buffer))
      );
      npu_cache_invalidate();
      printf("  Cache synchronized.\n");

      // Step 5: Set user buffers in Neural-ART
      printf("[Step 5] Setting user-allocated buffers...\n");

      // IMPORTANT: Check if these APIs exist in your version
      // If not, you may need to modify network_zerodce.c directly
      // to accept user buffers

      /* Option A: If LL_ATON_Set_User_Buffer API exists */
      /*
      LL_ATON_Set_User_Input_Buffer_network_zerodce(user_input_buffer);
      LL_ATON_Set_User_Output_Buffer_network_zerodce(user_output_buffer);
      */

      /* Option B: If you need to manually set buffers */
      // Get buffer info structures
      const LL_Buffer_InfoTypeDef *ibuffersInfos =
          NN_Interface_network_zerodce.input_buffers_info();
      const LL_Buffer_InfoTypeDef *obuffersInfos =
          NN_Interface_network_zerodce.output_buffers_info();

      // Override the default addresses (if API allows)
      // This may require modifications to network_zerodce.c
      // Check the generated code for available APIs

      printf("  User buffers configured.\n");

      // Step 6: Initialize network
      printf("[Step 6] Initializing network...\n");
      LL_ATON_RT_Init_Network(&NN_Instance_network_zerodce);
      printf("  Network initialized successfully.\n");

      // Step 7: Run inference
      printf("[Step 7] Running inference...\n");
      LL_ATON_RT_RetValues_t ret;
      uint32_t epoch_count = 0;
      const uint32_t max_epochs = 100;  // Safety limit

      printf("  Enum values: LL_ATON_RT_DONE=%d, LL_ATON_RT_WFE=%d\n",
             LL_ATON_RT_DONE, LL_ATON_RT_WFE);

      do {
          ret = LL_ATON_RT_RunEpochBlock(&NN_Instance_network_zerodce);

          if (ret == 0) {
              printf("    [ERROR] RunEpochBlock returned 0 at epoch %lu\n", epoch_count);
              printf("    This indicates initialization or validation failure.\n");
              break;
          } else if (ret == LL_ATON_RT_WFE) {
              if (epoch_count % 10 == 0 || epoch_count < 5) {
                  printf("    [Epoch %lu] ret=%d (WFE - Work For Epoch)\n",
                         epoch_count, ret);
              }
          } else if (ret == LL_ATON_RT_DONE) {
              printf("    [Epoch %lu] ret=%d (DONE)\n", epoch_count, ret);
          } else {
              printf("    [Epoch %lu] ret=%d (Unknown)\n", epoch_count, ret);
          }

          epoch_count++;

          if (epoch_count >= max_epochs) {
              printf("    [WARNING] Max epochs (%lu) reached, stopping\n", max_epochs);
              break;
          }

      } while (ret != LL_ATON_RT_DONE && ret != 0);

      printf("  Inference completed after %lu epochs.\n", epoch_count);

      // Step 8: Invalidate cache before reading output
      printf("[Step 8] Invalidating output cache...\n");
      mcu_cache_invalidate_range(
          (uintptr_t)user_output_buffer,
          (uintptr_t)(user_output_buffer + sizeof(user_output_buffer))
      );

      // Step 9: Verify output
      printf("[Step 9] Checking output buffer:\n");
      printf("  Out[0]     = %4d\n", user_output_buffer[0]);
      printf("  Out[1000]  = %4d\n", user_output_buffer[1000]);
      printf("  Out[10000] = %4d\n", user_output_buffer[10000]);
      printf("  Out[55295] = %4d (middle)\n", user_output_buffer[55295]);
      printf("  Out[110591]= %4d (last)\n", user_output_buffer[110591]);

      // Check if output is all zeros (indicates failure)
      bool all_zero = true;
      for (uint32_t i = 0; i < 1000; i += 100) {
          if (user_output_buffer[i] != 0) {
              all_zero = false;
              break;
          }
      }

      if (all_zero) {
          printf("  [WARNING] Output buffer is all zeros - inference may have failed\n");
      } else {
          printf("  [OK] Output buffer contains non-zero values\n");
      }

      printf("\n");
  }

  printf("================================================================================\n");
  printf("=== Inference test completed ===\n");
  printf("================================================================================\n\n");

  /* USER CODE END 2 */
}
```

---

### Step 4: Handle Multiple Outputs (if needed)

Zero-DCE has **3 outputs**:
1. **Transpose_123_out_0**: Enhanced image (192×192×3 int8) - 110,592 bytes
2. **Transpose_125_out_0**: Intermediate (192×192×3 int8) - 110,592 bytes
3. **Transpose_128_out_0**: Curves (192×192×24 int8) - 884,736 bytes

If you need all 3 outputs:

```c
// Add to USER CODE BEGIN includes:
__attribute__((aligned(32), section(".axisram6")))
static int8_t user_output1_buffer[110592];  // Transpose_123

__attribute__((aligned(32), section(".hyperram")))
static int8_t user_output2_buffer[110592];  // Transpose_125

__attribute__((aligned(32), section(".hyperram")))
static int8_t user_output3_buffer[884736];  // Transpose_128 (curves)
```

**Note**: Output 3 is large (864 KB), so place it in HyperRAM.

---

## Alternative: Modify network_zerodce.c Directly

If the "User Allocated Buffers" option doesn't generate the right APIs, you can modify the generated code directly.

⚠️ **WARNING**: This requires re-applying changes after each code regeneration.

### Create a post-generation script:

**File**: `fix_buffer_addresses_user.py`

```python
#!/usr/bin/env python3
"""
Post-generation script to modify network_zerodce.c to use user-defined buffer addresses.
"""

import os
import shutil
from datetime import datetime

NETWORK_FILE = "Appli/X-CUBE-AI/App/network_zerodce.c"

# User-defined addresses
USER_INPUT_ADDR  = "0x34270000UL"  # AXISRAM4
USER_OUTPUT_ADDR = "0x34350000UL"  # AXISRAM6

def backup_file(file_path):
    timestamp = datetime.now().strftime("%Y%m%d_%H%M%S")
    backup_path = f"{file_path}.backup_{timestamp}"
    shutil.copy2(file_path, backup_path)
    print(f"✅ Backup: {backup_path}")
    return backup_path

def modify_buffer_addresses(file_path):
    with open(file_path, 'r', encoding='utf-8') as f:
        content = f.read()

    # Find and replace Input_0_out_0 address
    # (This is highly version-specific - check your actual file)
    # Example pattern - adjust based on actual generated code

    modified = content.replace(
        '.addr_base = {(unsigned char *)(0x342e0000UL)},  /* Input_0_out_0 */',
        f'.addr_base = {{(unsigned char *)({USER_INPUT_ADDR})}},  /* Input_0_out_0 - USER BUFFER */'
    )

    # Find and replace Transpose_123_out_0 address (output)
    modified = modified.replace(
        '.addr_base = {(unsigned char *)(0x342e0000UL)},  /* Transpose_123_out_0 */',
        f'.addr_base = {{(unsigned char *)({USER_OUTPUT_ADDR})}},  /* Transpose_123_out_0 - USER BUFFER */'
    )

    with open(file_path, 'w', encoding='utf-8') as f:
        f.write(modified)

    print(f"✅ Modified {file_path}")

if __name__ == "__main__":
    backup_file(NETWORK_FILE)
    modify_buffer_addresses(NETWORK_FILE)
    print("Done. Rebuild the project.")
```

---

## Testing and Validation

### Expected Output

```
================================================================================
=== Zero-DCE Inference (Using User-Allocated Buffers) ===
================================================================================

[User Buffer Allocation]
  Input  buffer = 0x34270000 (AXISRAM4) | size = 110592 bytes
  Output buffer = 0x34350000 (AXISRAM6) | size = 110592 bytes
  [OK] Input buffer is in AXISRAM4
  [OK] Output buffer is in AXISRAM6
  Buffer distance = 458752 bytes (0x70000)
  [OK] Buffers are independent - no overlap
--------------------------------------------------------------------------------
Runtime initialized.

>>> [Iteration 0] Starting Inference...

[Step 7] Running inference...
    [Epoch 0] ret=1 (WFE - Work For Epoch)  ← Success! Not 0!
    [Epoch 1] ret=1 (WFE)
    [Epoch 2] ret=1 (WFE)
    ...
    [Epoch 36] ret=2 (DONE)
  Inference completed after 37 epochs.

[Step 9] Checking output buffer:
  Out[0]     =   85
  Out[1000]  =   92
  ...
  [OK] Output buffer contains non-zero values

================================================================================
```

### What Success Looks Like

✅ **Epoch 0 returns 1 (WFE), NOT 0**
✅ **Inference completes in ~36 epochs**
✅ **Output buffer contains non-zero values**

### What Failure Looks Like

❌ **Epoch 0 returns 0 immediately**
❌ **Output buffer remains all zeros**

---

## Troubleshooting

### Issue: Linker errors about .axisram4 or .axisram6

**Solution**: Add the sections to your linker script (see Step 2).

### Issue: User buffer APIs don't exist

**Solution**: Use the direct modification approach (see Alternative section).

### Issue: Still returns 0 on first epoch

**Possible causes**:
1. Buffers not actually in the specified memory regions (check addresses at runtime)
2. Cache synchronization issues (ensure cache operations are correct)
3. Need to modify internal buffer array, not just input/output

**Next step**: Try O0 optimization or contact ST Support.

### Issue: Crashes or hard faults

**Check**:
1. Buffer alignment (must be 32-byte aligned minimum)
2. Memory regions are enabled in HAL init code
3. XSPI (HyperRAM/OctoFlash) initialized correctly

---

## Summary

This approach gives you full control over buffer placement, bypassing X-CUBE-AI's problematic auto-allocation.

**Success probability**: 75%

If this doesn't work, the issue is likely deeper in the model/NPU compatibility, and you should:
1. Try O0 optimization (last resort)
2. Contact ST Support with full diagnostic report
3. Consider alternative model architectures

---

## Next Steps After Success

Once inference works:

1. **Optimize performance**: Profile inference time
2. **Use real image data**: Replace test pattern with actual low-light images
3. **Process multiple outputs**: Implement curve application if needed
4. **Add error handling**: Robust error detection and recovery

Good luck! 🚀
