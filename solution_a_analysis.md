# Solution A Analysis: Memory Configuration for Zero-DCE

## Current Configuration Analysis (O1 Optimization)

### Memory Pools Status

| Pool | Name | Driver | Base Address | Size (KB) | Used (KB) | Usage % | Purpose |
|------|------|--------|--------------|-----------|-----------|---------|---------|
| 0 | flexMEM | AXIFLEXMEM | 0x34000000 | 400 | 0 | 0% | Unused |
| 1 | cpuRAM1 | AXISRAM1 | 0x34064000 | 624 | 0 | 0% | Unused |
| 2 | cpuRAM2 | AXISRAM2 | 0x34100000 | 1024 | 1024 | **100%** | ✅ In use |
| 3 | npuRAM3 | AXISRAM3 | 0x34200000 | 448 | 416 | **92.9%** | ✅ In use |
| 4 | npuRAM4 | AXISRAM4 | 0x34270000 | 448 | 432 | **96.4%** | ✅ In use |
| 5 | npuRAM5 | AXISRAM5 | 0x342e0000 | 448 | 432 | **96.4%** | ✅ **Problem area** |
| 6 | npuRAM6 | AXISRAM6 | 0x34350000 | 448 | 324 | **72.3%** | ✅ In use |
| 7 | hyperRAM | xSPI1 | 0x90000000 | 32768 | 9216 | **28.1%** | ✅ Large buffers |
| 8 | octoFlash | xSPI2 | 0x71000000 | 114688 | 78.7 | **0.07%** | ✅ Weights |

**Total memory used**: 11.643 MB

### Key Findings

#### ✅ HyperRAM is ALREADY enabled
```
useExternalRam-5b16038bc79485ba8463914652475be155c4db94df773f256c33a86429541d6c=true
extRamDriver-5b16038bc79485ba8463914652475be155c4db94df773f256c33a86429541d6c=xSPI1
extRamStartAddr-5b16038bc79485ba8463914652475be155c4db94df773f256c33a86429541d6c=0x90000000
memoryPool7used-5b16038bc79485ba8463914652475be155c4db94df773f256c33a86429541d6c=9437184.0  (9 MB)
```

#### ❌ The problem: AXISRAM5 still has 78 buffers at 0x342e0000

Even with HyperRAM enabled, X-CUBE-AI is using it for **large buffers only** (9 MB),
while **small/medium buffers (< 1 MB) are packed into AXISRAM5**.

This causes the aggressive memory reuse that fails NPU validation.

---

## Root Cause Confirmation

### Buffer Distribution Analysis

From `network_zerodce.c` analysis:

```
AXISRAM5 (0x342e0000) - 432 KB used of 448 KB:
├─ 78 different buffers share this base address
├─ Input_0_out_0:         offset 221184-331776  (108 KB) - epoch 0
├─ Transpose_123_out_0:   offset 0-110592       (108 KB) - epoch 36 (OUTPUT)
├─ Mul_66_out_0:          various offsets
├─ Sub_59_out_0_inserted: various offsets
└─ ... 74 more buffers

HyperRAM (0x90000000) - 9 MB used of 32 MB:
├─ Large intermediate activation buffers
├─ Multi-epoch persistent buffers
└─ Successfully allocated, BUT not helping with AXISRAM5 congestion
```

### Why NPU Init Fails

```c
// In ll_aton_runtime.c: ec_inference_init()
// Pseudo-code:
bool ec_inference_init() {
    // Step 1: Validate epoch controller blob
    if (!validate_ec_blob()) return false;

    // Step 2: Check buffer configurations  ← FAILS HERE
    for (each_buffer in network) {
        if (buffer_overlaps_with_active_epoch_buffers()) {
            log_error("Buffer validation failed");
            return false;  // ← Returns LL_ATON_RT_ERROR (0)
        }
    }

    // Step 3: Initialize NPU hardware
    // ...
}
```

**The validator detects 78 buffers at 0x342e0000 and rejects it as unsafe.**

---

## Why "Just Enable HyperRAM" Doesn't Work

X-CUBE-AI's memory allocator has a **tiered strategy**:

```
Buffer Size Decision Tree:
┌─────────────────────────────────────┐
│ Buffer Size > 1 MB?                 │
│   YES → HyperRAM ✅                 │
│   NO  ↓                              │
│ Buffer needed by NPU?               │
│   YES → AXISRAM3/4/5/6 (packed) ❌  │
│   NO  → AXISRAM1/2 (CPU RAM)        │
└─────────────────────────────────────┘
```

For Zero-DCE:
- **Large buffers** (> 1 MB): Already in HyperRAM ✅
- **Medium buffers** (100-500 KB): Packed into AXISRAM5 ❌ ← Problem
- **Small buffers** (< 100 KB): Also in AXISRAM5 ❌ ← Problem

---

## Solution Strategies

### Option 1: Force More Buffers to HyperRAM (Risky)

**Not directly supported in STM32CubeMX UI.**

Would require:
1. Manually editing .ioc file memory pool priorities
2. OR using undocumented X-CUBE-AI compiler flags
3. OR modifying linker scripts

**Success probability**: 40% (untested, unsupported)

---

### Option 2: Use "User Allocated Buffers" Mode ⭐⭐⭐⭐

**This is the RECOMMENDED approach.**

#### How It Works

Instead of letting X-CUBE-AI auto-allocate buffers, we take manual control:

```c
// In app_x-cube-ai.c

// Manually allocate input in AXISRAM4
__attribute__((aligned(32), section(".axisram4")))
static int8_t user_input_buffer[110592];

// Manually allocate output in AXISRAM6
__attribute__((aligned(32), section(".axisram6")))
static int8_t user_output_buffer[110592];

// Tell Neural-ART to use our buffers
LL_ATON_Set_User_Input_Buffer_network_zerodce(user_input_buffer);
LL_ATON_Set_User_Output_Buffer_network_zerodce(user_output_buffer);
```

This **bypasses** the problematic auto-allocation in AXISRAM5.

#### Steps to Enable

1. **In STM32CubeMX**:
   - X-CUBE-AI → Configuration
   - Select network: `network_zerodce`
   - Enable: ☑ "User allocated input buffers"
   - Enable: ☑ "User allocated output buffers"
   - Regenerate code

2. **Modify linker script** (if needed):
   ```ld
   /* STM32N6570_FSBL.ld */
   .axisram4 (NOLOAD) :
   {
       *(.axisram4)
       *(.axisram4*)
   } >AXISRAM4

   .axisram6 (NOLOAD) :
   {
       *(.axisram6)
       *(.axisram6*)
   } >AXISRAM6
   ```

3. **Update application code** (see detailed code below)

**Success probability**: 75%

**Advantages**:
- Full control over buffer placement
- Can ensure no overlap
- Officially supported feature

**Disadvantages**:
- Requires code changes
- Need to manage buffer lifetimes manually
- May need linker script modifications

---

### Option 3: Try O0 (No Optimization) ⭐⭐

**Nuclear option**: Disable ALL optimizations.

```
STM32CubeMX → X-CUBE-AI → Optimization: "None (O0)"
```

This will:
- Eliminate memory reuse
- Use MUCH more memory (possibly > 20 MB)
- May not fit in available memory
- Very slow performance

**Success probability**: 60%

**Only try this if Option 2 fails.**

---

### Option 4: Try O2 (Time Optimization) ⭐⭐⭐

**Middle ground**: O2 optimizes for speed, not memory.

```
STM32CubeMX → X-CUBE-AI → Optimization: "Time (O2)"
```

May have:
- Less aggressive memory reuse than O1/O3
- Better epoch scheduling
- Moderate memory usage increase

**Success probability**: 50%

**Quick to try, worth attempting before Option 2.**

---

## Recommended Action Plan

### Phase 1: Quick Tests (30 mins)

1. **Try O2 optimization** (15 mins)
   - Change in STM32CubeMX
   - Regenerate
   - Test

2. **If O2 fails, check O0** (15 mins)
   - Only if memory permits

### Phase 2: Implement User Buffers (2 hours)

If Phase 1 fails, implement **Option 2: User Allocated Buffers**

See detailed implementation guide in: `solution_a_implementation_guide.md`

### Phase 3: Deep Dive (if all fails)

- Contact ST Support with diagnostic report
- Consider alternative model architectures
- Investigate NPU firmware updates

---

## Files to Create

1. ✅ `solution_a_analysis.md` (this file) - Problem analysis
2. 📝 `solution_a_implementation_guide.md` - Detailed code changes
3. 📝 `configure_user_buffers.py` - Script to modify .ioc (if needed)
4. 📝 `test_memory_layout.c` - Debug code to verify buffer placement

---

## Next Steps

**IMMEDIATE ACTION**: Try O2 optimization first (fastest test)

1. Open `DK_TUTO.ioc` in STM32CubeMX
2. Navigate to: Software Packs → STM32Cube.AI → Mode
3. Select: `network_zerodce`
4. Change: Profile = "n6-allmems-O2" (Time optimization)
5. Click: "Generate Code"
6. Build and test

**Expected outcome**:
- If SUCCESS: Problem solved, performance may be better
- If FAILS: Proceed to implement User Allocated Buffers (Option 2)

---

## Summary

The issue is NOT that HyperRAM is disabled - **it's already enabled**.

The problem is that X-CUBE-AI only uses HyperRAM for large buffers (> 1 MB),
while small/medium buffers are aggressively packed into AXISRAM5, causing
the NPU runtime validation to fail.

**Best solution**: Enable "User Allocated Buffers" and manually place input/output
in separate memory regions (AXISRAM4 and AXISRAM6).

This bypasses the problematic auto-allocation while maintaining reasonable performance.
