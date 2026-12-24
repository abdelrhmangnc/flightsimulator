# The simulation on an STM32

`examples/stm32` runs the helicopter-hold example on an STM32 microcontroller. It is still a simulation: the mock
helicopter and both teaching controllers run on the chip, and the only hardware used is the serial port. Nothing
reads a real sensor or drives an output pin, and nothing here is fit for a real vehicle
([decision D21](decisions.md)).

**Not tried on a real board.** It was run in the QEMU emulator, as an STM32F405. There, all results agree with
those of the desktop program within the usual 10^-9, which is checked on every push.

## What you need

The ready-made program is for an STM32F4 with at least 512 KB of flash and 128 KB of main RAM, such as the
NUCLEO-F446RE, NUCLEO-F411RE, or a board with an STM32F405 or F407. It takes about 250 KB of flash, 90 KB of heap,
and 4 KB of stack. A chip with less RAM is refused when linking.

The compiler must be GCC 11 or later. GCC 13.2 was used.

## Build in STM32CubeIDE

These steps follow ST's application note
[AN5952](https://www.st.com/resource/en/application_note/an5952-how-to-use-cmake-in-stm32cubeide-stmicroelectronics.pdf)
for STM32CubeIDE 2.0. They were **not tried** in the IDE itself, and names may differ in other versions. The note
asks for CMake 3.30.8 or later.

1. Choose **File > STM32 Project Create/Import**, then **Import STM32 Project > STM32 CMake Project**.
2. On the page for a project with existing CMake sources, select `GenericAutopilot/examples/stm32` as the source
   directory. Leave it where it is: it uses files from the rest of the repository.
3. Select your chip and finish. Then build the project, which gives `gaf_stm32f4.elf`.
4. Debug that file as an STM32 application.

For other memory sizes, set `GAF_FLASH_KB` and `GAF_RAM_KB`.

## Build on the command line

    cmake -S examples/stm32 -B build/stm32 -G Ninja
    cmake --build build/stm32

`arm-none-eabi-g++` must be on the `PATH`. On Ubuntu, `apt-get install gcc-arm-none-eabi
libstdc++-arm-none-eabi-newlib qemu-system-arm` gives the compiler and the emulator. This runs the program without a
board and compares the results:

    python3 tools/check_stm32.py build/stm32/gaf_stm32f4.elf tests/baselines/helicopter-hold

## See the results

The program sends its logs on USART2, pin PA2, at 115200 baud, 8 data bits, no parity, 1 stop bit. NUCLEO-64 boards
pass this on through their USB cable, as a serial port. A run sends about 750 KB, which takes a good minute.

Save what a terminal program receives, starting before the reset, as `properties.csv` in an empty directory. Then
draw it:

    python3 tools/plot_run.py <directory> --open

Rows of `properties.csv` arrive unchanged. All other files arrive on lines that start with `# `, among them
`timing.csv` with the execution time of each component on the chip. The last line is `# finished: ok`. If something
goes wrong, it starts with `# stopped:` and gives the reason, for example `out of memory`.

## Change the configuration

The chip cannot read XML, so the configuration is compiled in. Change the XML files, then export them:

    gaf_run --export-cpp examples/configurations/helicopter-hold.xml > examples/stm32/System_configuration.cpp

The export refuses an invalid configuration, and the chip checks it again when it starts. In PowerShell 5, use
`cmd /c` for this command, because its `>` writes another text encoding. Only the mock vehicles, their sensor and
controllers, and the two teaching controllers are on the chip. Other component types must be registered in
`Simulation_program.cpp`.

RAM is the usual limit. `queue-capacity` in the logging file costs about 100 bytes per entry, and must be at least
the number of properties recorded in one tick.

## Other STM32 chips

Add the directory to a CMake project for your chip, for example one that STM32CubeMX generated, with C++ enabled:

    add_subdirectory(<path>/GenericAutopilot/examples/stm32 gaf)
    target_link_libraries(<your program> PRIVATE gaf_stm32)

Then supply the two functions of `Board.h` and call the third from `main.c`. With ST's HAL and `huart2`:

```c
#include <Board.h>

uint64_t gaf_board_microseconds(void)
{
    return (uint64_t)HAL_GetTick() * 1000U; /* the timing report is then only exact to 1 ms */
}

void gaf_board_write(const char* text, size_t length)
{
    HAL_UART_Transmit(&huart2, (const uint8_t*)text, (uint16_t)length, HAL_MAX_DELAY);
}

/* in main(), after the peripherals are ready: */
gaf_run_simulation();
```

Linking this way was tried with a C program for a Cortex-M4, but not with ST's HAL or on another chip.
