# STM32F439NI hands-on workspace (VS Code)

Open `STM32F439_HandsOn.code-workspace` in VS Code.

| Folder | What it teaches | Source example (STM324x9I_EVAL) |
|---|---|---|
| IRQ_01_GPIO_EXTI | External interrupt on a button (EXTI line, NVIC, `HAL_GPIO_EXTI_Callback`) | Examples/GPIO/GPIO_EXTI |
| IRQ_02_TIM_TimeBase | Timer update interrupt (`HAL_TIM_PeriodElapsedCallback`) | Examples/TIM/TIM_TimeBase |
| IRQ_03_UART_IT | UART TX/RX in interrupt mode (`HAL_UART_Transmit_IT` / `Receive_IT`) | Examples/UART/UART_Hyperterminal_IT |
| IRQ_04_ADC_IT | ADC end-of-conversion interrupt (`HAL_ADC_ConvCpltCallback`) | Examples/ADC/ADC_RegularConversion_Interrupt |
| RTOS_01_ThreadCreation | Creating / suspending / resuming tasks | Applications/FreeRTOS/FreeRTOS_ThreadCreation |
| RTOS_02_Queues | Producer/consumer with queues | Applications/FreeRTOS/FreeRTOS_Queues |
| RTOS_03_Semaphore | Binary semaphore between tasks | Applications/FreeRTOS/FreeRTOS_Semaphore |
| RTOS_04_SemaphoreFromISR | Giving a semaphore from an interrupt (ISR → task) | Applications/FreeRTOS/FreeRTOS_SemaphoreFromISR |
| RTOS_05_Mutexes | Mutex / priority inheritance | Applications/FreeRTOS/FreeRTOS_Mutexes |
| RTOS_06_Timers | FreeRTOS software timers | Applications/FreeRTOS/FreeRTOS_Timers |

## Layout
- `Inc/`, `Src/` – your copy of the example code. Edit freely.
- HAL, CMSIS, BSP and FreeRTOS come from `D:\STM32\STM32CubeF4` (CMake cache variable `CUBE_F4`).
- Target: `STM32F439xx`, Cortex-M4F hard-float, startup `Startup/startup_stm32f439xx.s`, linker `STM32F439NIHX_FLASH.ld` (2 MB flash, 192 KB RAM + 64 KB CCM).

## Build / debug
- VS Code: pick the **Debug** preset in the CMake status bar, then **Build** (F7).
- Debug: Run and Debug → "STM32Cube: ST-LINK debug" (or the Cortex-Debug entry). The FreeRTOS projects show tasks in the STM32Cube RTOS view.
- Command line: `_tools\Build-All.ps1` builds every project.

## Add another example
```powershell
D:\STM32\workspace\_tools\New-F439Project.ps1 -Example Examples\EXTI\<name> -Name IRQ_05_<name>
```
Then add the folder to `STM32F439_HandsOn.code-workspace`.

## Note on the board
These examples target ST's STM324x9I-EVAL board (same STM32F439NI). On a custom board, check LED/button/UART pins
in `Inc/main.h` and the BSP calls in `Src/main.c` before flashing.

## License
Example sources in each project's `Inc/`, `Src/` and `Startup/` come from STMicroelectronics' STM32CubeF4 package and keep their original license headers (BSD-3-Clause / Apache-2.0, see each file). The HAL, CMSIS, BSP and FreeRTOS sources are not included here; get them from https://github.com/STMicroelectronics/STM32CubeF4.

