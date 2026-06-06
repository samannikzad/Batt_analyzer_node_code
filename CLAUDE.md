# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

Bare-metal embedded firmware for STM32F103C8Tx (ARM Cortex-M3) targeting a battery analyzer node. The device measures voltage and current via ADC, communicates over RS-485/UART, and is configured via DIP switches. Likely implements a Modbus-based protocol (naming conventions: `MB_MSG_end_Flag`, `rx_buff`).

## Build System

This project is built with **STM32CubeIDE** (Eclipse CDT + GNU Make). Build artifacts go to the `Debug/` directory.

- **Open project**: Import `.project` into STM32CubeIDE
- **Build**: `Project > Build All` in IDE, or from command line:
  ```
  cd Debug && make all
  ```
- **Flash**: Use STM32CubeIDE's debug/run configuration with ST-Link
- **Regenerate HAL init code**: Open `Batt_analyzer_node_code.ioc` in STM32CubeIDE and click "Generate Code" — this overwrites code outside `USER CODE BEGIN/END` markers

## Hardware Configuration

- **MCU**: STM32F103C8Tx, 72 MHz (HSE 8 MHz × PLL9), LQFP48
- **FLASH**: 64 KB at `0x08000000`, **RAM**: 20 KB at `0x20000000`
- **USART1**: 115200 baud — PA9 (TX), PA10 (RX); interrupt-driven RX
- **ADC1** (3 channels): PA2 = current sense (`ADC_N`), PA3 = voltage sense (`ADC_V`), VREFINT = calibration reference
- **TIM1** (prescaler 71, period 270): message-end timeout (~2 ms ticks)
- **TIM3** (prescaler 7200, period 10000): general timing (currently unused in main loop)
- **RS-485**: PA8 (`DE`) controls transceiver direction
- **DIP switches**: PB3–PB9 (`dip1`–`dip7`) for node configuration
- **LED**: PB0 (`MCU_LED`)
- **Key input**: PA15 (rising-edge interrupt)

## Architecture

### Main Loop (`Core/Src/main.c`)

The application runs a single infinite loop (no RTOS). Key responsibilities:
1. Continuously samples ADC channels (voltage, current, VREF)
2. Computes calibrated values: `Volt_cal = VREF_CAL * 3.3f / VREF * ADC_value / 4095 * gain`
3. Polls `MB_MSG_end_Flag` to process completed UART messages
4. Drives `DE` pin to control RS-485 TX/RX direction

### UART / Message Reception

Reception is interrupt-driven, one byte at a time via `HAL_UART_Receive_IT`. Each received character:
- Appends to `rx_buff[100]`
- Restarts TIM1 in `HAL_UART_RxCpltCallback()`

TIM1 fires when no new byte arrives for ~2 ms. After two consecutive TIM1 timeouts (`tim1_ft` flag), `MB_MSG_end_Flag = 1` signals a complete frame to the main loop.

### ADC Channel Selection

Three helper functions switch the active ADC1 channel before conversion:
- `ADC_Select_V()` → PA3
- `ADC_Select_N()` → PA2
- `ADC_Select_VREF()` → internal reference

Each runs `HAL_ADCEx_Calibration_Start()` before polling for a result.

### STM32CubeIDE Code Generation Convention

All user code must live between `/* USER CODE BEGIN <tag> */` and `/* USER CODE END <tag> */` markers. Code outside these blocks is overwritten when regenerating from the `.ioc` file.

Key files:
- `Core/Src/main.c` — application logic (~590 lines)
- `Core/Src/stm32f1xx_it.c` — ISRs (TIM1/TIM3 period elapsed, USART1 IRQ)
- `Core/Src/stm32f1xx_hal_msp.c` — HAL MSP low-level peripheral init
- `Core/Inc/main.h` — pin alias macros and extern declarations
- `STM32F103C8TX_FLASH.ld` — linker script (do not edit manually)
- `Drivers/` — CMSIS + STM32 HAL (auto-managed, do not modify)
