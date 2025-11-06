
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

#include "app_x-cube-ai.h"
#include "main.h"

/* USER CODE BEGIN includes */
/* USER CODE END includes */

/* Entry points --------------------------------------------------------------*/

LL_ATON_DECLARE_NAMED_NN_INSTANCE_AND_INTERFACE(network_ssd)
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
    BSP_XSPI_RAM_Init(0);
    BSP_XSPI_RAM_EnableMemoryMappedMode(0);
    MODIFY_REG(XSPI1->CR, XSPI_CR_NOPREF, HAL_XSPI_AUTOMATIC_PREFETCH_DISABLE);
    set_clk_sleep_mode();
    __HAL_RCC_NPU_CLK_ENABLE();
    __HAL_RCC_NPU_FORCE_RESET();
    __HAL_RCC_NPU_RELEASE_RESET();
    npu_cache_init();
    /* USER CODE BEGIN 5 */
    /* USER CODE END 5 */
}

static inline void cache_clean_range(void *addr, size_t size) {
    // 你原本的：mcu_cache_clean_range(addr, size);
    // 若沒有 clean_range 但有 clean_invalidate_range，可先用 clean_range 即可
    mcu_cache_clean_range(addr, size);
}
static inline void cache_invalidate_range(void *addr, size_t size) {
    // 你原本的：mcu_cache_invalidate_range(addr, size);
    mcu_cache_invalidate_range(addr, size);
}

// Initialize the two following variables at the beginning of the file
uint32_t buff_in_len, buff_out_len;

void MX_X_CUBE_AI_Process(void)
{
    /* USER CODE BEGIN 6 */
    printf("\n\r=== SSD Inference Start ===\n\r");

    LL_ATON_RT_RetValues_t ll_aton_rt_ret = LL_ATON_RT_DONE;
    const LL_Buffer_InfoTypeDef *ibuffersInfos = NN_Interface_network_ssd.input_buffers_info();
    const LL_Buffer_InfoTypeDef *obuffersInfos = NN_Interface_network_ssd.output_buffers_info();

    uint8_t *buffer_in  = (uint8_t *)LL_Buffer_addr_start(&ibuffersInfos[0]);
    uint8_t *buffer_out = (uint8_t *)LL_Buffer_addr_start(&obuffersInfos[0]);

    // Print buffer info (aligned formatting)
    printf("Input buffer:   offset start = %-8lu | offset end = %-8lu\n\r",
           ibuffersInfos->offset_start, ibuffersInfos->offset_end);
    printf("Output buffer:  offset start = %-8lu | offset end = %-8lu\n\r",
           obuffersInfos->offset_start, obuffersInfos->offset_end);

    buff_in_len  = ibuffersInfos->offset_end - ibuffersInfos->offset_start;
    buff_out_len = obuffersInfos->offset_end - obuffersInfos->offset_start;

    printf("Buffer sizes:   input = %-8lu | output = %-8lu\n\r",
           buff_in_len, buff_out_len);

    // Init runtime once
    LL_ATON_RT_RuntimeInit();
    printf("Runtime initialized.\n\r");

    uint8_t val = 10;

    // Run several inferences
    for (int inferenceNb = 0; inferenceNb < 3; ++inferenceNb)
    {
        printf("\n\r[iter %d] === Inference Round ===\n\r", inferenceNb);

        // Fill input buffer
        printf("Filling input buffer with %d ...\n\r", val);
        for (uint32_t i = 0; i < buff_in_len; i++) {
            buffer_in[i] = val;
        }

        // Cache sync
        mcu_cache_clean_invalidate_range(buffer_in, buffer_in + buff_in_len);
        npu_cache_invalidate();

        printf("Check sample input values:\n\r");
        printf("  In[1] = %-4d | In[1000] = %-4d | In[10000] = %-4d\n\r",
               buffer_in[1], buffer_in[1000], buffer_in[10000]);

        // Init network
        LL_ATON_RT_Init_Network(&NN_Instance_network_ssd);
        printf("Network initialized.\n\r");

        // Run inference
        uint32_t safety_cnt = 0;
        do {
            ll_aton_rt_ret = LL_ATON_RT_RunEpochBlock(&NN_Instance_network_ssd);
            if (ll_aton_rt_ret == LL_ATON_RT_WFE) {
                LL_ATON_OSAL_WFE();
            }
            if (++safety_cnt > 300000) {
                printf("⚠️  RunEpochBlock timeout.\n\r");
                break;
            }
        } while (ll_aton_rt_ret != LL_ATON_RT_DONE);

        printf("RunEpochBlock return = %d\n\r", ll_aton_rt_ret);

        // Debug output: int8
        printf("Output [0..15] (int8): ");
        for (uint32_t i = 0; i < 16 && i < buff_out_len; i++) {
            printf("%4d ", (int8_t)buffer_out[i]);
        }
        printf("\n\r");

        // Try to interpret as float32 if length multiple of 4
        if ((buff_out_len % 4) == 0) {
            float f;
            printf("Output [0..7] (float32 try): ");
            for (uint32_t i = 0; i < 8 && (i * 4 + 3) < buff_out_len; i++) {
                memcpy(&f, &buffer_out[i * 4], sizeof(float));
                printf("%8.6f ", f);
            }
            printf("\n\r");
        }

        LL_ATON_RT_DeInit_Network(&NN_Instance_network_ssd);
    }

    // Cleanup runtime
    LL_ATON_RT_RuntimeDeInit();
    printf("\n\r=== SSD Inference End ===\n\r");
    /* USER CODE END 6 */
}



#ifdef __cplusplus
}
#endif
