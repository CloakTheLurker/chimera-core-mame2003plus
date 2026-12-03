// m2k-driver.cpp - MAME 2003-Plus behind Chimera's guest interface.
//
// MAME 2003-Plus ships as a libretro core: the emulator and a frontend
// contract (retro_init, retro_load_game, retro_run) in one library. This
// file is the small frontend that contract asks for - a log, a directory, a
// settings map, a picture, a sound card and a joypad - and it compiles
// identically for the native reference and for miniBox.
//
// It is deliberately the same shape as chimera-core-mame's driver: a game is
// named by its rom set, the machine runs one turn per frame, the panel is
// written straight into the core's input states each frame, and no host
// clock, thread or file is consulted. What MAME 2003-Plus already decides -
// its machine loop, its video renderer, its sound mixer - is left alone.
//
// SPDX-License-Identifier: MIT

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <strings.h>
#include <string>
#include <vector>

#include <emulibc.h>
#include <waterbox_settings.h>
#include <waterbox_slots.h>

#include <libretro.h>

extern "C" {
#include "mame.h"
#include "driver.h"
#include "common.h"
#include "inptport.h"
#include "mame2003.h"
}

#include "m2k-driver.h"

/* the panel, generated from waterbox/panel.txt by build-core.sh */
#include "panel-list.inc"

/* the core's own entry points (mame2003.c) that the libretro frontend
 * normally calls through the environment; called directly here */
extern "C" void retro_describe_controls(void);
extern "C" const struct GameDriver *game_driver;
extern "C" int retro_running;
extern "C" struct osd_create_params video_config;
extern "C" unsigned vis_width, vis_height;

namespace {

constexpr int kMaxSide = 2048;          // waterbox.config, video
constexpr int kMaxSamples = 65536;      // one frame's stereo sample frames, room
constexpr int kMaxPlayers = 8;

// ---- panel -----------------------------------------------------------------

enum Device { kJoypad, kAnalog, kMouse, kLightgun };

struct ButtonMap
{
	int port;
	Device device;
	unsigned index;
	unsigned id;
};

struct AxisMap
{
	int port;
	Device device;
	unsigned index;
	unsigned id;
};

std::vector<ButtonMap> s_buttons;
std::vector<AxisMap> s_axes;
std::vector<const char *> s_buttonNames;
std::vector<const char *> s_axisNames;
uint8_t s_buttonState[4096];
int32_t s_axisState[4096];
std::string s_buttonLabel[4096];
std::string s_axisLabel[4096];
bool s_buttonActive[4096];
bool s_axisActive[4096];
int s_buttonCount;
int s_axisCount;

const unsigned kJoyIds[10] = {
	RETRO_DEVICE_ID_JOYPAD_B,
	RETRO_DEVICE_ID_JOYPAD_A,
	RETRO_DEVICE_ID_JOYPAD_Y,
	RETRO_DEVICE_ID_JOYPAD_X,
	RETRO_DEVICE_ID_JOYPAD_L,
	RETRO_DEVICE_ID_JOYPAD_R,
	RETRO_DEVICE_ID_JOYPAD_L2,
	RETRO_DEVICE_ID_JOYPAD_R2,
	RETRO_DEVICE_ID_JOYPAD_L3,
	RETRO_DEVICE_ID_JOYPAD_R3,
};

bool PlayerOf(const char *name, int &player, const char *&rest)
{
	if (name == nullptr || name[0] != 'P' || name[1] < '1' || name[1] > '9')
		return false;
	player = name[1] - '0';
	if (name[2] != ' ') return false;
	rest = name + 3;
	return true;
}

bool ParseButton(const char *name, ButtonMap &m)
{
	int player = 0;
	const char *rest = nullptr;
	if (!PlayerOf(name, player, rest)) return false;
	m.port = player - 1;
	m.device = kJoypad;
	m.index = 0;
	if (!strcmp(rest, "Up")) m.id = RETRO_DEVICE_ID_JOYPAD_UP;
	else if (!strcmp(rest, "Down")) m.id = RETRO_DEVICE_ID_JOYPAD_DOWN;
	else if (!strcmp(rest, "Left")) m.id = RETRO_DEVICE_ID_JOYPAD_LEFT;
	else if (!strcmp(rest, "Right")) m.id = RETRO_DEVICE_ID_JOYPAD_RIGHT;
	else if (!strcmp(rest, "Start")) m.id = RETRO_DEVICE_ID_JOYPAD_START;
	else if (!strcmp(rest, "Coin")) m.id = RETRO_DEVICE_ID_JOYPAD_SELECT;
	else if (!strncmp(rest, "Button ", 7))
	{
		const int n = atoi(rest + 7);
		if (n < 1 || n > 10) return false;
		m.id = kJoyIds[n - 1];
	}
	else return false;
	return true;
}

bool ParseAxis(const char *name, AxisMap &m)
{
	int player = 0;
	const char *rest = nullptr;
	if (!PlayerOf(name, player, rest)) return false;
	m.port = player - 1;
	m.index = 0;
	if (!strcmp(rest, "Left Stick X")) { m.device = kAnalog; m.index = RETRO_DEVICE_INDEX_ANALOG_LEFT; m.id = RETRO_DEVICE_ID_ANALOG_X; }
	else if (!strcmp(rest, "Left Stick Y")) { m.device = kAnalog; m.index = RETRO_DEVICE_INDEX_ANALOG_LEFT; m.id = RETRO_DEVICE_ID_ANALOG_Y; }
	else if (!strcmp(rest, "Right Stick X")) { m.device = kAnalog; m.index = RETRO_DEVICE_INDEX_ANALOG_RIGHT; m.id = RETRO_DEVICE_ID_ANALOG_X; }
	else if (!strcmp(rest, "Right Stick Y")) { m.device = kAnalog; m.index = RETRO_DEVICE_INDEX_ANALOG_RIGHT; m.id = RETRO_DEVICE_ID_ANALOG_Y; }
	else if (!strcmp(rest, "Mouse X")) { m.device = kMouse; m.id = RETRO_DEVICE_ID_MOUSE_X; }
	else if (!strcmp(rest, "Mouse Y")) { m.device = kMouse; m.id = RETRO_DEVICE_ID_MOUSE_Y; }
	else if (!strcmp(rest, "Lightgun X")) { m.device = kLightgun; m.id = RETRO_DEVICE_ID_LIGHTGUN_SCREEN_X; }
	else if (!strcmp(rest, "Lightgun Y")) { m.device = kLightgun; m.id = RETRO_DEVICE_ID_LIGHTGUN_SCREEN_Y; }
	else return false;
	return true;
}

void BuildPanel()
{
	s_buttonCount = 0;
	s_axisCount = 0;
	for (int i = 0; kPanelList[i] != nullptr; i++)
	{
		ButtonMap m = {};
		if (ParseButton(kPanelList[i], m) && s_buttonCount < int(sizeof s_buttonState))
		{
			s_buttons.push_back(m);
			s_buttonNames.push_back(kPanelList[i]);
			s_buttonCount++;
		}
	}
	for (int i = 0; kPanelAxes[i].token != nullptr; i++)
	{
		AxisMap m = {};
		if (ParseAxis(kPanelAxes[i].token, m) && s_axisCount < int(sizeof s_axisState))
		{
			s_axes.push_back(m);
			s_axisNames.push_back(kPanelAxes[i].token);
			s_axisCount++;
		}
	}
}

// ---- libretro frontend state ----------------------------------------------

std::string s_error;
std::string s_log;
std::vector<std::pair<std::string, std::string> > s_defaults;   // core option -> default
std::vector<std::pair<std::string, std::string> > s_overrides;  // core option -> our value

struct Descriptor
{
	int port;
	unsigned device;
	unsigned index;
	unsigned id;
	std::string description;
};
std::vector<Descriptor> s_descriptors;

unsigned s_pixelFormat = RETRO_PIXEL_FORMAT_0RGB1555;
unsigned s_videoW, s_videoH;
uint32_t *s_video;
int16_t *s_audio;
int s_audioFrames;
bool s_inited;
bool s_polled;
int s_inputReadFlag;

struct retro_game_geometry s_geometry;
double s_fps = 60.0;
double s_sampleRate = 48000.0;

void Log(enum retro_log_level level, const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	char line[2048];
	vsnprintf(line, sizeof line, fmt, ap);
	va_end(ap);
	/* Every level the core logs goes to stderr, which the frontend's Log
	 * Window copies: an ERROR is what a failed load needs most, and dropping
	 * it hid the "NOT FOUND" lines that explain why a set will not load. */
	if (level <= RETRO_LOG_ERROR) fputs(line, stderr);
	if (level <= RETRO_LOG_ERROR && s_log.size() < 60000) s_log += line;
}

const char *FindDefault(const std::string &key)
{
	for (size_t i = 0; i < s_defaults.size(); i++)
		if (s_defaults[i].first == key) return s_defaults[i].second.c_str();
	return nullptr;
}

void RememberDefault(const char *key, const char *value)
{
	if (!key || !value) return;
	for (size_t i = 0; i < s_defaults.size(); i++)
		if (s_defaults[i].first == key) { s_defaults[i].second = value; return; }
	s_defaults.push_back(std::make_pair(std::string(key), std::string(value)));
}

const char *Override(const char *key)
{
	/* MAME 2003-Plus has one X-Y device shared by every machine. Which one a
	 * game wants is decided by the machine's own controls: a light gun reads
	 * absolute screen positions, a trackball, dial or paddle reads movement,
	 * and anything else reads neither. */
	if (!strcmp(key, "mame2003-plus_xy_device"))
	{
		if (options.content_flags[CONTENT_LIGHTGUN]) return "lightgun";
		if (options.content_flags[CONTENT_TRACKBALL] || options.content_flags[CONTENT_DIAL]
		    || options.content_flags[CONTENT_PADDLE] || options.content_flags[CONTENT_AD_STICK]) return "mouse";
		return "disabled";
	}
	for (size_t i = 0; i < s_overrides.size(); i++)
		if (s_overrides[i].first == key) return s_overrides[i].second.c_str();
	return nullptr;
}

/* MAME 2003-Plus's own defaults decide the machine except where this core
 * must: no recompiler (not portable, not deterministic), no threads, no
 * frameskip, no UI, no file written, and the X-Y device the game has. */
void SetOverrides()
{
	s_overrides.push_back(std::make_pair("mame2003-plus_frameskip", "disabled"));
	s_overrides.push_back(std::make_pair("mame2003-plus_sample_rate", "48000"));
	/* The owner moved the startup copyright warning to the Log Window: the
	 * screen message is skipped, and patch 0007 logs the same text at warning
	 * level. MAME 2003-Plus's licence asks that the startup information
	 * screens not be removed; this is the owner's decision. */
	s_overrides.push_back(std::make_pair("mame2003-plus_skip_disclaimer", "enabled"));
	s_overrides.push_back(std::make_pair("mame2003-plus_display_setup", "disabled"));
	s_overrides.push_back(std::make_pair("mame2003-plus_autosave_hiscore", "disabled"));
	s_overrides.push_back(std::make_pair("mame2003-plus_core_sys_subfolder", "disabled"));
	s_overrides.push_back(std::make_pair("mame2003-plus_core_save_subfolder", "disabled"));
	s_overrides.push_back(std::make_pair("mame2003-plus_mame_remapping", "disabled"));
	s_overrides.push_back(std::make_pair("mame2003-plus_input_interface", "retropad"));
	s_overrides.push_back(std::make_pair("mame2003-plus_tate_mode", "disabled"));
	s_overrides.push_back(std::make_pair("mame2003-plus_four_way_emulation", "disabled"));
	s_overrides.push_back(std::make_pair("mame2003-plus_crosshair_enabled", "disabled"));
	s_overrides.push_back(std::make_pair("mame2003-plus_mips_dynarec", "disabled"));
	s_overrides.push_back(std::make_pair("mame2003-plus_adsp_dynarec", "disabled"));
	s_overrides.push_back(std::make_pair("mame2003-plus_sh2_dynarec", "disabled"));
	s_overrides.push_back(std::make_pair("mame2003-plus_sh3_dynarec", "disabled"));
	s_overrides.push_back(std::make_pair("mame2003-plus_stv_video_threads", "disabled"));
	s_overrides.push_back(std::make_pair("mame2003-plus_cheat_input_ports", "disabled"));
	s_overrides.push_back(std::make_pair("mame2003-plus_digital_joy_centering", "disabled"));
}

bool Env(unsigned cmd, void *data)
{
	switch (cmd)
	{
	case RETRO_ENVIRONMENT_GET_LOG_INTERFACE:
		((struct retro_log_callback *)data)->log = Log;
		return true;
	case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
	case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY:
		*(const char **)data = ".";
		return true;
	case RETRO_ENVIRONMENT_GET_VARIABLE:
	{
		struct retro_variable *v = (struct retro_variable *)data;
		const char *value = Override(v->key);
		if (!value) value = FindDefault(v->key);
		if (!value) return false;
		v->value = value;
		return true;
	}
	case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE:
		*(bool *)data = false;
		return true;
	case RETRO_ENVIRONMENT_SET_VARIABLES:
	{
		/* the old form: "key", "first|second|..." */
		const struct retro_variable *v = (const struct retro_variable *)data;
		for (; v && v->key; v++)
		{
			const char *bar = v->value ? strchr(v->value, '|') : nullptr;
			std::string first = v->value ? std::string(v->value, bar ? size_t(bar - v->value) : strlen(v->value)) : std::string();
			RememberDefault(v->key, first.c_str());
		}
		return true;
	}
	case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_V2:
	{
		const struct retro_core_options_v2 *o = (const struct retro_core_options_v2 *)data;
		if (!o || !o->definitions) return false;
		for (const struct retro_core_option_v2_definition *d = o->definitions; d->key; d++)
			RememberDefault(d->key, d->default_value);
		return true;
	}
	case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_V2_INTL:
	{
		const struct retro_core_options_v2_intl *o = (const struct retro_core_options_v2_intl *)data;
		if (!o || !o->us || !o->us->definitions) return false;
		for (const struct retro_core_option_v2_definition *d = o->us->definitions; d->key; d++)
			RememberDefault(d->key, d->default_value);
		return true;
	}
	case RETRO_ENVIRONMENT_SET_CORE_OPTIONS:
	{
		const struct retro_core_option_definition *o = (const struct retro_core_option_definition *)data;
		for (; o && o->key; o++) RememberDefault(o->key, o->default_value);
		return true;
	}
	case RETRO_ENVIRONMENT_GET_CORE_OPTIONS_VERSION:
		*(unsigned *)data = 2;
		return true;
	case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT:
		s_pixelFormat = *(const enum retro_pixel_format *)data;
		return s_pixelFormat == RETRO_PIXEL_FORMAT_XRGB8888;
	case RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS:
	{
		s_descriptors.clear();
		const struct retro_input_descriptor *d = (const struct retro_input_descriptor *)data;
		for (; d && d->description; d++)
		{
			Descriptor x;
			x.port = d->port;
			x.device = d->device;
			x.index = d->index;
			x.id = d->id;
			x.description = d->description;
			s_descriptors.push_back(x);
		}
		return true;
	}
	case RETRO_ENVIRONMENT_SET_CONTROLLER_INFO:
		return true;
	case RETRO_ENVIRONMENT_SET_GEOMETRY:
		s_geometry = *(const struct retro_game_geometry *)data;
		return true;
	case RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO:
	{
		const struct retro_system_av_info *av = (const struct retro_system_av_info *)data;
		s_geometry = av->geometry;
		s_fps = av->timing.fps;
		s_sampleRate = av->timing.sample_rate;
		return true;
	}
	case RETRO_ENVIRONMENT_SET_ROTATION:
		/* MAME rotates the machine's own picture internally, which is what
		 * the frontend wants; a frontend rotation would rotate it twice */
		return false;
	case RETRO_ENVIRONMENT_GET_CAN_DUPE:
		*(bool *)data = true;
		return true;
	case RETRO_ENVIRONMENT_GET_VFS_INTERFACE:
		return false;
	case RETRO_ENVIRONMENT_SET_PERFORMANCE_LEVEL:
	case RETRO_ENVIRONMENT_SET_MESSAGE:
	case RETRO_ENVIRONMENT_SET_MESSAGE_EXT:
	case RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME:
	case RETRO_ENVIRONMENT_SET_SERIALIZATION_QUIRKS:
		return true;
	case RETRO_ENVIRONMENT_SET_AUDIO_BUFFER_STATUS_CALLBACK:
	case RETRO_ENVIRONMENT_GET_LED_INTERFACE:
	case RETRO_ENVIRONMENT_GET_PERF_INTERFACE:
		return false;
	default:
		return false;
	}
}

void VideoRefresh(const void *data, unsigned width, unsigned height, size_t pitch)
{
	if (width == 0 || height == 0) return;
	s_videoW = width;
	s_videoH = height;
	if (!s_video) s_video = (uint32_t *)alloc_invisible(sizeof(uint32_t) * kMaxSide * kMaxSide);
	if (!s_video) return;
	if (!data) return;            /* a duplicated frame: keep the last picture */
	const unsigned w = width < unsigned(kMaxSide) ? width : unsigned(kMaxSide);
	const unsigned h = height < unsigned(kMaxSide) ? height : unsigned(kMaxSide);
	const uint8_t *src = (const uint8_t *)data;
	for (unsigned y = 0; y < h; y++)
	{
		const uint8_t *row = src + y * pitch;
		/* the frontend reads the picture as width * height pixels, so the
		 * destination is packed, not the full square the arena holds */
		uint32_t *dst = s_video + y * w;
		if (s_pixelFormat == RETRO_PIXEL_FORMAT_XRGB8888)
		{
			const uint32_t *p = (const uint32_t *)row;
			for (unsigned x = 0; x < w; x++) dst[x] = p[x] | 0xff000000u;
		}
		else if (s_pixelFormat == RETRO_PIXEL_FORMAT_RGB565)
		{
			const uint16_t *p = (const uint16_t *)row;
			for (unsigned x = 0; x < w; x++)
			{
				const uint32_t c = p[x];
				const uint32_t r = (c >> 11) & 0x1f, g = (c >> 5) & 0x3f, b = c & 0x1f;
				dst[x] = 0xff000000u | ((r * 255 / 31) << 16) | ((g * 255 / 63) << 8) | (b * 255 / 31);
			}
		}
		else
		{
			const uint16_t *p = (const uint16_t *)row;
			for (unsigned x = 0; x < w; x++)
			{
				const uint32_t c = p[x];
				const uint32_t r = (c >> 10) & 0x1f, g = (c >> 5) & 0x1f, b = c & 0x1f;
				dst[x] = 0xff000000u | ((r * 255 / 31) << 16) | ((g * 255 / 31) << 8) | (b * 255 / 31);
			}
		}
	}
}

size_t AudioBatch(const int16_t *data, size_t frames)
{
	if (!s_audio) s_audio = (int16_t *)alloc_invisible(sizeof(int16_t) * 2 * kMaxSamples);
	if (!s_audio) return frames;
	if (s_audioFrames + int(frames) > kMaxSamples) frames = size_t(kMaxSamples - s_audioFrames);
	if (frames) memcpy(s_audio + s_audioFrames * 2, data, frames * 2 * sizeof(int16_t));
	s_audioFrames += int(frames);
	return frames;
}

void InputPoll(void) { s_polled = true; }

int16_t ButtonAt(int port, unsigned id)
{
	for (int i = 0; i < s_buttonCount; i++)
		if (s_buttons[i].port == port && s_buttons[i].device == kJoypad && s_buttons[i].id == id)
			return s_buttonState[i] ? 1 : 0;
	return 0;
}

int16_t AxisAt(int port, Device device, unsigned index, unsigned id)
{
	for (int i = 0; i < s_axisCount; i++)
		if (s_axes[i].port == port && s_axes[i].device == device && s_axes[i].index == index && s_axes[i].id == id)
		{
			int32_t v = s_axisState[i];
			if (v < -32768) v = -32768;
			if (v > 32767) v = 32767;
			return int16_t(v);
		}
	return 0;
}

int16_t InputState(unsigned port, unsigned device, unsigned index, unsigned id)
{
	if (port >= unsigned(kMaxPlayers)) return 0;
	switch (device)
	{
	case RETRO_DEVICE_JOYPAD:
		return ButtonAt(int(port), id);
	case RETRO_DEVICE_ANALOG:
		return AxisAt(int(port), kAnalog, index, id);
	case RETRO_DEVICE_MOUSE:
		return AxisAt(int(port), kMouse, 0, id);
	case RETRO_DEVICE_LIGHTGUN:
		if (id == RETRO_DEVICE_ID_LIGHTGUN_TRIGGER) return ButtonAt(int(port), RETRO_DEVICE_ID_JOYPAD_B);
		if (id == RETRO_DEVICE_ID_LIGHTGUN_AUX_A) return ButtonAt(int(port), RETRO_DEVICE_ID_JOYPAD_A);
		if (id == RETRO_DEVICE_ID_LIGHTGUN_AUX_B) return ButtonAt(int(port), RETRO_DEVICE_ID_JOYPAD_Y);
		if (id == RETRO_DEVICE_ID_LIGHTGUN_AUX_C) return ButtonAt(int(port), RETRO_DEVICE_ID_JOYPAD_X);
		if (id == RETRO_DEVICE_ID_LIGHTGUN_START) return ButtonAt(int(port), RETRO_DEVICE_ID_JOYPAD_START);
		if (id == RETRO_DEVICE_ID_LIGHTGUN_SELECT) return ButtonAt(int(port), RETRO_DEVICE_ID_JOYPAD_SELECT);
		if (id == RETRO_DEVICE_ID_LIGHTGUN_DPAD_UP) return ButtonAt(int(port), RETRO_DEVICE_ID_JOYPAD_UP);
		if (id == RETRO_DEVICE_ID_LIGHTGUN_DPAD_DOWN) return ButtonAt(int(port), RETRO_DEVICE_ID_JOYPAD_DOWN);
		if (id == RETRO_DEVICE_ID_LIGHTGUN_DPAD_LEFT) return ButtonAt(int(port), RETRO_DEVICE_ID_JOYPAD_LEFT);
		if (id == RETRO_DEVICE_ID_LIGHTGUN_DPAD_RIGHT) return ButtonAt(int(port), RETRO_DEVICE_ID_JOYPAD_RIGHT);
		return AxisAt(int(port), kLightgun, 0, id);
	default:
		return 0;
	}
}

std::string Basename(const std::string &path)
{
	size_t slash = path.find_last_of("/\\");
	return slash == std::string::npos ? path : path.substr(slash + 1);
}

std::string Stem(const std::string &name)
{
	size_t dot = name.rfind('.');
	std::string s = dot == std::string::npos ? name : name.substr(0, dot);
	for (size_t i = 0; i < s.size(); i++)
		if (s[i] >= 'A' && s[i] <= 'Z') s[i] = char(s[i] - 'A' + 'a');
	return s;
}

bool FileExists(const char *name)
{
	FILE *f = fopen(name, "rb");
	if (!f) return false;
	fclose(f);
	return true;
}

/* The game the project mounted. A project's slots name it; a rom opened
 * without one is named by rom.name. The name is bare because the engine
 * mounts slot files under their own names, and MAME's own content path is
 * the folder they are in. */
std::string FindGame()
{
	char name[1024];
	if (wbx_slot_name("game", 0, name, sizeof name) || wbx_slot_name("romset", 0, name, sizeof name))
		return std::string(name);
	FILE *f = fopen("rom.name", "rb");
	if (f)
	{
		size_t n = fread(name, 1, sizeof name - 1, f);
		fclose(f);
		name[n] = '\0';
		while (n > 0 && (name[n - 1] == '\n' || name[n - 1] == '\r' || name[n - 1] == ' ')) name[--n] = '\0';
		return std::string(name);
	}
	return std::string();
}

const struct GameDriver *FindDriver(const std::string &game)
{
	const std::string stem = Stem(game);
	for (int i = 0; i < total_drivers; i++)
		if (drivers[i] && drivers[i]->name && !strcasecmp(drivers[i]->name, stem.c_str()))
			return drivers[i];
	return nullptr;
}

bool HasFlag(int flag) { return options.content_flags[flag] != 0; }

void ComputeActive()
{
	for (int i = 0; i < s_buttonCount; i++)
	{
		s_buttonActive[i] = false;
		for (size_t d = 0; d < s_descriptors.size(); d++)
			if (s_descriptors[d].port == s_buttons[i].port && s_descriptors[d].id == s_buttons[i].id
			    && (s_descriptors[d].device == RETRO_DEVICE_JOYPAD || s_descriptors[d].device == RETRO_DEVICE_NONE))
			{
				s_buttonActive[i] = true;
				s_buttonLabel[i] = s_descriptors[d].description;
				break;
			}
	}
	const bool sticks = HasFlag(CONTENT_AD_STICK) || HasFlag(CONTENT_DUAL_JOYSTICK);
	const bool mouse = HasFlag(CONTENT_TRACKBALL) || HasFlag(CONTENT_DIAL) || HasFlag(CONTENT_PADDLE) || HasFlag(CONTENT_AD_STICK);
	const bool gun = HasFlag(CONTENT_LIGHTGUN);
	for (int i = 0; i < s_axisCount; i++)
	{
		switch (s_axes[i].device)
		{
		case kAnalog: s_axisActive[i] = sticks; break;
		case kMouse: s_axisActive[i] = mouse; break;
		case kLightgun: s_axisActive[i] = gun; break;
		default: s_axisActive[i] = false; break;
		}
	}
}

} // namespace

/* ---- the guest ABI's driver ---------------------------------------------- */

// ---- per-game switches ----------------------------------------------------
//
// MAME declares a machine's dip switches in its input-port table: a name
// entry (mask, default value, label) followed by one entry per setting (the
// value, its label). The running machine copies that table; the value of a
// switch is the name entry's default_value, which every frame's input build
// reads. So a project's choice is applied by writing that field before the
// first frame, and no game code changes.

namespace {

struct DipSwitch
{
	std::string key;                     // "dip.<MAME's name>"
	std::string name;                    // MAME's name, as the driver prints it
	std::vector<std::string> labels;
	std::vector<uint16_t> values;
	int chosen;
};

std::vector<DipSwitch> s_dips;
std::string s_gameSettings = "[]";
std::string s_dipDescription;

std::string JsonQuoted(const std::string &s)
{
	std::string out = "\"";
	for (unsigned char ch : s)
	{
		if (ch == '"' || ch == '\\') { out += '\\'; out += char(ch); }
		else if (ch == '\n') out += "\\n";
		else if (ch < 0x20) { char u[8]; snprintf(u, sizeof u, "\\u%04x", ch); out += u; }
		else out += char(ch);
	}
	return out + "\"";
}

bool IsDipName(const InputPortTiny *in)
{
	return (in->type & ~IPF_MASK) == IPT_DIPSWITCH_NAME && in->name
		&& !(in->type & (IPF_UNUSED | IPF_CHEAT));
}

bool IsDipName(const InputPort *in)
{
	return (in->type & ~IPF_MASK) == IPT_DIPSWITCH_NAME && in->name
		&& !(in->type & (IPF_UNUSED | IPF_CHEAT));
}

void BuildGameSettings()
{
	s_gameSettings = "[";
	for (size_t i = 0; i < s_dips.size(); i++)
	{
		const DipSwitch &sw = s_dips[i];
		s_gameSettings += i ? "," : "";
		s_gameSettings += "{\"name\":" + JsonQuoted(sw.key) + ",\"display\":" + JsonQuoted(sw.name)
			+ ",\"type\":\"enum\",\"options\":[";
		for (size_t j = 0; j < sw.labels.size(); j++)
			s_gameSettings += (j ? "," : "") + JsonQuoted(sw.labels[j]);
		s_gameSettings += "],\"default\":" + JsonQuoted(sw.labels[sw.chosen])
			+ ",\"description\":" + JsonQuoted(std::string("game_setting.dip") + "\x1f" + sw.name) + "}";
	}
	s_gameSettings += "]";

	s_dipDescription.clear();
	for (const DipSwitch &sw : s_dips)
	{
		s_dipDescription += sw.key + "=" + sw.labels[sw.chosen] + "\t";
		for (size_t j = 0; j < sw.labels.size(); j++)
			s_dipDescription += (j ? "|" : "") + sw.labels[j];
		s_dipDescription += "\n";
	}
}

/* The game's dip switches from its driver table. Called before a machine
 * exists (the wizard) and again at Init, so the two answers are one. */
void BuildDips(const struct GameDriver *driver)
{
	s_dips.clear();
	if (!driver || !driver->input_ports) { BuildGameSettings(); return; }
	for (const InputPortTiny *in = driver->input_ports; (in->type & ~IPF_MASK) != IPT_END; in++)
	{
		if (!IsDipName(in)) continue;
		DipSwitch sw;
		sw.name = in->name;
		sw.key = "dip." + sw.name;
		/* two switches of one machine with one name would share a key; a
		 * machine has never done that, but a key must still be one */
		for (int n = 2; ; n++)
		{
			bool used = false;
			for (const DipSwitch &other : s_dips) used = used || other.key == sw.key;
			if (!used) break;
			sw.key = "dip." + sw.name + " #" + std::to_string(n);
		}
		const uint16_t current = uint16_t(in->default_value & in->mask);
		/* PORT_SERVICE puts its key in an extension entry between the name and
		 * its settings. The allocated input table folds that key into the
		 * input's sequence, but the driver's own table still has it, so the
		 * scan has to step over it or the switch looks empty and is dropped. */
		const InputPortTiny *setting = in + 1;
		if ((setting->type & ~IPF_MASK) == IPT_EXTENSION) setting++;
		for (; (setting->type & ~IPF_MASK) == IPT_DIPSWITCH_SETTING; setting++)
		{
			sw.labels.push_back(setting->name ? setting->name : "");
			sw.values.push_back(uint16_t(setting->default_value & in->mask));
		}
		if (sw.labels.empty()) continue;
		sw.chosen = 0;
		for (size_t i = 0; i < sw.values.size(); i++)
			if (sw.values[i] == current) { sw.chosen = int(i); break; }
		s_dips.push_back(sw);
	}
	BuildGameSettings();
}

/* The project's chosen values, written into the running machine before its
 * first frame. Returns false, with the reason, for a value the switch has
 * no setting for. */
bool ApplyDips()
{
	if (!Machine) return true;
	InputPort *in = Machine->input_ports;
	int index = 0;
	for (; in->type != IPT_END; in++)
	{
		if (!IsDipName(in)) continue;
		if (index >= int(s_dips.size())) break;
		const DipSwitch &sw = s_dips[index++];
		char value[512];
		if (wbx_setting_str(sw.key.c_str(), value, sizeof value) < 0) continue;
		int chosen = -1;
		for (size_t i = 0; i < sw.labels.size(); i++)
			if (sw.labels[i] == value) { chosen = int(i); break; }
		if (chosen < 0)
		{
			s_error = std::string("error.bad_setting") + "\x1f" + sw.key + "\x1f" + value;
			return false;
		}
		in->default_value = UINT16(sw.values[chosen] & in->mask);
	}
	return true;
}

} // namespace

// ---- save data -------------------------------------------------------------
//
// MAME's NVRAM is one blob per machine: its handler reads it at startup and
// writes it at shutdown. The fileio patch keeps it in memory; this turns that
// into Chimera's Save data slot (one file, <game>.nv) and back.

namespace {

std::vector<uint8_t> s_saveData;
std::string s_saveName;
bool s_saveValid;

void ImportSaveData()
{
	char entry[512];
	const int count = wbx_slot_count("savedata");
	for (int i = 0; i < count; i++)
	{
		if (wbx_slot_name("savedata", i, entry, sizeof entry) == nullptr) continue;
		FILE *f = fopen(entry, "rb");
		if (!f) continue;
		std::vector<uint8_t> bytes;
		uint8_t chunk[65536];
		size_t got;
		while ((got = fread(chunk, 1, sizeof chunk, f)) > 0)
			bytes.insert(bytes.end(), chunk, chunk + got);
		fclose(f);
		if (bytes.empty()) continue;
		mame_set_nvram(bytes.data(), unsigned(bytes.size()));
		const char *base = strrchr(entry, '/');
		s_saveName = base != nullptr ? base + 1 : entry;
		return;
	}
}

void BuildSaveData()
{
	s_saveValid = true;
	s_saveData.clear();
	if (!Machine || !Machine->drv || !Machine->drv->nvram_handler) return;
	mame_file *file = mame_fopen(Machine->gamedrv->name, 0, FILETYPE_NVRAM, 1);
	if (!file) return;
	(*Machine->drv->nvram_handler)(file, 1);
	mame_fclose(file);
	unsigned int length = 0;
	const unsigned char *data = mame_get_nvram(&length);
	if (data && length) s_saveData.assign(data, data + length);
}

} // namespace

extern "C" int m2k_input_read_flag;


int m2k_init(void)
{
	s_error.clear();
	if (s_inited) return 1;

	BuildPanel();
	SetOverrides();

	const std::string game = FindGame();
	if (game.empty())
	{
		s_error = "note.no_set";
		return 0;
	}

	/* the driver has to be known before a machine exists, so a misspelt name
	 * is refused here rather than by the emulator's own startup text */
	const struct GameDriver *driver = FindDriver(game);
	if (driver == nullptr)
	{
		s_error = "note.no_machine";
		return 0;
	}
	/* the game's own switches, from the driver table. The running machine's
	 * copy is written below, after the machine is built and before its first
	 * frame. */
	BuildDips(driver);
	s_saveName = std::string(driver->name) + ".nv";
	ImportSaveData();

	retro_set_environment(Env);
	retro_set_video_refresh(VideoRefresh);
	retro_set_audio_sample_batch(AudioBatch);
	retro_set_input_poll(InputPoll);
	retro_set_input_state(InputState);
	retro_init();

	struct retro_game_info info = {};
	info.path = game.c_str();
	info.data = nullptr;
	info.size = 0;
	info.meta = nullptr;

	/* no BIOS or parent set: the project's firmware files are mounted beside
	 * the game, and MAME's own content path is the folder they are in */
	if (!retro_load_game(&info))
	{
		/* MAME's own words: a file it could not find, a machine it could not
		 * build. An incomplete set is the common case and its full log runs to
		 * pages, which the error window cannot hold; the person gets one
		 * sentence, and the core log keeps the file names. */
		if (s_log.find("Required files are missing") != std::string::npos)
			s_error = "This rom set is incomplete: a file MAME 2003-Plus requires is missing.";
		else
			s_error = s_log.empty() ? std::string("error.load_failed") : s_log;
		return 0;
	}

	/* the project's dip switches, before anything runs */
	if (!ApplyDips())
	{
		retro_unload_game();
		return 0;
	}

	/* the panel the machine has is the one the core describes after the
	 * controller layouts are known (the last port makes it describe them) */
	const int players = options.content_flags[CONTENT_CTRL_COUNT];
	for (int p = 0; p < players && p < kMaxPlayers; p++)
		retro_set_controller_port_device(unsigned(p), RETRO_DEVICE_JOYPAD);
	retro_describe_controls();

	struct retro_system_av_info av = {};
	retro_get_system_av_info(&av);
	s_geometry = av.geometry;
	s_fps = av.timing.fps;
	s_sampleRate = av.timing.sample_rate;
	/* the machine has a picture before it has drawn one; the first frame
	 * replaces this with what the core hands over */
	s_videoW = vis_width ? vis_width : unsigned(av.geometry.base_width);
	s_videoH = vis_height ? vis_height : unsigned(av.geometry.base_height);

	ComputeActive();

	/* the picture and the sound are output only: invisible, taken now
	 * (during Init, never later), and in no savestate */
	if (!s_video) s_video = (uint32_t *)alloc_invisible(sizeof(uint32_t) * kMaxSide * kMaxSide);
	if (!s_audio) s_audio = (int16_t *)alloc_invisible(sizeof(int16_t) * 2 * kMaxSamples);

	s_inited = true;
	return 1;
}

const char *m2k_error(void) { return s_error.c_str(); }

const char *m2k_game_settings(void) { return s_gameSettings.c_str(); }
const char *m2k_describe_dips(void) { return s_dipDescription.c_str(); }

const char *m2k_suggest(void)
{
	static std::string note;
	const std::string game = FindGame();
	if (game.empty()) return "{\"values\":{},\"note\":\"note.no_set\"}";
	const struct GameDriver *d = FindDriver(game);
	if (!d) return "{\"values\":{},\"note\":\"note.no_machine\"}";
	note = "MAME 2003-Plus: ";
	note += d->description ? d->description : d->name;
	if (d->year) { note += " ("; note += d->year; note += ")"; }
	if (d->manufacturer) { note += ", "; note += d->manufacturer; }
	/* JSON-escape the few characters a description may carry */
	std::string escaped;
	for (size_t i = 0; i < note.size(); i++)
	{
		char c = note[i];
		if (c == '"' || c == '\\') { escaped += '\\'; escaped += c; }
		else if (c == '\n') escaped += "\\n";
		else if ((unsigned char)c < 0x20) escaped += ' ';
		else escaped += c;
	}
	BuildDips(d);
	static std::string answer;
	answer = "{\"values\":{},\"note\":\"" + escaped + "\",\"settings\":" + s_gameSettings + "}";
	return answer.c_str();
}

void m2k_frame(void)
{
	if (!s_inited) return;
	s_audioFrames = 0;
	s_polled = false;
	s_saveValid = false;
	m2k_input_read_flag = 0;
	retro_run();
}

int m2k_button_count(void) { return s_buttonCount; }
const char *m2k_button_name(int index)
{
	return index >= 0 && index < s_buttonCount ? s_buttonNames[index] : "";
}
const char *m2k_button_label(int index)
{
	return index >= 0 && index < s_buttonCount ? s_buttonLabel[index].c_str() : "";
}
int m2k_button_active(int index)
{
	return index >= 0 && index < s_buttonCount && s_buttonActive[index];
}
void m2k_set_button(int index, int state)
{
	if (index >= 0 && index < s_buttonCount) s_buttonState[index] = state ? 1 : 0;
}

int m2k_axis_count(void) { return s_axisCount; }
const char *m2k_axis_name(int index)
{
	return index >= 0 && index < s_axisCount ? s_axisNames[index] : "";
}
const char *m2k_axis_label(int index) { (void)index; return ""; }
int m2k_axis_active(int index)
{
	return index >= 0 && index < s_axisCount && s_axisActive[index];
}
void m2k_set_axis(int index, int32_t value)
{
	if (index >= 0 && index < s_axisCount) s_axisState[index] = value;
}

int m2k_input_was_read(void)
{
	const int read = m2k_input_read_flag;
	m2k_input_read_flag = 0;
	return read;
}

uint32_t *m2k_video(int *width, int *height)
{
	*width = int(s_videoW);
	*height = int(s_videoH);
	if (!s_video) s_video = (uint32_t *)alloc_invisible(sizeof(uint32_t) * kMaxSide * kMaxSide);
	return s_video;
}

int m2k_aspect_x(void) { return video_config.aspect_x > 0 ? video_config.aspect_x : 4; }
int m2k_aspect_y(void) { return video_config.aspect_y > 0 ? video_config.aspect_y : 3; }

int16_t *m2k_audio(int *frames)
{
	if (!s_audio) s_audio = (int16_t *)alloc_invisible(sizeof(int16_t) * 2 * kMaxSamples);
	*frames = s_audioFrames;
	return s_audio;
}

int m2k_refresh_millihertz(void)
{
	if (s_fps <= 0.0) return 60000;
	return int(s_fps * 1000.0 + 0.5);
}

int m2k_domain_count(void)
{
	if (!s_inited || !Machine) return 0;
	int n = 0;
	for (int i = 0; i < MAX_MEMORY_REGIONS; i++)
		if (Machine->memory_region[i].base && Machine->memory_region[i].length)
			n++;
	return n;
}

static int DomainIndex(int index)
{
	if (!Machine) return -1;
	int n = 0;
	for (int i = 0; i < MAX_MEMORY_REGIONS; i++)
	{
		if (!Machine->memory_region[i].base || !Machine->memory_region[i].length) continue;
		if (n == index) return i;
		n++;
	}
	return -1;
}

const char *m2k_domain_name(int index)
{
	static std::string name;
	const int i = DomainIndex(index);
	if (i < 0) return "";
	switch (Machine->memory_region[i].type)
	{
	case REGION_CPU1: return "maincpu";
	case REGION_CPU2: return "cpu2";
	case REGION_CPU3: return "cpu3";
	case REGION_CPU4: return "cpu4";
	case REGION_CPU5: return "cpu5";
	case REGION_CPU6: return "cpu6";
	case REGION_CPU7: return "cpu7";
	case REGION_CPU8: return "cpu8";
	case REGION_GFX1: return "gfx1";
	case REGION_GFX2: return "gfx2";
	case REGION_GFX3: return "gfx3";
	case REGION_GFX4: return "gfx4";
	case REGION_GFX5: return "gfx5";
	case REGION_GFX6: return "gfx6";
	case REGION_GFX7: return "gfx7";
	case REGION_GFX8: return "gfx8";
	case REGION_PROMS: return "proms";
	case REGION_SOUND1: return "sound1";
	case REGION_SOUND2: return "sound2";
	case REGION_SOUND3: return "sound3";
	case REGION_SOUND4: return "sound4";
	case REGION_SOUND5: return "sound5";
	case REGION_SOUND6: return "sound6";
	case REGION_SOUND7: return "sound7";
	case REGION_SOUND8: return "sound8";
	case REGION_USER1: return "user1";
	case REGION_USER2: return "user2";
	case REGION_USER3: return "user3";
	case REGION_USER4: return "user4";
	case REGION_USER5: return "user5";
	case REGION_USER6: return "user6";
	case REGION_USER7: return "user7";
	case REGION_USER8: return "user8";
	default:
		name = "region" + std::to_string(i);
		return name.c_str();
	}
}

uint8_t *m2k_domain_ptr(int index)
{
	const int i = DomainIndex(index);
	return i < 0 ? nullptr : Machine->memory_region[i].base;
}

int64_t m2k_domain_size(int index)
{
	const int i = DomainIndex(index);
	return i < 0 ? 0 : int64_t(Machine->memory_region[i].length);
}

int32_t m2k_save_count(void)
{
	if (!s_saveValid) BuildSaveData();
	return s_saveData.empty() ? 0 : 1;
}

const char *m2k_save_name(int32_t index)
{
	return index == 0 ? s_saveName.c_str() : "";
}

int64_t m2k_save_size(int32_t index)
{
	if (index != 0) return 0;
	if (!s_saveValid) BuildSaveData();
	return int64_t(s_saveData.size());
}

const uint8_t *m2k_save_data(int32_t index)
{
	if (index != 0) return nullptr;
	if (!s_saveValid) BuildSaveData();
	return s_saveData.data();
}

/* the patch in inptport.c sets this when the game reads one of its ports */
extern "C" int m2k_input_read_flag;
int m2k_input_read_flag = 0;
