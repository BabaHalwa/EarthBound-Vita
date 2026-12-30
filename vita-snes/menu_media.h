// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include "quick_menu.h"
namespace media {
bool play_intro();
bool start_menu_audio();
bool menu_active();
void update_menu_audio(const quick::Settings&,bool,quick::Sound);
bool menu_fading();
void suspend_menu_audio();
void stop_menu_audio();
}
