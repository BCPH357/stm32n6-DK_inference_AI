/**
  ******************************************************************************
  * @file    network_zerodce.h
  * @author  STEdgeAI
  * @date    2025-11-06 21:56:28
  * @brief   Minimal description of the generated c-implemention of the network
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2025 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  ******************************************************************************
  */
#ifndef LL_ATON_NETWORK_ZERODCE_H
#define LL_ATON_NETWORK_ZERODCE_H

/******************************************************************************/
#define LL_ATON_NETWORK_ZERODCE_C_MODEL_NAME        "network_zerodce"
#define LL_ATON_NETWORK_ZERODCE_ORIGIN_MODEL_NAME   "zerodce_int8_192"

/************************** USER ALLOCATED IOs ********************************/
// No user allocated inputs
// No user allocated outputs

/************************** INPUTS ********************************************/
#define LL_ATON_NETWORK_ZERODCE_IN_NUM        (1)    // Total number of input buffers
// Input buffer 1 -- Input_0_out_0
#define LL_ATON_NETWORK_ZERODCE_IN_1_ALIGNMENT   (32)
#define LL_ATON_NETWORK_ZERODCE_IN_1_SIZE_BYTES  (110592)

/************************** OUTPUTS *******************************************/
#define LL_ATON_NETWORK_ZERODCE_OUT_NUM        (3)    // Total number of output buffers
// Output buffer 1 -- Transpose_123_out_0
#define LL_ATON_NETWORK_ZERODCE_OUT_1_ALIGNMENT   (32)
#define LL_ATON_NETWORK_ZERODCE_OUT_1_SIZE_BYTES  (110592)
// Output buffer 2 -- Transpose_125_out_0
#define LL_ATON_NETWORK_ZERODCE_OUT_2_ALIGNMENT   (32)
#define LL_ATON_NETWORK_ZERODCE_OUT_2_SIZE_BYTES  (110592)
// Output buffer 3 -- Transpose_128_out_0
#define LL_ATON_NETWORK_ZERODCE_OUT_3_ALIGNMENT   (32)
#define LL_ATON_NETWORK_ZERODCE_OUT_3_SIZE_BYTES  (884736)

#endif /* LL_ATON_NETWORK_ZERODCE_H */
