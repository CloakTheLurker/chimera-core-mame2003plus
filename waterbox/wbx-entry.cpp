/* wbx-entry.cpp - the Chimera guest ABI over m2k-driver.
 *
 * Compiles identically for the guest (miniBox emulibc) and for the native
 * reference build (native-shim/emulibc.h), which is what makes the
 * comparison of the two a real proof: the same driver, the same exports, one
 * in the sandbox and one out of it.
 * SPDX-License-Identifier: MIT
 */
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

#include <emulibc.h>
#include <waterbox_settings.h>
#include <waterbox_slots.h>

#include "m2k-driver.h"

extern "C" {

ECL_EXPORT const char *GetLoadError(void) { return m2k_error(); }

/* Called INSTEAD of Init, on the same files: what this core says of the game
 * for the new-project wizard (engine.h, ce_suggest_settings). */
ECL_EXPORT const char *SuggestSettings(void) { return m2k_suggest(); }

ECL_EXPORT const char *GetGameSettings(void)
{
	/* MAME 2003-Plus's per-game switches are its own core options, not a
	 * declaration this core can carry: an empty list is the honest answer. */
	return "[]";
}

ECL_EXPORT int Init(void) { return m2k_init(); }

ECL_EXPORT void SetButton(int32_t index, int32_t state) { m2k_set_button(index, state); }
ECL_EXPORT int IsButtonActive(int32_t index) { return m2k_button_active(index); }
ECL_EXPORT const char *GetButtonName(int32_t index) { return m2k_button_name(index); }
ECL_EXPORT const char *GetButtonLabel(int32_t index) { return m2k_button_label(index); }
ECL_EXPORT int GetButtonCount(void) { return m2k_button_count(); }

ECL_EXPORT void FrameAdvance(uint64_t) { m2k_frame(); }

ECL_EXPORT int IsAxisActive(int32_t index) { return m2k_axis_active(index); }
ECL_EXPORT void SetAxis(int32_t index, int32_t value) { m2k_set_axis(index, value); }
ECL_EXPORT int GetAxisCount(void) { return m2k_axis_count(); }
ECL_EXPORT const char *GetAxisName(int32_t index) { return m2k_axis_name(index); }
ECL_EXPORT const char *GetAxisLabel(int32_t index) { return m2k_axis_label(index); }

ECL_EXPORT int InputWasRead(void) { return m2k_input_was_read(); }
ECL_EXPORT void SetRenderingEnabled(int) {}

ECL_EXPORT uint32_t *GetVideoBgra(void)
{
	int w, h;
	return m2k_video(&w, &h);
}
ECL_EXPORT int GetVideoWidth(void)
{
	int w, h;
	m2k_video(&w, &h);
	return w;
}
ECL_EXPORT int GetVideoHeight(void)
{
	int w, h;
	m2k_video(&w, &h);
	return h;
}
ECL_EXPORT int GetDisplayAspectX(void) { return m2k_aspect_x(); }
ECL_EXPORT int GetDisplayAspectY(void) { return m2k_aspect_y(); }

ECL_EXPORT int16_t *GetAudio(void)
{
	int n;
	return m2k_audio(&n);
}
ECL_EXPORT int GetAudioSampleCount(void)
{
	int n;
	m2k_audio(&n);
	return n;
}

ECL_EXPORT int GetVsyncNumerator(void) { return m2k_refresh_millihertz(); }
ECL_EXPORT int GetVsyncDenominator(void) { return 1000; }

ECL_EXPORT int GetMemoryDomainCount(void) { return m2k_domain_count(); }
ECL_EXPORT const char *GetMemoryDomainName(int i) { return m2k_domain_name(i); }
ECL_EXPORT uint8_t *GetMemoryDomainPtr(int i) { return m2k_domain_ptr(i); }
ECL_EXPORT int64_t GetMemoryDomainSize(int i) { return m2k_domain_size(i); }
ECL_EXPORT int GetMemoryDomainWritable(int i) { return i >= 0 && i < m2k_domain_count(); }

/* no save data: what a device keeps with the power off is part of the whole
 * machine's savestate, and MAME 2003-Plus writes NVRAM through its own files,
 * which this core does not mount for writing. */
ECL_EXPORT int32_t GetSaveDataFileCount(void) { return 0; }
ECL_EXPORT const char *GetSaveDataFileName(int32_t) { return ""; }
ECL_EXPORT int64_t GetSaveDataFileSize(int32_t) { return 0; }
ECL_EXPORT const uint8_t *GetSaveDataFileBuffer(int32_t) { return nullptr; }

} /* extern "C" */
