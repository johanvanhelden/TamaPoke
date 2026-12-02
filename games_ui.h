#pragma once
#include <stdint.h>
#include "i18n.h"
#include "settings_ui.h"

// Data of the paginated minigame picker. One row per game: adding a game is one
// row here, one icon function in the sketch (GAME_ICONS), the start/tap/render
// dispatch of its gameMode and its texts in i18n.cpp. Page count and dots derive
// from the table.

// Icon ids; the sketch keeps a drawing function per id (same order).
enum : uint8_t {
  GAMEICON_BALL = 0, GAMEICON_CATCH, GAMEICON_MEMO, GAMEICON_CLEAN, GAMEICON_TYPE,
  GAMEICON_LANES, GAMEICON_FISH, GAMEICON_TILT, GAMEICON_RHYTHM, GAMEICON_COUNT
};

// Value of the sketch's gameMode while a game runs.
enum : uint8_t {
  GAMEMODE_BALL = 0, GAMEMODE_CATCH, GAMEMODE_MEMO, GAMEMODE_CLEAN, GAMEMODE_TYPE,
  GAMEMODE_LANES, GAMEMODE_FISH, GAMEMODE_TILT, GAMEMODE_RHYTHM
};

struct GameInfo {
  uint8_t mode;      // GAMEMODE_*
  uint8_t icon;      // GAMEICON_*
  StrId title;
  StrId line1, line2;  // short explanation (max 24 characters per language)
  StrId reward;        // what it trains / rewards
};

static const GameInfo GAME_INFO[] = {
  { GAMEMODE_BALL, GAMEICON_BALL,  S_GAME_BALL,  S_GI_BALL_1,  S_GI_BALL_2,  S_GI_BALL_R },
  { GAMEMODE_CATCH, GAMEICON_CATCH, S_GAME_CATCH, S_GI_CATCH_1, S_GI_CATCH_2, S_GI_CATCH_R },
  { GAMEMODE_MEMO, GAMEICON_MEMO,  S_GAME_MEMO,  S_GI_MEMO_1,  S_GI_MEMO_2,  S_GI_MEMO_R },
  { GAMEMODE_CLEAN, GAMEICON_CLEAN, S_GAME_CLEAN, S_GI_CLEAN_1, S_GI_CLEAN_2, S_GI_CLEAN_R },
  { GAMEMODE_TYPE, GAMEICON_TYPE,  S_GAME_TYPE,  S_GI_TYPE_1,  S_GI_TYPE_2,  S_GI_TYPE_R },
  { GAMEMODE_LANES, GAMEICON_LANES, S_GAME_LANES, S_GI_LANES_1, S_GI_LANES_2, S_GI_LANES_R },
  { GAMEMODE_FISH, GAMEICON_FISH,  S_GAME_FISH,  S_GI_FISH_1,  S_GI_FISH_2,  S_GI_FISH_R },
  { GAMEMODE_TILT, GAMEICON_TILT,  S_GAME_TILT,  S_GI_TILT_1,  S_GI_TILT_2,  S_GI_TILT_R },
  { GAMEMODE_RHYTHM, GAMEICON_RHYTHM, S_GAME_RHYTHM, S_GI_RHYTHM_1, S_GI_RHYTHM_2, S_GI_RHYTHM_R },
};
#define GAME_COUNT ((uint8_t)(sizeof(GAME_INFO) / sizeof(GAME_INFO[0])))
