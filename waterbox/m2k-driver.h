/* m2k-driver.h - the core's own interface, between wbx-entry.cpp and
 * m2k-driver.cpp. These are the functions Chimera reaches through the guest
 * ABI; wbx-entry.cpp only renames them.
 * SPDX-License-Identifier: MIT
 */
#ifndef M2K_DRIVER_H
#define M2K_DRIVER_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* the project's mounted files decide the machine; 1 on success */
int m2k_init(void);
const char *m2k_error(void);

/* what the New Project window is told before a machine is built */
const char *m2k_suggest(void);

/* the game's own switches, as Chimera setting declarations (GetGameSettings) */
const char *m2k_game_settings(void);

/* a line per switch, for the test harness: key, chosen value, options */
const char *m2k_describe_dips(void);

/* a frame: one turn of the machine's own loop */
void m2k_frame(void);

/* the panel: what the package declares, and which of it this game has */
int m2k_button_count(void);
const char *m2k_button_name(int index);
const char *m2k_button_label(int index);
int m2k_button_active(int index);
void m2k_set_button(int index, int state);

int m2k_axis_count(void);
const char *m2k_axis_name(int index);
const char *m2k_axis_label(int index);
int m2k_axis_active(int index);
void m2k_set_axis(int index, int32_t value);

/* whether the game read any of its controls this frame */
int m2k_input_was_read(void);

/* the picture, BGRA in guest memory, and its size this frame */
uint32_t *m2k_video(int *width, int *height);
int m2k_aspect_x(void);
int m2k_aspect_y(void);

/* one frame's sound: interleaved signed 16-bit samples, and the number of
 * sample frames */
int16_t *m2k_audio(int *frames);

/* the machine's refresh rate, in thousandths of a hertz */
int m2k_refresh_millihertz(void);

/* the machine's memory, by MAME's own region names */
int m2k_domain_count(void);
const char *m2k_domain_name(int index);
uint8_t *m2k_domain_ptr(int index);
int64_t m2k_domain_size(int index);

/* what the machine keeps with the power off, as save data files */
int32_t m2k_save_count(void);
const char *m2k_save_name(int32_t index);
int64_t m2k_save_size(int32_t index);
const uint8_t *m2k_save_data(int32_t index);

#ifdef __cplusplus
}
#endif

#endif
