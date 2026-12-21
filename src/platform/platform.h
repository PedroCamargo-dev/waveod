/*
 * Platform interface: everything the application needs from the hardware.
 *
 * Two implementations exist:
 *   - src/board/qme200: the Matribox II Pro (QME-200) pedal, i.MX RT1062 Cortex-M7;
 *   - src/host:         a PC simulator that renders the UI to PNG files and replays scripted input.
 *
 * The rest of the code base only includes the headers of this directory.
 */
#pragma once

#include <stdint.h>

/* Bring up everything except audio (clocks, pins, display, controls). */
void plat_init(void);

/* Human readable platform name, shown in the diagnostics. */
const char *plat_name(void);

/* Core clock measured at start-up, in Hz (0 when unknown), and the one the bootloader left (the firmware sets
   600 MHz like the original when it was less). */
uint32_t plat_core_hz(void);
uint32_t plat_boot_core_hz(void);

/* Switch the core clock at once: 600 MHz (the original's) or an overclock, 696 to 816 MHz (the core voltage and
   the time base follow). `running` (when not 0) gets the new clock in Hz with interrupts still off, before any
   audio block runs on it: the audio engine's block timing must not lag (a block timed with the old clock after a
   change down looks shorter than it is, and the overload guard misses it). Returns the core clock now, measured,
   in Hz, unchanged when `mhz` is not one of these; 0 on the PC. */
uint32_t plat_set_core_mhz(uint32_t mhz, void (*running)(uint32_t hz));

/* The CPU die's temperature in tenths of a degree C (the on-chip sensor with its factory calibration), or
   PLAT_TEMP_NONE: no sensor (the PC), an uncalibrated part, or the first measurement not in yet. */
#define PLAT_TEMP_NONE (-32768)
int plat_cpu_temp(void);

/* The sensor's panic alarm at `tenths` of a degree C (0 = off, as every reset leaves it): above it for ~2 s (four
   measurements) the chip resets itself, whatever the software does; nothing warns the software first, and the
   reset clears the threshold again (measured on the pedal, 2026-12). 1 when set; 0 without a calibrated sensor. */
int plat_temp_panic(int tenths);

/* Restart in the bootloader's update mode after `delay_ms` (the PC editor's firmware update); no return. */
void plat_enter_bootloader(uint32_t delay_ms);

/* Restart after `delay_ms`: the bootloader starts the application the flash holds (after an update the
   application wrote itself, fw/fw_update.h), or waits for an update when there is none; no return. */
void plat_restart(uint32_t delay_ms);

#ifdef WAVEOD_ENABLE_LOOPER_DRUM
/* The drum machine's sounds and patterns (engine/drums.h), as the firmware file brought them; 0 = none. */
const void *plat_drum_pack(void);
#endif
