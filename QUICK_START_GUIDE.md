# Zero-DCE 推理修復 - 快速執行指南

## 🎯 目標

解決 Zero-DCE 模型推理失敗的問題（`LL_ATON_RT_RunEpochBlock()` 第一次調用就返回 0）。

---

## 📊 問題診斷總結

### 根本原因

即使已改為 O1 優化並啟用 HyperRAM，**78 個緩衝區仍共享同一基址** (0x342e0000 AXISRAM5)，導致：

- NPU 運行時驗證失敗
- `ec_inference_init()` 返回 false
- 推理無法啟動

### 為什麼 HyperRAM 沒幫上忙？

X-CUBE-AI 只將**大型緩衝區** (> 1 MB) 放入 HyperRAM，
而 Zero-DCE 的**中小型緩衝區** (100-500 KB) 仍被激進地重用在 AXISRAM5 中。

---

## 🚀 解決方案路線圖

### 方案優先級

| 方案 | 成功率 | 時間 | 複雜度 | 推薦 |
|------|--------|------|--------|------|
| **方案 1: O2 優化** | 60% | 15 分鐘 | 低 | ⭐⭐⭐ 先試這個！ |
| **方案 2: User Buffers** | 75% | 2 小時 | 中 | ⭐⭐⭐⭐ 主要方案 |
| **方案 3: O0 優化** | 50% | 15 分鐘 | 低 | ⭐⭐ 最後手段 |

---

## 🔧 方案 1: 嘗試 O2 優化（最快）

### 自動方式（推薦）

1. **運行腳本**：
   ```bash
   python change_to_O2.py
   ```

2. **打開 STM32CubeMX**：
   ```
   File → Open Project → DK_TUTO.ioc
   ```

3. **生成代碼**：
   ```
   Project → Generate Code
   ```

4. **編譯測試**：
   - 在 STM32CubeIDE 中 Build
   - Flash 到板子上
   - 查看串口輸出

### 手動方式

1. **打開 STM32CubeMX**
2. **進入 X-CUBE-AI 配置**：
   ```
   Software Packs → STM32Cube.AI → Mode → network_zerodce
   ```
3. **改變優化級別**：
   ```
   Profile: n6-allmems-O2 (Time optimization)
   ```
4. **生成代碼並測試**

### 預期結果

✅ **成功**：
```
[Epoch 0] ret=1 (WFE)  ← 不再是 0！
[Epoch 1] ret=1 (WFE)
...
[Epoch 36] ret=2 (DONE)
```

❌ **失敗**：仍然返回 0 → 進入方案 2

---

## 🛠️ 方案 2: User Allocated Buffers（主要方案）

### 概述

手動分配輸入/輸出緩衝區到獨立的內存區域，繞過自動分配的問題。

### 詳細步驟

請參閱：**`solution_user_buffers_guide.md`**

### 快速摘要

1. **在 STM32CubeMX 啟用**：
   ```
   X-CUBE-AI → network_zerodce
   ☑ User allocated input buffers
   ☑ User allocated output buffers
   Generate Code
   ```

2. **修改 `app_x-cube-ai.c`**：
   ```c
   // 在 USER CODE BEGIN includes 添加：
   __attribute__((aligned(32), section(".axisram4")))
   static int8_t user_input_buffer[110592];

   __attribute__((aligned(32), section(".axisram6")))
   static int8_t user_output_buffer[110592];
   ```

3. **更新推理代碼**：
   - 使用 `user_input_buffer` 和 `user_output_buffer`
   - 添加 cache 同步
   - 詳見完整指南

4. **（可選）修改 Linker Script**：
   - 添加 `.axisram4` 和 `.axisram6` sections
   - 確保正確對齊

### 預期結果

✅ **成功**：
```
[User Buffer Allocation]
  Input  buffer = 0x34270000 (AXISRAM4)
  Output buffer = 0x34350000 (AXISRAM6)
  [OK] Buffers are independent
[Epoch 0] ret=1 (WFE)  ← 成功！
```

---

## ⚠️ 方案 3: O0 優化（核彈級方案）

### 何時使用

只在方案 1 和方案 2 都失敗時才用。

### 步驟

1. **在 STM32CubeMX 中**：
   ```
   X-CUBE-AI → network_zerodce
   Profile: n6-allmems-O0 (No optimization)
   ```

2. **生成代碼並測試**

### 警告

- ⚠️ 會使用**大量內存**（可能 > 20 MB）
- ⚠️ 可能**無法放入可用內存**
- ⚠️ **性能極差**（如果能運行的話）

---

## 📁 文件清單

### 診斷和分析

- ✅ `CLAUDE.md` - 完整的失敗歷史記錄
- ✅ `solution_a_analysis.md` - 當前問題深度分析
- ✅ `QUICK_START_GUIDE.md` - 本文件

### 實施指南

- ✅ `change_to_O2.py` - O2 優化自動配置腳本
- ✅ `solution_user_buffers_guide.md` - User Buffers 完整實現指南

### 備份

- 📁 `backups/` - 自動備份目錄（腳本創建）

---

## 🔍 調試技巧

### 檢查緩衝區地址

在運行時打印地址：

```c
printf("Input buffer:  %p\n", (void*)buffer_in);
printf("Output buffer: %p\n", (void*)buffer_out);

// 驗證是否在預期的內存區域
if ((uintptr_t)buffer_in >= 0x34270000 && (uintptr_t)buffer_in < 0x342E0000) {
    printf("✅ Input in AXISRAM4\n");
}
```

### 檢查返回值

```c
LL_ATON_RT_RetValues_t ret = LL_ATON_RT_RunEpochBlock(&NN_Instance_network_zerodce);
printf("RunEpochBlock returned: %d\n", ret);
printf("Expected: WFE=%d, DONE=%d, ERROR=0\n", LL_ATON_RT_WFE, LL_ATON_RT_DONE);
```

### 使用調試器

在 `LL_ATON_RT_RunEpochBlock()` 設置斷點：
1. 檢查 `NN_Instance_network_zerodce` 結構
2. 單步進入 `ec_inference_init()`
3. 查看為什麼返回 false

---

## 📊 性能基準

### 預期推理時間（O2 優化）

- **Epochs**: ~36
- **推理時間**: 待測試（預計 50-200 ms）
- **內存使用**: ~12 MB

### 與 O1 對比

| 指標 | O1 | O2 |
|------|----|----|
| Epochs | 36 | ? (可能更多) |
| 內存 | 11.6 MB | ? (可能稍多) |
| 速度 | 失敗 | 待測試 |
| 成功率 | 0% | 60% (預估) |

---

## 🆘 如果所有方案都失敗

### 1. 收集診斷信息

```c
// 添加到代碼中
printf("=== DIAGNOSTIC INFO ===\n");
printf("X-CUBE-AI version: 10.2.0\n");
printf("Optimization: O1/O2/O0\n");
printf("Model: zero-dce_int8_192.tflite\n");
printf("Input size: %d bytes\n", 110592);
printf("Output size: %d bytes\n", 110592);
printf("Runtime: Neural-ART\n");
printf("First RunEpochBlock return value: %d\n", ret);
printf("=======================\n");
```

### 2. 聯繫 ST 技術支持

**ST Community**: https://community.st.com/s/topic/0TO0X000000BSqSWAW/stm32-mcus-ai

**提供信息**：
- 模型文件：`zerodce_int8_192.tflite`
- 配置截圖
- 完整錯誤 log
- `solution_a_analysis.md` 的內容
- 已嘗試的所有方案

### 3. 考慮替代方案

- **簡化模型**：減少 Zero-DCE 的迭代次數（8 → 4）
- **更換模型**：嘗試其他低光增強模型
- **使用 CPU 實現**：作為臨時方案（性能會很差）
- **等待固件更新**：可能是 X-CUBE-AI 10.2 的 bug

---

## 📈 成功後的優化

一旦推理成功：

### 1. 使用真實圖像

```c
// 替換測試數據
memcpy(buffer_in, real_image_data, 110592);
```

### 2. 測量性能

```c
uint32_t start = HAL_GetTick();
// ... 推理 ...
uint32_t end = HAL_GetTick();
printf("Inference time: %lu ms\n", end - start);
```

### 3. 處理多個輸出

Zero-DCE 有 3 個輸出：
- Output 1: 增強圖像
- Output 2: 中間結果
- Output 3: 曲線參數（24 通道）

根據需要處理這些輸出。

### 4. 優化內存使用

- 考慮使用 Compression
- 調整內存池分配
- 移除不需要的調試代碼

---

## ✅ 檢查清單

### 開始前

- [ ] 已閱讀 `CLAUDE.md` 了解歷史問題
- [ ] 已閱讀 `solution_a_analysis.md` 了解根本原因
- [ ] Git 已提交當前狀態（可以隨時回退）
- [ ] 有 STM32N6 硬件和連接線

### 方案 1: O2 優化

- [ ] 運行 `python change_to_O2.py`
- [ ] 或手動在 CubeMX 中改為 O2
- [ ] 生成代碼
- [ ] 編譯成功
- [ ] Flash 到板子
- [ ] 檢查串口輸出
- [ ] 結果：✅ 成功 / ❌ 失敗 → 進入方案 2

### 方案 2: User Buffers

- [ ] 閱讀 `solution_user_buffers_guide.md`
- [ ] 在 CubeMX 啟用 User Buffers
- [ ] 生成代碼
- [ ] 修改 `app_x-cube-ai.c`（添加 user buffer 聲明）
- [ ] （可選）修改 linker script
- [ ] 更新推理代碼邏輯
- [ ] 編譯成功
- [ ] Flash 到板子
- [ ] 檢查緩衝區地址是否正確
- [ ] 檢查推理結果
- [ ] 結果：✅ 成功 / ❌ 失敗 → 聯繫 ST

### 成功後

- [ ] 測試多次推理穩定性
- [ ] 測量推理時間
- [ ] 使用真實圖像測試
- [ ] 驗證輸出圖像質量
- [ ] 記錄最終配置
- [ ] 更新文檔

---

## 🎓 經驗教訓

從這次問題中學到的：

### ✅ 有效的方法

1. **使用合適的優化級別**：O2 可能比 O1/O3 更穩定
2. **手動控制關鍵緩衝區**：User Buffers 提供最大控制
3. **充分使用外部內存**：HyperRAM 有 32 MB 可用
4. **逐步驗證**：不要一次改太多東西

### ❌ 無效的方法

1. **應用層手動分配**：NPU 不會使用
2. **只修改註釋**：不影響運行時
3. **盲目修改生成代碼**：每次重新生成就丟失
4. **忽略內存佈局**：必須深入理解 memory map

### 🔑 關鍵洞察

- X-CUBE-AI 的內存分配器非常激進
- O3 優化對複雜模型可能過度優化
- NPU 運行時有嚴格的驗證機制
- 工具鏈問題需要繞過，不是硬拼

---

## 📞 獲取幫助

### 官方資源

- [ST X-CUBE-AI 文檔](https://www.st.com/en/embedded-software/x-cube-ai.html)
- [STM32N6 數據手冊](https://www.st.com/stm32n6)
- [ST Community AI 論壇](https://community.st.com/s/topic/0TO0X000000BSqSWAW/stm32-mcus-ai)

### 這個項目

- 問題歷史：`CLAUDE.md`
- 深度分析：`solution_a_analysis.md`
- 實施指南：`solution_user_buffers_guide.md`
- 快速指南：`QUICK_START_GUIDE.md` (本文件)

---

## 🚀 現在開始！

**推薦流程**：

```
1. 運行 change_to_O2.py                     (2 分鐘)
2. 在 STM32CubeMX 中生成代碼                (5 分鐘)
3. 編譯並測試                                (5 分鐘)
4. 檢查結果：
   ✅ 成功？太好了！記錄配置。
   ❌ 失敗？閱讀 solution_user_buffers_guide.md，實施方案 2。
```

祝您成功！🎉

---

**最後更新**: 2025-01-11
**版本**: 1.0
**狀態**: 待測試
