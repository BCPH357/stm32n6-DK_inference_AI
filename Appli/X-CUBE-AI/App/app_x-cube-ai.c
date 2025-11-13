
/**
  ******************************************************************************
  * @file    app_x-cube-ai.c
  * @author  X-CUBE-AI C code generator
  * @brief   AI program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2025 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */

 /*
  * Description
  *   v1.0 - Minimum template to show how to use the Neural ART Embedded Client API
  *          Re-target of the printf function is out-of-scope.
  *
  *   For more information, see the embeded documentation:
  *
  *       [1] %X_CUBE_AI_DIR%/Documentation/index.html
  *
  *   X_CUBE_AI_DIR indicates the location where the X-CUBE-AI pack is installed
  *   typical : C:\Users\[user_name]\STM32Cube\Repository\STMicroelectronics\X-CUBE-AI\7.1.0
  */

#ifdef __cplusplus
 extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/

/* System headers */
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <inttypes.h>
#include <string.h>
#include <stdbool.h>

#include "app_x-cube-ai.h"
#include "main.h"

/* USER CODE BEGIN includes */
#include "network_zerodce.h"
#include "npu_cache.h"
#include "mcu_cache.h"

/* ========================================================================== */
/* USER ALLOCATED BUFFERS - Manual Memory Management for Zero-DCE           */
/* ========================================================================== */

/* Strategy: Place input and output buffers in separate, non-overlapping
 * memory regions to avoid X-CUBE-AI's aggressive buffer reuse issues.
 *
 * Memory Map:
 *   AXISRAM4 (0x34270000 - 0x342DFFFF):  448 KB -> Input buffer
 *   AXISRAM6 (0x34350000 - 0x343BFFFF):  448 KB -> Output buffer
 */

// Input buffer: 192x192x3 = 110,592 bytes (int8)
// Place in AXISRAM4 at a fixed address
#define USER_INPUT_BUFFER_ADDR   0x34270000UL
#define USER_INPUT_BUFFER_SIZE   110592

// Output buffer 1: 192x192x3 = 110,592 bytes (int8) - Transpose_123_out_0 (enhanced image)
// Place in AXISRAM6 at a fixed address
#define USER_OUTPUT1_BUFFER_ADDR 0x34350000UL
#define USER_OUTPUT1_BUFFER_SIZE 110592

// Output buffer 2: 192x192x3 = 110,592 bytes (int8) - Transpose_125_out_0 (intermediate)
#define USER_OUTPUT2_BUFFER_ADDR 0x3436B000UL  // After output1
#define USER_OUTPUT2_BUFFER_SIZE 110592

// Output buffer 3: 192x192x24 = 884,736 bytes (int8) - Transpose_128_out_0 (curves)
// This is large, place in HyperRAM
#define USER_OUTPUT3_BUFFER_ADDR 0x90000000UL  // HyperRAM start
#define USER_OUTPUT3_BUFFER_SIZE 884736

// Define pointers to fixed addresses (will not consume stack/heap)
static int8_t * const user_input_buffer  = (int8_t*)USER_INPUT_BUFFER_ADDR;
static int8_t * const user_output1_buffer = (int8_t*)USER_OUTPUT1_BUFFER_ADDR;
static int8_t * const user_output2_buffer = (int8_t*)USER_OUTPUT2_BUFFER_ADDR;
static int8_t * const user_output3_buffer = (int8_t*)USER_OUTPUT3_BUFFER_ADDR;

/* USER CODE END includes */

/* Entry points --------------------------------------------------------------*/

LL_ATON_DECLARE_NAMED_NN_INSTANCE_AND_INTERFACE(network_zerodce)
uint8_t *buffer_in;
uint8_t *buffer_out;

void set_clk_sleep_mode(void)
{
  /* Leave clocks enabled in Low Power modes */
  // Low-power clock enable misc
#if defined (CPU_IN_SECURE_STATE)
  __HAL_RCC_DBG_CLK_SLEEP_ENABLE();
#endif
  __HAL_RCC_XSPIPHYCOMP_CLK_SLEEP_ENABLE();

  // Low-power clock enable for memories
  __HAL_RCC_AXISRAM1_MEM_CLK_SLEEP_ENABLE();
  __HAL_RCC_AXISRAM2_MEM_CLK_SLEEP_ENABLE();
  __HAL_RCC_AXISRAM3_MEM_CLK_SLEEP_ENABLE();
  __HAL_RCC_AXISRAM4_MEM_CLK_SLEEP_ENABLE();
  __HAL_RCC_AXISRAM5_MEM_CLK_SLEEP_ENABLE();
  __HAL_RCC_AXISRAM6_MEM_CLK_SLEEP_ENABLE();
  __HAL_RCC_FLEXRAM_MEM_CLK_SLEEP_ENABLE();
  __HAL_RCC_CACHEAXIRAM_MEM_CLK_SLEEP_ENABLE();
  // LP clock AHB1: None
  // LP clock AHB2: None
  // LP clock AHB3
#if defined (CPU_IN_SECURE_STATE)
  __HAL_RCC_RIFSC_CLK_SLEEP_ENABLE();
  __HAL_RCC_RISAF_CLK_SLEEP_ENABLE();
  __HAL_RCC_IAC_CLK_SLEEP_ENABLE();
#endif
  // LP clock AHB4: None
  // LP clocks AHB5
  __HAL_RCC_XSPI1_CLK_SLEEP_ENABLE();
  __HAL_RCC_XSPI2_CLK_SLEEP_ENABLE();
  __HAL_RCC_CACHEAXI_CLK_SLEEP_ENABLE();
  __HAL_RCC_NPU_CLK_SLEEP_ENABLE();
  // LP clocks APB1: None
  // LP clocks APB2
  __HAL_RCC_USART1_CLK_SLEEP_ENABLE();
  // LP clocks APB4: None
  // LP clocks APB5: None
}

void MX_X_CUBE_AI_Init(void)
{
    __HAL_RCC_AXISRAM2_MEM_CLK_ENABLE();
    __HAL_RCC_AXISRAM3_MEM_CLK_ENABLE();
    __HAL_RCC_AXISRAM4_MEM_CLK_ENABLE();
    __HAL_RCC_AXISRAM5_MEM_CLK_ENABLE();
    __HAL_RCC_AXISRAM6_MEM_CLK_ENABLE();
    RAMCFG_SRAM2_AXI->CR &= ~RAMCFG_CR_SRAMSD;
    RAMCFG_SRAM3_AXI->CR &= ~RAMCFG_CR_SRAMSD;
    RAMCFG_SRAM4_AXI->CR &= ~RAMCFG_CR_SRAMSD;
    RAMCFG_SRAM5_AXI->CR &= ~RAMCFG_CR_SRAMSD;
    RAMCFG_SRAM6_AXI->CR &= ~RAMCFG_CR_SRAMSD;
    BSP_XSPI_NOR_Init_t xspiInit;
    xspiInit.InterfaceMode = MX66UW1G45G_OPI_MODE;
    xspiInit.TransferRate = MX66UW1G45G_DTR_TRANSFER;
    BSP_XSPI_NOR_Init(0,&xspiInit);
    BSP_XSPI_NOR_EnableMemoryMappedMode(0);
    MODIFY_REG(XSPI2->CR, XSPI_CR_NOPREF, HAL_XSPI_AUTOMATIC_PREFETCH_DISABLE);

    /* Initialize HyperRAM (XSPI1) - APS256xx at 0x90000000 */
    printf("Initializing HyperRAM...\r\n");
    if (BSP_XSPI_RAM_Init(0) != BSP_ERROR_NONE)
    {
        printf("ERROR: HyperRAM initialization failed!\r\n");
        Error_Handler();
    }

    if (BSP_XSPI_RAM_EnableMemoryMappedMode(0) != BSP_ERROR_NONE)
    {
        printf("ERROR: HyperRAM memory-mapped mode failed!\r\n");
        Error_Handler();
    }

    MODIFY_REG(XSPI1->CR, XSPI_CR_NOPREF, HAL_XSPI_AUTOMATIC_PREFETCH_DISABLE);
    printf("HyperRAM initialized: 32MB at 0x90000000\r\n");

    set_clk_sleep_mode();
    __HAL_RCC_NPU_CLK_ENABLE();
    __HAL_RCC_NPU_FORCE_RESET();
    __HAL_RCC_NPU_RELEASE_RESET();
    npu_cache_init();
    /* USER CODE BEGIN 5 */
    /* USER CODE END 5 */
}
uint32_t buff_in_len, buff_out_len;

void MX_X_CUBE_AI_Process(void)
{
    /* USER CODE BEGIN 6 */
    printf("\r\n");
    printf("================================================================================\r\n");
    printf("=== Zero-DCE Inference (User Allocated Buffers - Fixed Addresses) ===\r\n");
    printf("================================================================================\r\n\r\n");

    /* Use manually allocated buffers instead of auto-generated ones */
    uint8_t *buffer_in  = (uint8_t *)user_input_buffer;
    uint8_t *buffer_out = (uint8_t *)user_output1_buffer;

    /* Print buffer allocation info */
    printf("[User Buffer Allocation - Fixed Address Mode]\r\n");
    printf("  Input  buffer = %p (AXISRAM4) | size = %u bytes\r\n",
           (void*)buffer_in, USER_INPUT_BUFFER_SIZE);
    printf("  Output buffer1 = %p (AXISRAM6) | size = %u bytes\r\n",
           (void*)buffer_out, USER_OUTPUT1_BUFFER_SIZE);
    printf("  Output buffer2 = %p (AXISRAM6) | size = %u bytes\r\n",
           (void*)user_output2_buffer, USER_OUTPUT2_BUFFER_SIZE);
    printf("  Output buffer3 = %p (HyperRAM) | size = %u bytes\r\n",
           (void*)user_output3_buffer, USER_OUTPUT3_BUFFER_SIZE);

    /* Verify buffers are in expected memory regions */
    uintptr_t input_addr = (uintptr_t)buffer_in;
    uintptr_t output_addr = (uintptr_t)buffer_out;

    if (input_addr >= 0x34270000 && input_addr < 0x342E0000) {
        printf("  [OK] Input buffer is in AXISRAM4\r\n");
    } else {
        printf("  [WARNING] Input buffer NOT in AXISRAM4! Addr = 0x%08lX\r\n", (unsigned long)input_addr);
    }

    if (output_addr >= 0x34350000 && output_addr < 0x343C0000) {
        printf("  [OK] Output buffer is in AXISRAM6\r\n");
    } else {
        printf("  [WARNING] Output buffer NOT in AXISRAM6! Addr = 0x%08lX\r\n", (unsigned long)output_addr);
    }

    long buffer_distance = (long)(output_addr - input_addr);
    printf("  Buffer distance = %ld bytes (0x%lX)\r\n",
           buffer_distance, (unsigned long)buffer_distance);

    if (buffer_distance > 0) {
        printf("  [OK] Buffers are independent - no overlap\r\n");
    } else {
        printf("  [WARNING] Buffer addresses seem wrong!\r\n");
    }
    printf("--------------------------------------------------------------------------------\r\n\r\n");

    /* === Buffer size info === */
    buff_in_len  = USER_INPUT_BUFFER_SIZE;
    buff_out_len = USER_OUTPUT1_BUFFER_SIZE;

    printf("Buffer sizes:   input = %lu | output[0] = %lu\r\n",
           (unsigned long)buff_in_len, (unsigned long)buff_out_len);

    /* === Initialize runtime === */
    printf("Initializing Neural-ART runtime...\r\n");
    LL_ATON_RT_RuntimeInit();
    printf("Runtime initialized.\r\n\r\n");

    uint8_t val = 10;

    for (int inferenceNb = 0; inferenceNb < 3; ++inferenceNb)
    {
        printf("\r\n>>> [Iteration %d] Starting Inference...\r\n\r\n", inferenceNb);

        /* Step 1: Fill input buffer */
        printf("[Step 1] Filling input buffer with value %d...\r\n", val);
        memset(buffer_in, val, buff_in_len);

        /* Step 2: Clear output buffers */
        printf("[Step 2] Clearing output buffers...\r\n");
        memset(buffer_out, 0, buff_out_len);
        memset(user_output2_buffer, 0, USER_OUTPUT2_BUFFER_SIZE);
        memset(user_output3_buffer, 0, USER_OUTPUT3_BUFFER_SIZE);

        /* Step 3: Verify input data */
        printf("[Step 3] Verifying input data:\r\n");
        printf("  In[0]     = %4d\r\n", ((int8_t*)buffer_in)[0]);
        printf("  In[1000]  = %4d\r\n", ((int8_t*)buffer_in)[1000]);
        printf("  In[10000] = %4d\r\n", ((int8_t*)buffer_in)[10000]);
        printf("  In[55295] = %4d (middle)\r\n", ((int8_t*)buffer_in)[55295]);
        printf("  In[110591]= %4d (last)\r\n", ((int8_t*)buffer_in)[110591]);

        /* Step 4: Cache sync - CRITICAL for DMA operations */
        printf("[Step 4] Synchronizing caches...\r\n");
        mcu_cache_clean_invalidate_range((uintptr_t)buffer_in, (uintptr_t)(buffer_in + buff_in_len));
        mcu_cache_clean_invalidate_range((uintptr_t)buffer_out, (uintptr_t)(buffer_out + buff_out_len));
        mcu_cache_clean_invalidate_range((uintptr_t)user_output2_buffer, (uintptr_t)(user_output2_buffer + USER_OUTPUT2_BUFFER_SIZE));
        mcu_cache_clean_invalidate_range((uintptr_t)user_output3_buffer, (uintptr_t)(user_output3_buffer + USER_OUTPUT3_BUFFER_SIZE));
        npu_cache_invalidate();
        printf("  Cache synchronized.\r\n");

        /* Step 5: Init network */
        printf("[Step 5] Initializing network...\r\n");
        LL_ATON_RT_Init_Network(&NN_Instance_network_zerodce);
        printf("  Network initialized successfully.\r\n");

        /* Step 6: Run inference */
        printf("[Step 6] Running inference...\r\n");
        LL_ATON_RT_RetValues_t ll_aton_rt_ret;
        uint32_t epoch_count = 0;
        const uint32_t max_epochs = 100;  // Safety limit

        printf("  Enum values: LL_ATON_RT_DONE=%d, LL_ATON_RT_WFE=%d\r\n",
               LL_ATON_RT_DONE, LL_ATON_RT_WFE);

        do {
            ll_aton_rt_ret = LL_ATON_RT_RunEpochBlock(&NN_Instance_network_zerodce);

            if (ll_aton_rt_ret == 0) {
                printf("    [ERROR] RunEpochBlock returned 0 at epoch %lu\r\n", (unsigned long)epoch_count);
                printf("    This indicates initialization or validation failure.\r\n");
                printf("    CRITICAL: NPU may still be rejecting buffer configuration!\r\n");
                break;
            } else if (ll_aton_rt_ret == LL_ATON_RT_WFE) {
                if (epoch_count % 10 == 0 || epoch_count < 5) {
                    printf("    [Epoch %lu] ret=%d (WFE - Work For Epoch)\r\n",
                           (unsigned long)epoch_count, ll_aton_rt_ret);
                }
            } else if (ll_aton_rt_ret == LL_ATON_RT_DONE) {
                printf("    [Epoch %lu] ret=%d (DONE)\r\n", (unsigned long)epoch_count, ll_aton_rt_ret);
            } else {
                printf("    [Epoch %lu] ret=%d (Unknown)\r\n", (unsigned long)epoch_count, ll_aton_rt_ret);
            }

            epoch_count++;

            if (epoch_count >= max_epochs) {
                printf("    [WARNING] Max epochs (%lu) reached, stopping\r\n", (unsigned long)max_epochs);
                break;
            }

        } while (ll_aton_rt_ret != LL_ATON_RT_DONE && ll_aton_rt_ret != 0);

        printf("  Inference completed after %lu epochs.\r\n", (unsigned long)epoch_count);

        /* Step 7: Invalidate cache before reading output */
        printf("[Step 7] Invalidating output cache...\r\n");
        mcu_cache_invalidate_range((uintptr_t)buffer_out, (uintptr_t)(buffer_out + buff_out_len));

        /* Step 8: Verify output */
        printf("[Step 8] Checking output buffer:\r\n");
        printf("  Out[0]     = %4d\r\n", ((int8_t*)buffer_out)[0]);
        printf("  Out[1000]  = %4d\r\n", ((int8_t*)buffer_out)[1000]);
        printf("  Out[10000] = %4d\r\n", ((int8_t*)buffer_out)[10000]);
        printf("  Out[55295] = %4d (middle)\r\n", ((int8_t*)buffer_out)[55295]);
        printf("  Out[110591]= %4d (last)\r\n", ((int8_t*)buffer_out)[110591]);

        /* Check if output is all zeros (indicates failure) */
        bool all_zero = true;
        for (uint32_t i = 0; i < 1000 && i < buff_out_len; i += 100) {
            if (((int8_t*)buffer_out)[i] != 0) {
                all_zero = false;
                break;
            }
        }

        if (all_zero) {
            printf("  [WARNING] Output buffer is all zeros - inference may have failed\r\n");
        } else {
            printf("  [OK] Output buffer contains non-zero values\r\n");
        }

        printf("\r\n");

        LL_ATON_RT_DeInit_Network(&NN_Instance_network_zerodce);
    }

    LL_ATON_RT_RuntimeDeInit();

    printf("================================================================================\r\n");
    printf("=== Inference test completed ===\r\n");
    printf("================================================================================\r\n\r\n");
    /* USER CODE END 6 */
}

#ifdef __cplusplus
}
#endif
