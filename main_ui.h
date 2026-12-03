// Main-screen chrome that is not part of Adventure: the Games tab on the right edge and the Battle
// panel the Pokeball button opens. Pure geometry and hit tests (native tests in tests/main_ui_tests.cpp).
#pragma once
#include <stdint.h>
#include "nav_ui.h"

// Games tab: the Adventure tab (adventure_ui.h) mirrored onto the right edge, same opaque style. It opens
// the minigame picker, so it also hides while the pet sleeps.
static const UiRect GAMES_TAB = { 366, 94, 124, 92 };
#define GAMES_TAB_CX 406         // centre of the part right of the bezel curve
#define GAMES_ICON_CY 129
#define GAMES_DOT_X 422          // daily goal dot: top right of the gamepad, inside the round screen
#define GAMES_DOT_Y 117
#define GAMES_DOT_R 5
static const UiRect GAMES_TAB_HIT = { 358, 84, 108, 126 };
#define GAMES_TAB_HIT_CTA_H 88  // same cut as ADV_BADGE_HIT_CTA_H

inline bool gamesTabShown(bool overlayOpen, bool egg, bool ceremony, bool sleeping) {
  return !overlayOpen && !egg && !ceremony && !sleeping;
}

// Same CTA rule as advBadgeHit: the lower part is cut off while a call-to-action button is on screen.
inline bool gamesTabHit(int x, int y, bool ctaShown) {
  UiRect r = GAMES_TAB_HIT;
  if (ctaShown) r.h = GAMES_TAB_HIT_CTA_H;
  return uiRectHit(r, x, y);
}

// ---- Battle panel (the Pokeball button of the main screen): a card with WILD BATTLE, TRAIN and X ----
#define BPANEL_X 73
#define BPANEL_Y 116
#define BPANEL_W 320
#define BPANEL_H 242
#define BPANEL_BTN_X 103
#define BPANEL_BTN_W 260
#define BPANEL_BTN_H 54
#define BPANEL_WILD_Y 188
#define BPANEL_TRAIN_Y 250
#define BPANEL_CLOSE_X 190
#define BPANEL_CLOSE_Y 314
#define BPANEL_CLOSE_W 86
#define BPANEL_CLOSE_H 40
enum : int8_t { BPANEL_OUTSIDE = -1, BPANEL_WILD = 0, BPANEL_TRAIN = 1, BPANEL_CLOSE = 2, BPANEL_CARD = 3 };
// The card swallows every tap; only the three buttons (plus 4 px of slack) do something.
inline int battlePanelHit(int x, int y) {
  if (x < BPANEL_X || x >= BPANEL_X + BPANEL_W || y < BPANEL_Y || y >= BPANEL_Y + BPANEL_H) return BPANEL_OUTSIDE;
  if (x >= BPANEL_BTN_X && x < BPANEL_BTN_X + BPANEL_BTN_W) {
    if (y >= BPANEL_WILD_Y - 3 && y < BPANEL_WILD_Y + BPANEL_BTN_H + 3) return BPANEL_WILD;
    if (y >= BPANEL_TRAIN_Y - 3 && y < BPANEL_TRAIN_Y + BPANEL_BTN_H + 4) return BPANEL_TRAIN;
  }
  if (x >= BPANEL_CLOSE_X - 4 && x < BPANEL_CLOSE_X + BPANEL_CLOSE_W + 4 &&
      y >= BPANEL_CLOSE_Y - 4 && y < BPANEL_CLOSE_Y + BPANEL_CLOSE_H + 4) return BPANEL_CLOSE;
  return BPANEL_CARD;
}

