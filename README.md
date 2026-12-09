# STM32 Nucleo Morse Code Translator

A small embedded project on the **NUCLEO-F411RE** (STM32F411RE, Arm Cortex-M4).
Text typed on a PC is sent to the board over the **serial port** and flashed in **Morse code** on the on-board LED.

Built step by step as a learning project. See the commit history for how it developed.

## Features

- **Serial port → Morse flashes:** type `morse SOS` in a serial terminal and LED LD2 flashes `... --- ...`
- **Serial command interface** over USART2 (115200 baud, via the ST-LINK virtual COM port)
- **Adjustable blink speed:** `slow` / `medium` / `fast` commands, or a button press
- **Non-blocking design:** LED timing uses `HAL_GetTick()` instead of `HAL_Delay()`, so the board keeps reading commands while it flashes Morse (a message can be cancelled with `stop`)

## Commands

Open a serial terminal (e.g. VS Code Serial Monitor) at **115200 baud, line ending CRLF**:

| Command | What it does |
|---|---|
| `morse <text>` | Flash the text in Morse code, e.g. `morse hello world` |
| `stop` | Stop the current Morse message |
| `slow` / `medium` / `fast` | Set the normal blink speed (2000 / 200 / 50 ms) |
| `help` | List the commands |

Example session:

```
Hello from STM32! Type help for commands.
> morse SOS
Morse: ... --- ...
Done.
> fast
Speed: fast (50 ms)
```

## Morse timing

One unit = 200 ms (`MORSE_UNIT_MS` in `main.c`).

| Element | LED | Length |
|---|---|---|
| Dot | on | 1 unit |
| Dash | on | 3 units |
| Gap inside a letter | off | 1 unit |
| Gap between letters | off | 3 units |
| Gap between words | off | 7 units |

Supported characters: letters A–Z (upper or lower case) and digits 0–9.

## How it works

1. **Receiving:** characters arrive one at a time over USART2 (`HAL_UART_Receive` with a 0 ms timeout, so it never waits). They are collected until Enter is pressed, then the command is checked with `strcmp`.
2. **Converting:** `morseStart()` looks up each character in a Morse table and builds a "timeline" of steps (LED on/off for N units).
3. **Playing:** `morseUpdate()` runs on every pass of the main loop and moves to the next step when its time is up.

All application code is in `Core/Src/main.c`, inside the STM32CubeMX `USER CODE` sections, so it is kept when the project is regenerated.

## Hardware

- NUCLEO-F411RE board, connected by USB (power, programming and serial all go through the on-board ST-LINK)
- **LD2** (green LED, PA5): Morse output
- **Button input on PC13:** on this particular board the blue user button B1 is not connected to PC13, so a jumper wire is used instead. Touching a wire from **CN7 pin 23 (PC13)** to **CN7 pin 8 (GND)** acts as a button press. The internal pull-up on PC13 is enabled in code.

## Tools

- STM32CubeMX: pin and clock configuration, code generation (CMake project)
- VS Code with the STM32CubeIDE for Visual Studio Code extension: build, flash and debug
- STM32CubeProgrammer: ST-LINK firmware update and flashing
- STM32Cube HAL drivers for STM32F4

## Build and run

1. Open the project folder in VS Code (with the STM32CubeIDE extension installed).
2. Build with **CMake: Build** (Debug preset).
3. Connect the board and press **F5** (launch configuration: *STM32Cube: STM32 Launch ST-Link GDB Server*), then continue past the breakpoint at `main()`.
4. Open a serial terminal on the board's COM port at 115200 baud.

## Project steps

1. Blink LD2 with `HAL_Delay`
2. Button input with edge detection and debouncing, non-blocking timing with `HAL_GetTick`
3. Sending messages to the PC over UART
4. Receiving commands from the PC
5. Morse part 1: serial text → Morse code on the LED
6. *(planned)* Morse part 2: tap Morse on the button → decoded letters on the PC
