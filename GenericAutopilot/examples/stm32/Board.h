/* What the simulation needs from a board. This header also works in C, so that main.c can include it. */
#ifndef GAF_EXAMPLES_STM32_BOARD_H
#define GAF_EXAMPLES_STM32_BOARD_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

    /* ---- The board supplies these. ---- */

    /* Time since the start. Never decreases. */
    uint64_t gaf_board_microseconds(void);
    /* Sends text to the serial port, and returns when all of it was sent. */
    void gaf_board_write(const char* text, size_t length);

    /* ---- The simulation supplies this. ---- */

    /* Runs the configured simulation once. The helicopter example needs 4 KB of
     * stack and 90 KB of heap. Returns 0 if all went well. */
    int32_t gaf_run_simulation(void);

#ifdef __cplusplus
}
#endif

#endif
