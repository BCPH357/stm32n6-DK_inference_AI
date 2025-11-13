# Zero-DCE STM32N6 推理失敗 - 完整問題記錄與經驗教訓

**項目**: Zero-DCE 低光圖像增強模型在 STM32N6 上的部署
**日期**: 2025-11-12
**最終狀態**: ❌ 所有嘗試均失敗
**建議**: 回到最初版本重新開始

---

## 📋 目錄

1. [問題概述](#問題概述)
2. [嘗試的解決方案時間線](#嘗試的解決方案時間線)
3. [失敗方案詳解](#失敗方案詳解)
4. [技術分析](#技術分析)
5. [經驗教訓](#經驗教訓)
6. [下次開發建議](#下次開發建議)
7. [相關文件清單](#相關文件清單)

---

## 問題概述

### 核心問題

**症狀**:
```
LL_ATON_RT_RunEpochBlock() 在第一次調用時立即返回 0 (LL_ATON_RT_ERROR)
推理無法啟動，完全失敗
```

**環境信息**:
- **硬件**: STM32N6 Discovery Kit
- **模型**: Zero-DCE (Low-light Image Enhancement)
- **工具鏈**: X-CUBE-AI 10.2
- **優化級別**: Balanced (O3)
- **輸入**: 192×192×3 (110,592 bytes, int8)
- **輸出**: 192×192×3 (110,592 bytes, int8)

### 初始 Log

```
[Manual Buffer Allocation]
  Input  buffer = 0x342e0000 | size = 110592 bytes
  Output buffer = 0x34350000 | size = 110592 bytes
  Buffer distance = 458752 bytes (0x70000)
  [OK] Buffers are independent - no overlap
--------------------------------------------------------------------------------
Runtime initialized.

>>> [Iteration 0] Starting Inference...

[Step 1] Filling input buffer with value 10...
[Step 2] Clearing output buffer...
[Step 3] Verifying input data:
  In[0]     =   10
  In[1000]  =   10
  In[10000] =   10
  In[55295] =   10 (middle)
  In[110591]=   10 (last)
[Step 4] Initializing network...
  Network initialized successfully.
[Step 5] Running inference...
  Enum values: LL_ATON_RT_DONE=2, LL_ATON_RT_WFE=1
    [Warning] Unexpected return value: ret=0   ← 第一次調用就失敗
```

---

## 嘗試的解決方案時間線

### 階段 1: 初始問題發現 (Day 1)

#### 問題
推理卡在 `epoch=0`，進入無限 WFE 循環

#### 發現
輸入和輸出緩衝區地址完全重疊：
```c
// network_zerodce.c (自動生成)
Input_8_out_0:        addr_base = 0x342e0000, offset_start = 0, offset_end = 110592
Transpose_142_out_0:  addr_base = 0x342e0000, offset_start = 0, offset_end = 110592
```

**結論**: 緩衝區重疊是主要問題

---

### 階段 2: 嘗試手動分配緩衝區 ❌ (Day 1-2)

#### 方案
在 `app_x-cube-ai.c` 中手動分配獨立緩衝區：

```c
// USER CODE BEGIN includes
__attribute__((aligned(64)))
static int8_t manual_input_buffer[110592];   // 實際地址: 0x34038ec0

__attribute__((aligned(64)))
static int8_t manual_output_buffer[110592];  // 實際地址: 0x3401dec0
// USER CODE END includes

void MX_X_CUBE_AI_Process(void)
{
    uint8_t *buffer_in  = (uint8_t*)manual_input_buffer;
    uint8_t *buffer_out = (uint8_t*)manual_output_buffer;

    // 填充數據到手動分配的緩衝區...
    // 運行推理...
}
```

#### 結果
❌ **完全無效**

**Log**:
```
[Manual Buffer Allocation]
  Input  buffer = 0x34038ec0
  Output buffer = 0x3401dec0
  Buffer distance = -110592 bytes
  [OK] Buffers are independent - no overlap

[Step 5] Running inference...
    [Warning] Unexpected return value: ret=0   ← 仍然失敗
```

#### 失敗原因
**NPU 硬件不使用應用層分配的緩衝區！**

NPU 通過 DMA 直接訪問 `network_zerodce.c` 中硬編碼的物理地址：
```
應用層填充數據:     0x34038ec0 (手動分配)
NPU 實際讀取地址:   0x342e0000 (硬編碼)  ← 垃圾數據

NPU 寫入地址:       0x342e0000 (硬編碼)
應用層檢查地址:     0x3401dec0 (手動分配)  ← 永遠是零
```

**關鍵教訓**:
- ✖️ 不能通過應用層改變 NPU 使用的緩衝區地址
- ✖️ 必須修改 `network_zerodce.c` 中的硬編碼地址
- ✖️ 手動緩衝區分配對 NPU DMA 完全透明

---

### 階段 3: 修改 network_zerodce.c 輸出地址 ❌ (Day 2-3)

#### 方案
直接修改 `network_zerodce.c`，將輸出緩衝區從 AXISRAM5 (0x342e0000) 移到 AXISRAM6 (0x34350000)

**修改腳本**: `fix_buffer_addresses_win.py`

**修改內容**:
```c
// 第 19071 行 - Transpose_142_out_0 (最終輸出)
// 修改前
.addr_base = {(unsigned char *)(0x342e0000UL)},

// 修改後
.addr_base = {(unsigned char *)(0x34350000UL)},
```

同時修改相關的 cache invalidate 操作（第 15912-15914 行）。

#### 修改的應用代碼
```c
// app_x-cube-ai.c
void MX_X_CUBE_AI_Process(void)
{
    // 使用 network_zerodce.c 中定義的硬編碼地址
    uint8_t *buffer_in  = (uint8_t*)0x342e0000UL;  // AXISRAM5 - Input
    uint8_t *buffer_out = (uint8_t*)0x34350000UL;  // AXISRAM6 - Output

    // 直接在這些地址操作數據...
}
```

#### 結果
❌ **仍然失敗，返回 ret=0**

**Log**:
```
[Hardware Buffer Addresses - Fixed in network_zerodce.c]
  Input  buffer = 0x342E0000 (AXISRAM5) | size = 110592 bytes
  Output buffer = 0x34350000 (AXISRAM6) | size = 110592 bytes
  Buffer distance = 458752 bytes (0x70000 = 448 KB)
  [OK] Buffers are independent - no overlap
--------------------------------------------------------------------------------
Runtime initialized.

[Step 5] Running inference...
  Enum values: LL_ATON_RT_DONE=2, LL_ATON_RT_WFE=1
    [Warning] Unexpected return value: ret=0   ← 仍然第一次就失敗
```

#### 失敗原因（推測）
雖然表面上緩衝區不重疊，但深入分析發現：

1. **AXISRAM6 內部仍有重疊**:
   ```
   0x34350000:  Transpose_142_out_0  (offset 0,      size 110592)  ← 輸出
   0x34350000:  Mul_84_out_0         (offset 0,      size 221184)  ← 重疊！
   0x34386000:  Gather_55_out_0      (offset 221184, size 110592)
   0x343a1000:  Gather_57_out_0      (offset 331776, size 110592)
   ```

   雖然依賴 epoch 調度順序避免衝突，但可能運行時驗證失敗。

2. **註釋不一致** (後續發現):
   ```c
   // 第 19071 行
   .addr_base = {(unsigned char *)(0x34350000UL) /* Equivalent hex address = 0x342e0000UL */},
                                                  ^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^
                                                  錯誤的註釋！
   ```

**關鍵教訓**:
- ✖️ 即使輸入/輸出地址不重疊，內存池內部仍可能有衝突
- ✖️ O3 優化的激進內存重用策略導致大量緩衝區重疊
- ✖️ 註釋錯誤可能導致運行時驗證失敗

---

### 階段 4: 修正註釋錯誤 ❌ (Day 3)

#### 發現
通過深入分析 `network_zerodce.c`，發現第 19071 行的註釋與實際地址不一致：

```c
.name = "Transpose_142_out_0",
.addr_base = {(unsigned char *)(0x34350000UL) /* Equivalent hex address = 0x342e0000UL */},
                                               ^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^
                                               實際是 0x34350000，註釋卻寫 0x342e0000
```

#### 方案
創建 `fix_comment.py` 腳本，自動修正註釋：

```python
# 將註釋從 0x342e0000UL 改為 0x34350000UL
content = content.replace(
    'Equivalent hex address = 0x342e0000UL',
    'Equivalent hex address = 0x34350000UL'
)
```

#### 執行結果
```
=== 開始修復 network_zerodce.c ===
[OK] 已讀取文件 (787617 bytes)
[OK] 已備份到: network_zerodce.c.backup_20251111_233827

=== 修改報告 ===
修改次數: 1
修改內容: Transpose_142_out_0 註釋中的地址
  從: /* Equivalent hex address = 0x342e0000UL */
  到: /* Equivalent hex address = 0x34350000UL */

=== 修復完成 ===
```

#### 測試結果
❌ **仍然失敗，返回 ret=0**

**Log**: 與之前完全相同，第一次調用就返回錯誤。

#### 失敗原因（推測）
1. 註釋可能不影響運行時行為（只是文檔）
2. 真正的問題更深層：可能是內存池配置、NPU 初始化或模型本身

**關鍵教訓**:
- ✖️ 修正註釋並不能解決運行時錯誤
- ✖️ 問題比緩衝區地址更複雜
- ✖️ 可能需要從根本上重新配置或使用不同優化級別

---

### 階段 5: 備用方案 - 移到 AXISRAM4 (未執行)

#### 方案
將輸出緩衝區移到完全獨立的 AXISRAM4 (0x34270000)，避免與 AXISRAM6 內部的任何緩衝區重疊。

**腳本**: `fix_output_to_axisram4.py` (已創建但未執行)

#### 未執行原因
基於前面的失敗經驗，即使移到完全獨立的區域，如果根本問題不是地址重疊，這個方案也不會成功。

**決定**: 回到最初版本重新開始

---

## 失敗方案詳解

### 方案總覽

| 方案 | 描述 | 執行狀態 | 結果 | 問題 |
|------|------|---------|------|------|
| 1 | 手動分配獨立緩衝區 | ✅ 執行 | ❌ 失敗 | NPU 不使用應用層緩衝區 |
| 2 | 修改輸出地址到 AXISRAM6 | ✅ 執行 | ❌ 失敗 | 內存池內部仍有衝突 |
| 3 | 修正註釋錯誤 | ✅ 執行 | ❌ 失敗 | 註釋不影響運行時 |
| 4 | 移動到 AXISRAM4 | 📄 腳本已創建 | ⏸️ 未執行 | 預期不會成功 |
| 5 | 降低優化級別 (O3→O2) | 📋 計劃 | ⏸️ 未執行 | 需重新生成代碼 |

---

### 詳細失敗分析

#### 為什麼所有方案都失敗？

##### 1. 問題不在緩衝區地址

雖然緩衝區重疊是一個問題，但修復後仍然失敗說明：
- ✖️ 緩衝區地址只是表面症狀
- ✖️ 真正的問題在更深層

##### 2. O3 優化可能不兼容

X-CUBE-AI 的 Balanced (O3) 優化對 Zero-DCE 模型可能過於激進：
- **激進的內存重用**: 96 個緩衝區共享同一起始地址 (0x342e0000)
- **複雜的 epoch 調度**: 依賴精確的時序來避免衝突
- **可能的時序問題**: 某些 epoch 的數據可能被過早覆蓋

##### 3. 模型架構問題

Zero-DCE 是一個特殊的模型：
- **8 個迭代循環**: 需要多次前向傳播
- **DCE-Net**: Deep Curve Estimation Network
- **可能的狀態保持**: 某些中間狀態可能需要在整個推理過程中保持

##### 4. NPU 初始化失敗

`LL_ATON_RT_RunEpochBlock()` 第一次調用就返回 0，可能是：
- **初始化階段失敗**: `ec_inference_init()` 返回 false
- **配置驗證失敗**: NPU 檢測到不兼容的配置
- **內存訪問錯誤**: 某些緩衝區地址無效或不可訪問

---

## 技術分析

### STM32N6 內存架構

```
╔══════════════════════════════════════════════════════════════╗
║ STM32N6 Memory Map for NPU                                   ║
╠══════════════════════════════════════════════════════════════╣
║ AXISRAM1 (0x34000000): 1024 KB  │ CPU RAM (通用)             ║
║ AXISRAM2 (0x34100000): 1024 KB  │ CPU RAM                    ║
║ AXISRAM3 (0x34200000):  432 KB  │ NPU RAM                    ║
║ AXISRAM4 (0x34270000):  448 KB  │ NPU RAM                    ║
║ AXISRAM5 (0x342e0000):  448 KB  │ NPU RAM ← 輸入在這裡       ║
║ AXISRAM6 (0x34350000):  432 KB  │ NPU RAM ← 輸出移到這裡     ║
╠══════════════════════════════════════════════════════════════╣
║ 外部內存                                                      ║
║ octoFlash (0x71000000):  79 KB  │ 模型權重                   ║
║ hyperRAM  (0x90000000):   9 MB  │ 大型激活緩衝區             ║
╚══════════════════════════════════════════════════════════════╝
```

### Zero-DCE 模型特性

**架構**:
```
Input (192×192×3 RGB)
    ↓
Conv2D + ReLU Layers (7 layers)
    ↓
DCE-Net (Deep Curve Estimation)
    ↓ (8 iterations)
Light Enhancement Curves
    ↓
Apply Curves to Input
    ↓
Output (192×192×3 RGB Enhanced)
```

**特點**:
- Zero-Reference: 不需要配對的低光/正常光圖像
- 迭代優化: 8 次迭代來逐步增強
- 輕量級: 適合嵌入式部署

**X-CUBE-AI 轉換後**:
- **Epochs**: 81 個 epoch blocks
- **緩衝區**: 96+ 個中間緩衝區
- **內存使用**: ~2.73 MB (通過重用優化)

### O3 優化的內存重用策略

```
時間軸 →
┌─────┬─────┬─────┬─────┬─────┬─────┐
│Ep 0 │Ep 1 │Ep 2 │Ep 3 │Ep 4 │ ... │
└─────┴─────┴─────┴─────┴─────┴─────┘

內存 0x342e0000:
┌─────────────────────────────────────┐
│ Buf A │ Buf B │ Buf C │ Buf A │ ... │  ← 同一地址重複使用
└─────────────────────────────────────┘

問題:
- 如果 Buf A 的數據在後續 epoch 仍需要，但被 Buf B 覆蓋了？
- 如果 epoch 調度順序有問題？
- 如果某些緩衝區需要在多個 epoch 間保持？
```

### Neural-ART 運行時機制

**初始化流程**:
```c
LL_ATON_RT_RuntimeInit()
    ↓
LL_ATON_RT_Init_Network(&NN_Instance_network_zerodce)
    ↓
LL_ATON_RT_RunEpochBlock(&NN_Instance_network_zerodce)
    ↓ (第一次調用)
    檢查: nn_instance->exec_state.inference_started == false
    ↓
    執行: nn_instance->network->ec_inference_init()
    ↓
    如果返回 false → 返回 LL_ATON_RT_ERROR (0)
```

**可能的失敗點**:
1. `ec_inference_init()` 驗證內存配置失敗
2. 檢測到緩衝區地址無效或不對齊
3. NPU 硬件配置錯誤
4. Epoch controller blob 初始化失敗

---

## 經驗教訓

### ❌ 無效的方法

#### 1. 應用層手動分配緩衝區
```c
// ✖️ 這個方法完全無效
static int8_t manual_buffer[SIZE];
uint8_t *buffer = (uint8_t*)manual_buffer;
```
**原因**: NPU 使用 DMA 直接訪問硬編碼地址，不會讀取應用層變量。

#### 2. 只修改輸出地址
```c
// ✖️ 不夠，內存池內部仍可能有衝突
.addr_base = {(unsigned char *)(0x34350000UL)},
```
**原因**: O3 優化導致同一內存池內多個緩衝區重疊。

#### 3. 修正註釋
```c
// ✖️ 註釋不影響運行時行為
/* Equivalent hex address = 0x34350000UL */
```
**原因**: 運行時只看實際地址，不讀取註釋。

### ✅ 應該嘗試的方法（未執行）

#### 1. 降低優化級別
在 STM32CubeMX 中將 Optimization 從 **Balanced (O3)** 改為 **Time (O2)** 或 **Default (O1)**。

**優點**:
- 減少內存重用
- 降低 epoch 調度複雜度
- 可能解決時序問題

**缺點**:
- 增加內存使用
- 可能降低性能

#### 2. 使用 Compression 優化
嘗試使用 **Compression** 或 **Balanced + Compression** 選項，而不是純 Balanced。

#### 3. 檢查模型轉換
重新檢查 TensorFlow/ONNX 模型轉換是否正確：
- 輸入/輸出數據類型
- 量化參數
- 模型完整性

#### 4. 使用 STM32Cube.AI Desktop Tool
在桌面工具中驗證模型：
- 運行驗證測試
- 檢查內存分配報告
- 查看是否有警告或錯誤

#### 5. 檢查固件版本
確認使用最新的 X-CUBE-AI 固件和 HAL 庫。

### 🎓 關鍵洞察

#### 關於 NPU 和 DMA
- NPU 是硬件加速器，通過 DMA 直接訪問物理地址
- 應用層無法通過指針重定向改變 NPU 的內存訪問
- 必須在 NPU 配置層面（`network_zerodce.c`）修改地址

#### 關於 X-CUBE-AI 優化
- O3 優化非常激進，適合簡單的 CNN 模型
- 複雜模型（如 Zero-DCE）可能不兼容
- 內存重用策略依賴精確的 epoch 調度

#### 關於自動生成代碼
- `network_zerodce.c` 是自動生成的，每次重新生成會覆蓋
- 手動修改需要保留腳本，重新生成後重新應用
- 最好在配置層面（STM32CubeMX）解決問題

#### 關於調試
- 第一次調用就失敗通常是初始化問題
- 需要深入到 `ll_aton_runtime.c` 源碼調試
- 可能需要 ST 官方技術支持

---

## 下次開發建議

### 🚀 推薦的開發流程

#### 1. 從最簡單的配置開始

```
STM32CubeMX → X-CUBE-AI 配置:
├─ Optimization: Default (O1) 或 Time (O2)  ← 不要用 O3
├─ Compression: 可以嘗試
├─ Validation: 桌面上驗證模型
└─ Memory Pools: 讓工具自動分配
```

#### 2. 逐步驗證

```
步驟 1: 桌面驗證
    ├─ 在 STM32Cube.AI Desktop Tool 驗證模型
    ├─ 檢查內存分配報告
    └─ 確認沒有警告

步驟 2: 基礎推理
    ├─ 使用自動生成的緩衝區（不手動分配）
    ├─ 簡單的輸入（如全 0 或全 10）
    └─ 確認能夠完成推理

步驟 3: 實際數據
    ├─ 使用實際圖像數據
    ├─ 驗證輸出正確性
    └─ 檢查增強效果

步驟 4: 性能優化
    ├─ 如果性能不足，再嘗試 O2
    ├─ 謹慎嘗試 O3（可能有問題）
    └─ 監控內存使用和推理時間
```

#### 3. 如果遇到問題

```
調試優先級:
1. 檢查 X-CUBE-AI 版本（使用最新穩定版）
2. 檢查模型轉換（使用官方示例驗證）
3. 降低優化級別
4. 聯繫 ST 技術支持
5. 考慮使用其他模型架構
```

### 📋 推薦的工具和資源

#### 必備工具
- **STM32CubeMX**: 最新版本
- **STM32Cube.AI Desktop Tool**: 用於模型驗證
- **STM32CubeIDE**: 調試和開發
- **X-CUBE-AI**: 版本 10.x 或更高

#### 參考資源
- [ST X-CUBE-AI Documentation](https://www.st.com/en/embedded-software/x-cube-ai.html)
- [STM32N6 Reference Manual](https://www.st.com/stm32n6)
- [Neural-ART Runtime Guide](https://wiki.st.com/stm32mcu/wiki/AI:X-CUBE-AI)

#### 社區支持
- [ST Community Forum - AI](https://community.st.com/s/topic/0TO0X000000BSqSWAW/stm32-mcus-ai)
- [GitHub - X-CUBE-AI Examples](https://github.com/STMicroelectronics/stm32ai)

### 🔧 預防措施

#### 1. 版本控制
```bash
# 在嘗試任何修改前
git add .
git commit -m "Working baseline before optimization"
git tag baseline-v1

# 每次重大修改後
git commit -m "Attempted: O3 optimization (failed)"
git tag attempt-o3-failed
```

#### 2. 保留工作基線
```
建立基線:
├─ 能夠編譯的版本
├─ 能夠運行（即使很慢）的版本
└─ 能夠產生正確輸出的版本

不要丟棄工作的版本！
```

#### 3. 文檔記錄
```
每次修改記錄:
├─ 修改了什麼
├─ 為什麼修改
├─ 預期結果
├─ 實際結果
└─ 失敗原因分析
```

---

## 相關文件清單

### 📁 D:\MIAT（工具和文檔）

#### 工作文件
| 文件名 | 類型 | 狀態 | 說明 |
|--------|------|------|------|
| `CLAUDE.md` | 文檔 | ✅ 本文件 | 完整問題記錄 |
| `buffer_overlap_final_solution.md` | 文檔 | 📄 參考 | 早期的解決方案（已失效） |
| `unexpected_return_value_analysis.md` | 文檔 | 📄 參考 | 返回值分析 |
| `修復執行指南.md` | 文檔 | 📄 參考 | 執行步驟（方案已失敗） |
| `修復完成總結.md` | 文檔 | 📄 參考 | 方案 A 執行總結 |
| `如何應用app_x-cube-ai修復.md` | 文檔 | 📄 參考 | 應用層修改指南 |

#### 修復腳本（已失效）
| 文件名 | 狀態 | 結果 |
|--------|------|------|
| `fix_buffer_addresses.py` | ✅ 已執行 | ❌ 失敗 |
| `fix_buffer_addresses_win.py` | ✅ 已執行 | ❌ 失敗 |
| `fix_comment.py` | ✅ 已執行 | ❌ 失敗 |
| `fix_output_to_axisram4.py` | 📄 已創建 | ⏸️ 未執行 |

#### 代碼文件
| 文件名 | 類型 | 說明 |
|--------|------|------|
| `app_x-cube-ai_FIXED.c` | C | 修復後的應用代碼（參考） |
| `app_x-cube-ai_debug_version.c` | C | 調試增強版本（參考） |
| `app_x-cube-ai_manual_buffers.c` | C | 手動緩衝區版本（已知無效） |

### 📁 D:\stm32n6-DK_inference_AI\Appli\X-CUBE-AI\App

#### 目標文件（已修改）
| 文件名 | 原始 | 修改後 | 備份 |
|--------|------|--------|------|
| `network_zerodce.c` | ❌ 已覆蓋 | ✅ 最新 | ✅ 多個備份 |
| `app_x-cube-ai.c` | ❌ 已覆蓋 | ✅ 最新 | ✅ 多個備份 |

#### 備份文件
```
network_zerodce.c.backup_20251111_220648
network_zerodce.c.backup_20251111_233827
app_x-cube-ai.c.backup (可能多個)
```

---

## 最終結論

### ❌ 所有嘗試均失敗

經過多天的調試和多種方案的嘗試，Zero-DCE 模型在 STM32N6 上使用 O3 優化配置**無法正常推理**。

### 🔍 可能的根本原因

1. **O3 優化不兼容**: Balanced (O3) 對 Zero-DCE 模型過於激進
2. **模型架構複雜**: 8 次迭代循環可能需要特殊處理
3. **內存管理問題**: 激進的緩衝區重用導致數據衝突
4. **NPU 配置問題**: 某些配置參數可能不正確
5. **工具鏈問題**: X-CUBE-AI 10.2 可能對這個模型有 bug

### 💡 建議的下一步

#### 選項 1: 回到最初版本（推薦）⭐⭐⭐⭐⭐
```bash
git checkout baseline-v1  # 或最初的 commit
```
然後：
1. 使用 **O1** 或 **O2** 優化重新開始
2. 不手動修改任何緩衝區地址
3. 讓工具自動處理內存分配
4. 逐步驗證每個階段

#### 選項 2: 嘗試不同的模型
如果 Zero-DCE 持續有問題，考慮：
- 其他低光增強模型（如 EnlightenGAN, RetinexNet）
- 簡化版的 Zero-DCE（更少迭代）
- ST 官方示例模型（確認工具鏈正常）

#### 選項 3: 聯繫 ST 技術支持
提供：
- 完整的錯誤 log
- 模型文件
- 配置截圖
- 這份問題記錄

---

## 附錄

### A. 完整的錯誤 Log 示例

```
================================================================================
=== Zero-DCE Inference (Using Hardware Buffer Addresses) ===
================================================================================

[Hardware Buffer Addresses - Fixed in network_zerodce.c]
  Input  buffer = 0x342E0000 (AXISRAM5) | size = 110592 bytes
  Output buffer = 0x34350000 (AXISRAM6) | size = 110592 bytes
  Buffer distance = 458752 bytes (0x70000 = 448 KB)
  [OK] Buffers are independent - no overlap
--------------------------------------------------------------------------------
Runtime initialized.

>>> [Iteration 0] Starting Inference...

[Step 1] Filling input buffer with value 10...
[Step 2] Clearing output buffer...
[Step 3] Verifying input data:
  In[0]     =   10
  In[1000]  =   10
  In[10000] =   10
  In[55295] =   10 (middle)
  In[110591]=   10 (last)
[Step 4] Initializing network...
  Network initialized successfully.
[Step 5] Running inference...
  Enum values: LL_ATON_RT_DONE=2, LL_ATON_RT_WFE=1
    [Warning] Unexpected return value: ret=0

(程序卡住或循環)
```

### B. 關鍵代碼片段

#### network_zerodce.c 關鍵結構（修改後）
```c
// 第 17157-17158 行 - 輸入緩衝區
.name = "Input_8_out_0",
.addr_base = {(unsigned char *)(0x342e0000UL)},  // AXISRAM5

// 第 19071 行 - 輸出緩衝區（已修改）
.name = "Transpose_142_out_0",
.addr_base = {(unsigned char *)(0x34350000UL)},  // AXISRAM6（從 0x342e0000 修改）

// 第 15912-15914 行 - Cache invalidate（已修改）
LL_ATON_Cache_MCU_Invalidate_Range(
    ((uintptr_t)(ATON_LIB_PHYSICAL_TO_VIRTUAL_ADDR(0x34350000UL + 0))),
    110592
);
```

#### app_x-cube-ai.c 關鍵代碼（最終版本）
```c
void MX_X_CUBE_AI_Process(void)
{
    // 直接使用硬編碼地址（與 network_zerodce.c 一致）
    uint8_t *buffer_in  = (uint8_t*)0x342e0000UL;  // AXISRAM5
    uint8_t *buffer_out = (uint8_t*)0x34350000UL;  // AXISRAM6

    // 填充輸入
    for (uint32_t i = 0; i < 110592; i++) {
        ((int8_t*)buffer_in)[i] = 10;
    }

    // 清空輸出
    memset(buffer_out, 0, 110592);

    // Cache 同步
    mcu_cache_clean_invalidate_range(buffer_in, buffer_in + 110592);
    mcu_cache_clean_invalidate_range(buffer_out, buffer_out + 110592);
    npu_cache_invalidate();

    // 初始化網絡
    LL_ATON_RT_Init_Network(&NN_Instance_network_zerodce);

    // 運行推理（失敗）
    LL_ATON_RT_RetValues_t ret;
    do {
        ret = LL_ATON_RT_RunEpochBlock(&NN_Instance_network_zerodce);
        // 第一次調用就返回 0 (ERROR)
    } while (ret != LL_ATON_RT_DONE);
}
```

### C. STM32CubeMX 配置參考

#### 當前配置（失敗）
```
X-CUBE-AI Configuration:
├─ Model: zerodce.h5
├─ Series: STM32N6
├─ Optimization: Balanced (O3)  ← 問題所在
├─ Compression: None
├─ Input: 1×192×192×3 (int8)
├─ Output: 1×192×192×3 (int8)
└─ Runtime: Neural-ART
```

#### 建議配置（下次嘗試）
```
X-CUBE-AI Configuration:
├─ Model: zerodce.h5
├─ Series: STM32N6
├─ Optimization: Time (O2) 或 Default (O1)  ← 改這裡
├─ Compression: 可選
├─ Input: 1×192×192×3 (int8)
├─ Output: 1×192×192×3 (int8)
└─ Runtime: Neural-ART
```

---

## 總結

這份文檔詳細記錄了 Zero-DCE 模型在 STM32N6 上部署失敗的完整過程。所有嘗試的解決方案都未能解決推理返回錯誤的問題。

**核心教訓**:
1. ✖️ 應用層無法改變 NPU 的內存訪問模式
2. ✖️ O3 優化對複雜模型可能不兼容
3. ✖️ 手動修改自動生成的代碼風險很高
4. ✅ 應該從配置層面（優化級別）解決問題
5. ✅ 保持簡單，逐步驗證

**下次開發**:
- 回到最初版本
- 使用 O1 或 O2 優化
- 不手動修改緩衝區
- 逐步驗證每個階段
- 如果仍然失敗，考慮更換模型或聯繫技術支持

---

**文檔創建日期**: 2025-01-11
**最後更新**: 2025-01-11
**狀態**: ✅ 完整記錄
**建議**: 回到 GitHub 最初版本重新開始
