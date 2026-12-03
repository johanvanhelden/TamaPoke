#include <iostream>

#include "adventure_ui.h"
#include "main_ui.h"

uint32_t gMockMillis = 0;
SerialMock Serial;

static int failures = 0;

#define EXPECT_TRUE(expr) do { \
  if (!(expr)) { \
    std::cerr << "FAIL: " << __FILE__ << ":" << __LINE__ << ": " << #expr << "\n"; \
    failures++; \
  } \
} while (0)

#define EXPECT_EQ(actual, expected) do { \
  auto a = (actual); \
  auto e = (expected); \
  if (!(a == e)) { \
    std::cerr << "FAIL: " << __FILE__ << ":" << __LINE__ << ": " << #actual \
              << " was " << +a << ", expected " << +e << "\n"; \
    failures++; \
  } \
} while (0)

static void testGamesTabMirrorsTheAdventureBadge() {
  const UiRect &g = GAMES_TAB, &t = ADV_BADGE_TAB;
  EXPECT_EQ(g.y, t.y);
  EXPECT_EQ(g.h, t.h);
  EXPECT_EQ(g.w, t.w);
  EXPECT_TRUE(g.x + g.w > 466 && g.x > 340);                                    // outer side off screen
  EXPECT_TRUE(advInsideCircle(g.x, g.y, 232) && advInsideCircle(g.x, g.y + g.h, 232));
  EXPECT_EQ(GAMES_TAB_HIT.y, ADV_BADGE_HIT.y);
  EXPECT_EQ(GAMES_TAB_HIT.h, ADV_BADGE_HIT.h);
  EXPECT_EQ(GAMES_TAB_HIT.x + GAMES_TAB_HIT.w, 466);
  EXPECT_TRUE(gamesTabHit(420, 140, false) && gamesTabHit(420, 140, true));
  EXPECT_TRUE(gamesTabHit(420, 195, false) && !gamesTabHit(420, 195, true));    // evolve/farewell row (y >= 172)
  EXPECT_TRUE(!gamesTabHit(300, 140, false));                                   // pet zone ends at x 356
  EXPECT_TRUE(GAMES_TAB_HIT.x >= 356);
  // gamepad (44 x 24) and the dot stay inside the round screen and the tab
  EXPECT_TRUE(advInsideCircle(GAMES_TAB_CX + 22, GAMES_ICON_CY - 12, 228));
  EXPECT_TRUE(advInsideCircle(GAMES_TAB_CX + 22, GAMES_ICON_CY + 12, 228));
  EXPECT_TRUE(advInsideCircle(GAMES_DOT_X, GAMES_DOT_Y, 228 - GAMES_DOT_R));
  EXPECT_TRUE(GAMES_DOT_Y - GAMES_DOT_R >= g.y + 2 + 8);
  EXPECT_TRUE(gamesTabShown(false, false, false, false));
  EXPECT_TRUE(!gamesTabShown(true, false, false, false));                       // a menu or dialog owns the screen
  EXPECT_TRUE(!gamesTabShown(false, true, false, false));                       // egg
  EXPECT_TRUE(!gamesTabShown(false, false, true, false));                       // ceremony
  EXPECT_TRUE(!gamesTabShown(false, false, false, true));                       // asleep
}

static void testBattlePanelButtonsAreSeparateAndRound() {
  const int wy = BPANEL_WILD_Y, ty = BPANEL_TRAIN_Y;
  EXPECT_TRUE(wy + BPANEL_BTN_H < ty);                                           // the two big buttons do not touch
  EXPECT_TRUE(ty + BPANEL_BTN_H < BPANEL_CLOSE_Y);
  EXPECT_TRUE(BPANEL_CLOSE_Y + BPANEL_CLOSE_H <= BPANEL_Y + BPANEL_H);           // X sits inside the card
  EXPECT_TRUE(wy > BPANEL_Y + 21 + 14 + 14 + 14);                                // title (size 3) and stats line (size 2) above
  EXPECT_TRUE(rectInsideCircle(BPANEL_X, BPANEL_Y, BPANEL_W, BPANEL_H, 228));
  EXPECT_TRUE(rectInsideCircle(BPANEL_BTN_X, wy, BPANEL_BTN_W, BPANEL_BTN_H, 228));
  EXPECT_TRUE(rectInsideCircle(BPANEL_BTN_X, ty, BPANEL_BTN_W, BPANEL_BTN_H, 228));
  EXPECT_TRUE(rectInsideCircle(BPANEL_CLOSE_X, BPANEL_CLOSE_Y, BPANEL_CLOSE_W, BPANEL_CLOSE_H, 228));
  EXPECT_TRUE(BPANEL_CLOSE_W >= 60 && BPANEL_CLOSE_H >= 36 && BPANEL_BTN_H >= 44);
  EXPECT_TRUE(battlePanelHit(233, wy + 20) == BPANEL_WILD);
  EXPECT_TRUE(battlePanelHit(233, ty + 20) == BPANEL_TRAIN);
  EXPECT_TRUE(battlePanelHit(233, BPANEL_CLOSE_Y + 20) == BPANEL_CLOSE);
  EXPECT_TRUE(battlePanelHit(233, wy + BPANEL_BTN_H + 4) == BPANEL_CARD);       // the gap between buttons does nothing
  EXPECT_TRUE(battlePanelHit(BPANEL_BTN_X - 5, wy + 20) == BPANEL_CARD);
  EXPECT_TRUE(battlePanelHit(233, 80) == BPANEL_OUTSIDE);
  EXPECT_TRUE(battlePanelHit(60, 400) == BPANEL_OUTSIDE);
}

int main() {
  testGamesTabMirrorsTheAdventureBadge();
  testBattlePanelButtonsAreSeparateAndRound();
  if (failures) {
    std::cerr << failures << " main ui test(s) failed\n";
    return 1;
  }
  std::cout << "main ui tests passed\n";
  return 0;
}
