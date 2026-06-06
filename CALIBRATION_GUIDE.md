# Voltage Calibration & Flash Persistence — Implementation Guide
## STM32F1xx / HAL / No RTOS

This document describes a reusable 2-point linear voltage calibration system implemented for STM32 bare-metal projects. Provide this file to Claude Code when implementing the same feature in a new project.

---

## Overview

- **2-point linear calibration** applied to a computed float voltage reading.
- Entry: hold KEY ≥ 3 s → STEP1 (low ref) → click → STEP2 (high ref) → click → done.
- LED feedback: 1 blink/s in STEP1, 2 blinks/s in STEP2, off when idle.
- Calibration values persisted to Flash via ST EEPROM-emulation library (`eeprom.c / eeprom.h`).
- First-boot safety: a magic-number flag prevents using garbage Flash data before any calibration has been done.

---

## Hardware Assumptions (adapt for each project)

| Item | This project | Your project |
|---|---|---|
| KEY pin | PA15 (active-low, pull-up) | ? |
| LED pin | PB0 (active-high) | ? |
| Timer for debounce | TIM3, prescaler=7200, period=500 → 50 ms/tick | any free timer |
| EEPROM pages | Flash pages 61–62 (STM32F103C8, 64 KB) | check linker/eeprom.h |
| NB_OF_VAR | 3 (magic + volt_low + volt_high) | must be ≥ 3 |

---

## Calibration Math

```
slope     = (REF_HIGH - REF_LOW) / (cal_volt_high - cal_volt_low)
intercept = REF_LOW  - slope * cal_volt_low

output_cal = slope * raw_voltage + intercept
```

- `REF_LOW` / `REF_HIGH`: known physical voltages applied at each calibration step (e.g. 8 V and 13 V).
- `cal_volt_low` / `cal_volt_high`: the raw `voltagech0` reading captured when those voltages were applied.
- Calibration is applied to the **final computed voltage** (`voltagech0`), not to raw ADC counts.
- Default on boot (no calibration): `slope = 1.0`, `intercept = 0.0` → passthrough.

---

## Flash Storage Layout

Uses ST EEPROM-emulation library. All values are `uint16_t`.
Floats are stored scaled by ×100 (0.01 V resolution).

| VirtAddVarTab index | Virtual address | Stored value | Example |
|---|---|---|---|
| 0 | `0x0001` (MAGIC) | `0xCA1B` if calibrated, else absent | — |
| 1 | `0x0002` (VOLT_LOW) | `cal_volt_low × 100` | 8.00 V → 800 |
| 2 | `0x0003` (VOLT_HIGH) | `cal_volt_high × 100` | 13.00 V → 1300 |

Magic is written **last** so a power-loss mid-write leaves it absent → safe fallback to defaults on next boot.

---

## Files to Add / Modify

- `Core/Src/eeprom.c` + `Core/Inc/eeprom.h` — ST EEPROM emulation library (must already be in project)
- `Core/Src/main.c` — all user code goes inside `USER CODE BEGIN/END` markers

---

## Step-by-Step Implementation

### 1. eeprom.h — check and set `NB_OF_VAR`

```c
// eeprom.h
#define NB_OF_VAR  ((uint8_t)0x03)   // needs at least 3
```

### 2. main.c — includes and defines (`USER CODE BEGIN Includes` / `USER CODE BEGIN PD`)

```c
/* USER CODE BEGIN Includes */
#include "eeprom.h"
/* USER CODE END Includes */

/* USER CODE BEGIN PD */
#define EE_VADDR_MAGIC      0x0001
#define EE_VADDR_VOLT_LOW   0x0002
#define EE_VADDR_VOLT_HIGH  0x0003
#define EE_CAL_MAGIC        0xCA1B

extern uint16_t VirtAddVarTab[NB_OF_VAR];   // defined in eeprom.c
/* USER CODE END PD */
```

### 3. main.c — state machine and variables (`USER CODE BEGIN PV`)

```c
typedef enum {
    CAL_IDLE = 0,
    CAL_STEP1,   // waiting for click at low reference voltage
    CAL_STEP2,   // waiting for click at high reference voltage
} CalibState;

CalibState cal_state = CAL_IDLE;

_Bool cal_capture_low_flag  = 0;   // set in TIM ISR, consumed in main loop
_Bool cal_capture_high_flag = 0;

float cal_volt_low  = 0.0f;        // voltagech0 reading at low ref
float cal_volt_high = 0.0f;        // voltagech0 reading at high ref
float cal_slope     = 1.0f;        // default = passthrough
float cal_intercept = 0.0f;

// Key debounce (all managed inside TIM ISR)
_Bool    key_raw_state    = 0;
_Bool    key_stable_state = 0;
uint8_t  key_debounce_cnt = 0;
uint16_t key_press_ticks  = 0;
_Bool    key_long_fired   = 0;

uint8_t led_tick_cnt = 0;
```

### 4. main.c — function prototypes (`USER CODE BEGIN 0`)

```c
void Cal_Load(void);
void Cal_Save(void);
```

### 5. main.c — TIM3 callback (key polling + debounce + LED blink)

Add inside `HAL_TIM_PeriodElapsedCallback`, in an `else if (htim->Instance == TIM3)` branch.
Each tick = 50 ms (prescaler=7200, period=500, 72 MHz clock).

```c
else if (htim->Instance == TIM3)
{
    // --- 1. Debounce (active-low key: RESET = pressed) ---
    _Bool raw = (HAL_GPIO_ReadPin(key_GPIO_Port, key_Pin) == GPIO_PIN_RESET);
    if (raw == key_raw_state)
    {
        if (key_debounce_cnt < 2) key_debounce_cnt++;
        if (key_debounce_cnt >= 2 && raw != key_stable_state)
        {
            key_stable_state = raw;
            if (raw)                          // press
            {
                key_press_ticks = 0;
                key_long_fired  = 0;
            }
            else                              // release = click candidate
            {
                if (!key_long_fired)
                {
                    if      (cal_state == CAL_STEP1) cal_capture_low_flag  = 1;
                    else if (cal_state == CAL_STEP2) cal_capture_high_flag = 1;
                    // In CAL_IDLE: click ignored
                }
                key_press_ticks = 0;
            }
        }
    }
    else
    {
        key_raw_state    = raw;
        key_debounce_cnt = 0;
    }

    // --- 2. Hold detection (3 s = 60 ticks × 50 ms), only in IDLE ---
    if (key_stable_state && cal_state == CAL_IDLE && !key_long_fired)
    {
        if (key_press_ticks < 0xFFFF) key_press_ticks++;
        if (key_press_ticks >= 60)
        {
            cal_state      = CAL_STEP1;
            key_long_fired = 1;
            led_tick_cnt   = 0;
            HAL_GPIO_WritePin(MCU_LED_GPIO_Port, MCU_LED_Pin, GPIO_PIN_SET);
        }
    }

    // --- 3. LED blink: 1/s in STEP1 (half-period=10 ticks), 2/s in STEP2 (5 ticks) ---
    if (cal_state == CAL_STEP1 || cal_state == CAL_STEP2)
    {
        led_tick_cnt++;
        uint8_t half_period = (cal_state == CAL_STEP1) ? 10 : 5;
        if (led_tick_cnt >= half_period)
        {
            led_tick_cnt = 0;
            HAL_GPIO_TogglePin(MCU_LED_GPIO_Port, MCU_LED_Pin);
        }
    }
}
```

> **Active-high key (pull-down):** change `GPIO_PIN_RESET` → `GPIO_PIN_SET` in the raw read line.

### 6. main.c — `Cal_Load` and `Cal_Save` (`USER CODE BEGIN 4`)

```c
void Cal_Load(void)
{
    uint16_t magic = 0, vlow = 0, vhigh = 0;

    if (EE_ReadVariable(EE_VADDR_MAGIC, &magic) != 0) return;  // not found
    if (magic != EE_CAL_MAGIC)                         return;  // virgin/invalid
    if (EE_ReadVariable(EE_VADDR_VOLT_LOW,  &vlow)  != 0) return;
    if (EE_ReadVariable(EE_VADDR_VOLT_HIGH, &vhigh) != 0) return;

    cal_volt_low  = (float)vlow  / 100.0f;
    cal_volt_high = (float)vhigh / 100.0f;
    if (cal_volt_high > cal_volt_low + 0.1f)
    {
        cal_slope     = (REF_HIGH - REF_LOW) / (cal_volt_high - cal_volt_low);
        cal_intercept = REF_LOW - cal_slope * cal_volt_low;
    }
}

void Cal_Save(void)
{
    HAL_FLASH_Unlock();
    EE_WriteVariable(EE_VADDR_VOLT_LOW,  (uint16_t)(cal_volt_low  * 100.0f));
    EE_WriteVariable(EE_VADDR_VOLT_HIGH, (uint16_t)(cal_volt_high * 100.0f));
    EE_WriteVariable(EE_VADDR_MAGIC,     EE_CAL_MAGIC);   // LAST — power-loss safe
    HAL_FLASH_Lock();
}
```

Replace `REF_HIGH` and `REF_LOW` with the actual reference voltages (e.g. `13.0f` and `8.0f`).

### 7. main.c — init + load before main loop (`USER CODE BEGIN 2`)

```c
HAL_TIM_Base_Start_IT(&htim3);   // start debounce timer

VirtAddVarTab[0] = EE_VADDR_MAGIC;
VirtAddVarTab[1] = EE_VADDR_VOLT_LOW;
VirtAddVarTab[2] = EE_VADDR_VOLT_HIGH;

HAL_FLASH_Unlock();
EE_Init();
HAL_FLASH_Lock();

Cal_Load();
```

### 8. main.c — consume flags and apply calibration (inside main loop, after ADC read)

```c
// After raw voltage is computed:
// voltagech0 = (VREF * ADC_VAL[0] / 4095.0) * gain;

if (cal_capture_low_flag)
{
    cal_capture_low_flag = 0;
    cal_volt_low = voltagech0;
    cal_state    = CAL_STEP2;
    led_tick_cnt = 0;
}
else if (cal_capture_high_flag)
{
    cal_capture_high_flag = 0;
    cal_volt_high = voltagech0;
    if (cal_volt_high > cal_volt_low + 0.1f)
    {
        cal_slope     = (REF_HIGH - REF_LOW) / (cal_volt_high - cal_volt_low);
        cal_intercept = REF_LOW - cal_slope * cal_volt_low;
        Cal_Save();                         // single call, runs once
    }
    cal_state = CAL_IDLE;
    HAL_GPIO_WritePin(MCU_LED_GPIO_Port, MCU_LED_Pin, GPIO_PIN_RESET);
}

float voltagech0_cal = cal_slope * voltagech0 + cal_intercept;
uint32_t batt_voltage_int = (uint32_t)(voltagech0_cal * 100.0f);
```

---

## Calibration Procedure (end-user)

1. Hold KEY for ≥ 3 seconds → LED starts blinking **1 time per second** (STEP1).
2. Apply the **low reference voltage** (e.g. 8.00 V) to the input. Wait for ADC to stabilize, then press KEY briefly.
3. LED switches to **2 blinks per second** (STEP2).
4. Apply the **high reference voltage** (e.g. 13.00 V) to the input. Wait, then press KEY briefly.
5. LED turns **off** — calibration complete and saved to Flash.
6. Power-cycle: calibration is automatically reloaded.

> Note: after pressing KEY at each step, there can be up to ~1 s delay before the reading is captured (ADC sampling is polled every 1 s in the main loop). Keep the reference voltage steady during this window.

---

## Adapting for a New Project

| What to change | Where |
|---|---|
| `REF_LOW`, `REF_HIGH` | `Cal_Load()` and the main loop flag consumer |
| KEY and LED GPIO port/pin | TIM ISR and EXTI callback |
| KEY polarity (`GPIO_PIN_RESET` vs `SET`) | TIM ISR debounce read |
| TIM instance | `else if (htim->Instance == TIM3)` |
| TIM period/prescaler | `MX_TIM3_Init()` — keep tick at 50 ms |
| ADC gain / voltage formula | `voltagech0 = ...` line before calibration block |
| EEPROM page addresses | `eeprom.h` (PAGE0/PAGE1 base addresses) — must be within Flash, not overlap firmware |
| `NB_OF_VAR` | `eeprom.h` — must be ≥ 3 |

---

## Key Design Decisions (for context)

- **Why TIM polling instead of EXTI for key?** EXTI fires on noise too. TIM polling every 50 ms gives inherent debounce without extra logic.
- **Why store `volt_low / volt_high` and not `slope / intercept`?** Both are positive and fit cleanly in `uint16_t × 100`. `intercept` can be negative and `slope` requires signed scaling — more complex to store/restore.
- **Are stored values affected by a previous bad calibration?** No. `cal_volt_low` and `cal_volt_high` are assigned directly from `voltagech0` (raw ADC result, before any calibration formula is applied). `Cal_Save()` stores these raw readings. Each new calibration run is completely independent of the previous one — a bad prior calibration cannot corrupt a new one.
- **Why magic number last?** If power cuts during `Cal_Save()`, the magic is absent on next boot → system falls back to `slope=1.0 / intercept=0.0` rather than using partial data.
- **Why ×100 scaling?** Gives 0.01 V resolution across 0–655 V range, well within the 0–15 V domain of this sensor.
