#include <iostream>
#include <string.h>

#include "adventure_ui.h"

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

static Pet hatchedPet(int16_t dex) {
  Pet pet;
  pet.chooseStarter(dex);
  pet.eggTap();
  pet.eggTap();
  pet.eggTap();
  pet.energy = 100;
  return pet;
}

static void testPagesFollowTheTripState() {
  EXPECT_EQ(adventurePageCount(false), 5);
  EXPECT_EQ(adventurePageCount(true), 6);
  EXPECT_EQ(adventurePageAt(false, 0).kind, ADV_PAGE_DEST);
  EXPECT_EQ(adventurePageAt(false, 2).site, EXP_SITE_FOREST);
  EXPECT_EQ(adventurePageAt(false, 3).kind, ADV_PAGE_BAG);
  EXPECT_EQ(adventurePageAt(false, 4).kind, ADV_PAGE_JOURNAL);
  EXPECT_EQ(adventurePageAt(true, 3).kind, ADV_PAGE_TRIP);
  EXPECT_EQ(adventurePageAt(true, 4).kind, ADV_PAGE_BAG);
  EXPECT_EQ(adventurePageAt(true, 5).kind, ADV_PAGE_JOURNAL);
  EXPECT_EQ(adventurePageAt(true, 200).kind, ADV_PAGE_JOURNAL);  // clamped
  EXPECT_EQ(adventureTripPageIndex(false), ADV_PAGE_NONE);
}

static void testOpenPageAndRemap() {
  EXPECT_EQ(adventureOpenPage(ADV_PAGE_NONE, false), 0);
  EXPECT_EQ(adventureOpenPage(4, false), 4);   // remembers the last page
  EXPECT_EQ(adventureOpenPage(5, false), 0);   // that page no longer exists
  EXPECT_EQ(adventureOpenPage(1, true), 3);    // the TRIP page wins while away or ready
  EXPECT_EQ(adventureRemapPage(3, false, true), 4);  // BAG stays BAG when TRIP appears
  EXPECT_EQ(adventureRemapPage(4, false, true), 5);
  EXPECT_EQ(adventureRemapPage(1, false, true), 1);
  EXPECT_EQ(adventureRemapPage(3, true, false), 0);  // TRIP disappears: first destination
  EXPECT_EQ(adventureRemapPage(5, true, false), 4);  // JOURNAL stays JOURNAL
  EXPECT_EQ(adventureRemapPage(2, true, false), 2);
  EXPECT_EQ(adventureRemapPage(2, true, true), 2);
}

static void testTripVisibleWhileAwayOrReady() {
  Pet pet = hatchedPet(4);
  EXPECT_TRUE(!adventureTripVisible(pet, 1000));
  EXPECT_TRUE(pet.startExpedition(15, 1000, 99, 0));
  EXPECT_TRUE(adventureTripVisible(pet, 1100));  // away
  EXPECT_TRUE(adventureTripVisible(pet, 1900));  // ready
  EXPECT_TRUE(pet.claimExpedition(1900) != EXP_ITEM_NONE);
  EXPECT_TRUE(!adventureTripVisible(pet, 1900));
}

static void testDestinationsMatchTheRewardTables() {
  for (uint8_t d = 0; d < ADV_DEST_COUNT; d++) {
    const AdvDest &dest = ADV_DEST[d];
    uint8_t seen = 0;
    for (uint8_t roll = 0; roll < 4; roll++) {
      Pet pet = hatchedPet(4);
      EXPECT_TRUE(pet.startExpedition(15, 1000, 99, roll, (ExpeditionSite)dest.site));  // 99: no training luck
      seen |= (uint8_t)(1 << pet.expeditionRewardItem);
    }
    Pet lucky = hatchedPet(4);
    EXPECT_TRUE(lucky.startExpedition(15, 1000, 0, 0, (ExpeditionSite)dest.site));  // 0: training luck hits
    seen |= (uint8_t)(1 << lucky.expeditionRewardItem);
    uint8_t listed = 0;
    for (uint8_t i = 0; i < dest.findCount; i++) listed |= (uint8_t)(1 << dest.finds[i]);
    EXPECT_EQ(seen, listed);
  }
  EXPECT_EQ(adventureDest(EXP_SITE_VOLCANO).biome, ADV_BIOME_VOLCANO);
  EXPECT_EQ(adventureDest(EXP_SITE_COAST).biome, ADV_BIOME_COAST);
  EXPECT_EQ(adventureDest(EXP_SITE_FOREST).biome, ADV_BIOME_FOREST);
  EXPECT_EQ(adventureDest(EXP_SITE_NONE).site, EXP_SITE_COAST);  // unknown id falls back
}

static void testChipsAndGoReasons() {
  Pet pet = hatchedPet(4);
  EXPECT_EQ(adventureChipMask(pet, 1000), 7);
  EXPECT_EQ(adventureGoReason(pet, 60, 1000), ADV_GO_OK);

  pet.energy = 25;  // 15 and 30 min fit (12, 20), 60 min needs 32
  EXPECT_EQ(adventureChipMask(pet, 1000), 3);
  EXPECT_EQ(adventureGoReason(pet, 60, 1000), ADV_GO_NEED_ENERGY);
  EXPECT_EQ(adventureChipPick(2, 3), 1);  // selected chip no longer affordable: the longest that is
  EXPECT_EQ(adventureChipPick(0, 3), 0);  // an affordable selection stays
  EXPECT_EQ(adventureChipPick(1, 0), 1);  // nothing affordable: unchanged

  pet.energy = 100;
  pet.sleeping = true;
  EXPECT_EQ(adventureChipMask(pet, 1000), 0);
  EXPECT_EQ(adventureGoReason(pet, 15, 1000), ADV_GO_SLEEPING);
  pet.sleeping = false;

  for (uint8_t i = 0; i < EXP_ITEM_COUNT; i++) pet.itemCounts[i] = EXP_ITEM_MAX;
  EXPECT_EQ(adventureChipMask(pet, 1000), 0);
  EXPECT_EQ(adventureGoReason(pet, 15, 1000), ADV_GO_BAG_FULL);
  for (uint8_t i = 0; i < EXP_ITEM_COUNT; i++) pet.itemCounts[i] = 0;

  EXPECT_TRUE(pet.startExpedition(15, 1000, 99, 0));
  EXPECT_EQ(adventureChipMask(pet, 1100), 0);
  EXPECT_EQ(adventureGoReason(pet, 15, 1100), ADV_GO_AWAY);
  EXPECT_EQ(adventureGoReason(pet, 15, 1900), ADV_GO_READY);

  Pet egg;
  EXPECT_EQ(adventureGoReason(egg, 15, 1000), ADV_GO_BLOCKED);
}

static void testBadgeState() {
  Pet egg;
  EXPECT_EQ(adventureBadgeState(egg, 1000, false), ADV_BADGE_HIDDEN);

  Pet pet = hatchedPet(4);
  EXPECT_EQ(adventureBadgeState(pet, 1000, false), ADV_BADGE_IDLE);
  EXPECT_EQ(adventureBadgeState(pet, 1000, true), ADV_BADGE_HIDDEN);  // a dialog is up
  pet.ceremony = CER_FAREWELL;
  EXPECT_EQ(adventureBadgeState(pet, 1000, false), ADV_BADGE_HIDDEN);
  pet.ceremony = CER_NONE;
  EXPECT_TRUE(pet.startExpedition(30, 1000, 99, 0));
  EXPECT_EQ(adventureBadgeState(pet, 1100, false), ADV_BADGE_AWAY);
  EXPECT_EQ(adventureBadgeState(pet, 2800, false), ADV_BADGE_READY);
  EXPECT_EQ(adventureBadgeState(pet, 2800, true), ADV_BADGE_HIDDEN);
  pet.sleeping = true;  // the badge stays visible while the pet sleeps
  EXPECT_EQ(adventureBadgeState(pet, 1100, false), ADV_BADGE_AWAY);
}

static void testTimeLeftText() {
  char b[12];
  adventureTimeLeftText(b, sizeof(b), 754);
  EXPECT_TRUE(!strcmp(b, "12:34"));
  adventureTimeLeftText(b, sizeof(b), 0);
  EXPECT_TRUE(!strcmp(b, "00:00"));
  adventureTimeLeftText(b, sizeof(b), 1199);
  EXPECT_TRUE(!strcmp(b, "19:59"));
  adventureTimeLeftText(b, sizeof(b), 1200);
  EXPECT_TRUE(!strcmp(b, "20m"));
  adventureTimeLeftText(b, sizeof(b), 2641);
  EXPECT_TRUE(!strcmp(b, "45m"));  // rounded up
  adventureTimeLeftText(b, sizeof(b), 3600);
  EXPECT_TRUE(!strcmp(b, "60m"));
}

static void testProgress() {
  Pet pet = hatchedPet(4);
  EXPECT_EQ(adventureProgressPermille(pet, 1000), 0);
  EXPECT_TRUE(pet.startExpedition(15, 1000, 99, 0));  // ends at 1900
  EXPECT_EQ(adventureProgressPermille(pet, 1000), 0);
  EXPECT_EQ(adventureProgressPermille(pet, 1450), 500);
  EXPECT_EQ(adventureProgressPermille(pet, 1900), 1000);
  EXPECT_EQ(adventureProgressPermille(pet, 5000), 1000);
  EXPECT_EQ(adventureProgressPermille(pet, 500), 0);  // clock before the start
  EXPECT_EQ(adventureSecondsLeft(pet, 1450), 450u);
  EXPECT_EQ(adventureSecondsLeft(pet, 2000), 0u);
}

static void testBounceStaysSmall() {
  uint8_t peak = 0;
  for (uint32_t t = 0; t < 3200; t += 20) {
    uint8_t b = adventureBounce(t);
    if (b > peak) peak = b;
  }
  EXPECT_EQ(peak, 3);
  EXPECT_EQ(adventureBounce(1000), 0);  // at rest between hops
}

static bool rectInside(const UiRect &r, int radius) {
  return advInsideCircle(r.x, r.y, radius) && advInsideCircle(r.x + r.w, r.y, radius) &&
         advInsideCircle(r.x, r.y + r.h, radius) && advInsideCircle(r.x + r.w, r.y + r.h, radius);
}

static bool overlap(const UiRect &a, const UiRect &b) {
  return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
}

static bool pageRowsValid(const UiRect *rows, int n) {
  for (int i = 0; i < n; i++) {
    if (!rectInside(rows[i], 228)) return false;
    if (rows[i].y + rows[i].h > ADV_DOTS_Y - 6) return false;  // clear of the pager dots
    for (int j = i + 1; j < n; j++)
      if (overlap(rows[i], rows[j])) return false;
  }
  return true;
}

static void testPageLayoutsFitTheRoundPanel() {
  EXPECT_TRUE(pageRowsValid(ADV_RECTS_DEST, ADV_D_COUNT));
  EXPECT_TRUE(pageRowsValid(ADV_RECTS_TRIP, ADV_T_COUNT));
  EXPECT_TRUE(pageRowsValid(ADV_RECTS_BAG, ADV_B_COUNT));
  EXPECT_TRUE(pageRowsValid(ADV_RECTS_JOURNAL, ADV_J_COUNT));
  EXPECT_TRUE(rectInside(ADV_NAV_PREV, 233));
  EXPECT_TRUE(rectInside(ADV_NAV_CLOSE, 233));
  EXPECT_TRUE(rectInside(ADV_NAV_NEXT, 233));
}

static void testTouchTargetsAreLargeEnough() {
  for (uint8_t i = ADV_D_CHIP0; i <= ADV_D_GO; i++) {
    EXPECT_TRUE(ADV_RECTS_DEST[i].w >= 44 && ADV_RECTS_DEST[i].h >= 44);
  }
  EXPECT_TRUE(ADV_RECTS_TRIP[ADV_T_CLAIM].w >= 44 && ADV_RECTS_TRIP[ADV_T_CLAIM].h >= 44);
  for (uint8_t i = ADV_B_TILE0; i <= ADV_B_TILE3; i++) {
    EXPECT_TRUE(ADV_RECTS_BAG[i].w >= 44 && ADV_RECTS_BAG[i].h >= 44);
  }
  EXPECT_TRUE(ADV_NAV_PREV.h >= 44 && ADV_NAV_CLOSE.h >= 44 && ADV_NAV_NEXT.h >= 44);
}

static void testBadgeSitsClearOfTheOtherMainScreenElements() {
  const UiRect &t = ADV_BADGE_TAB;
  // untilted tab: the outer side is off screen (the bezel hides it), the inner side is on screen
  EXPECT_TRUE(t.x < 0 && t.x + t.w > 60 && t.x + t.w <= 110);
  EXPECT_TRUE(advInsideCircle(t.x + t.w, t.y, 232) && advInsideCircle(t.x + t.w, t.y + t.h, 232));
  // content (widest ring/text/chest block) keeps the margin to the border and stays inside the round screen
  const int cx = ADV_BADGE_CX, right = t.x + t.w - 2 - ADV_BADGE_MARGIN, bottom = t.y + t.h - 2 - ADV_BADGE_MARGIN;
  const int textW = 5 * 12 - 2;  // "14:58" at size 2, the widest text
  EXPECT_TRUE(cx + textW / 2 <= right && cx + 21 <= right);  // text and the 42 px wide chest
  EXPECT_TRUE(ADV_BADGE_TEXT_TOP + 14 <= bottom);
  EXPECT_TRUE(ADV_BADGE_ICON_CY - 19 >= t.y + 2 + ADV_BADGE_MARGIN);  // ring
  EXPECT_TRUE(ADV_BADGE_CHEST_Y + 36 <= ADV_BADGE_TEXT_TOP && ADV_BADGE_CHEST_Y + 3 >= t.y + 2 + ADV_BADGE_MARGIN);
  EXPECT_TRUE(advInsideCircle(cx - textW / 2, ADV_BADGE_TEXT_TOP + 14, 228));
  EXPECT_TRUE(advInsideCircle(cx - 19, ADV_BADGE_ICON_CY - 14, 228));
  EXPECT_EQ(advBadgeTextSize(5), 2);   // 12:34
  EXPECT_EQ(advBadgeTextSize(9), 1);   // ADVENTURE
  EXPECT_EQ(advBadgeTextSize(6), 1);   // READY!
  // clearances
  const UiRect battery = { 219, 12, 30, 12 };
  const UiRect nameRow = { 0, 52, 466, 21 };  // drawHeader name (text size 3)
  EXPECT_TRUE(t.y > nameRow.y + nameRow.h);
  EXPECT_TRUE(t.y > battery.y + battery.h);
  const UiRect leftChevron = { 6, 190, 12, 20 };  // Pokedex hint at the left edge
  EXPECT_TRUE(t.y + t.h < leftChevron.y);
  EXPECT_TRUE(t.y + t.h < 240);  // poop row starts at y 244
  // touch target: large, on the screen, clear of the pet zone (x > 110) and of the CTA buttons
  EXPECT_TRUE(ADV_BADGE_HIT.w >= 90 && ADV_BADGE_HIT.h >= 90 && ADV_BADGE_HIT_CTA_H >= 80);
  EXPECT_TRUE(ADV_BADGE_HIT.x >= 0 && ADV_BADGE_HIT.x + ADV_BADGE_HIT.w <= 110);
  EXPECT_TRUE(advBadgeHit(60, 140, false) && advBadgeHit(60, 140, true));
  EXPECT_TRUE(advBadgeHit(60, 195, false) && !advBadgeHit(60, 195, true));  // evolve/farewell row (y >= 172)
  EXPECT_TRUE(advBadgeHit(60, 100, true));
  EXPECT_TRUE(ADV_BADGE_HIT.y + ADV_BADGE_HIT_CTA_H <= 172);
  EXPECT_TRUE(!advBadgeHit(150, 140, false));
  EXPECT_TRUE(ADV_BADGE_HIT.y <= t.y && ADV_BADGE_HIT.y + ADV_BADGE_HIT.h >= t.y + t.h);
}

static void testSceneFollowsTheDestinationUntilClaimed() {
  Pet pet = hatchedPet(4);  // home biome is whatever the caller passes
  EXPECT_EQ(adventureSceneBiome(pet, 3), 3);
  EXPECT_TRUE(pet.startExpedition(15, 1000, 99, 0, EXP_SITE_COAST));
  EXPECT_EQ(adventureSceneBiome(pet, 3), ADV_BIOME_COAST);   // away
  EXPECT_EQ(adventureSceneBiome(pet, 3), ADV_BIOME_COAST);   // and ready: the scenery stays until the claim
  EXPECT_TRUE(pet.claimExpedition(1900) != EXP_ITEM_NONE);
  EXPECT_EQ(adventureSceneBiome(pet, 3), 3);                 // home biome is back
  Pet egg;
  EXPECT_EQ(adventureSceneBiome(egg, 0), 0);
}

static void testAwayOnlyWhileTheTimerRuns() {
  Pet pet = hatchedPet(4);
  EXPECT_TRUE(!adventureAway(pet, 1000));
  EXPECT_TRUE(pet.startExpedition(15, 1000, 99, 0));
  EXPECT_TRUE(adventureAway(pet, 1500));
  EXPECT_TRUE(!adventureAway(pet, 1900));  // back: no longer busy
}

static void testExploreEmotesStayInRange() {
  for (uint32_t r = 0; r < 12; r++) {
    uint8_t k = adventureEmoteKind(r);
    EXPECT_TRUE(k >= EMOTE_QUESTION && k <= EMOTE_SPARKLE);
    EXPECT_TRUE(k > VOICE_SAD);  // never collides with a mood emote
  }
  EXPECT_EQ(adventureEmoteKind(0), EMOTE_QUESTION);
  EXPECT_EQ(adventureEmoteKind(1), EMOTE_EXCLAIM);
  EXPECT_EQ(adventureEmoteKind(2), EMOTE_SPARKLE);
  EXPECT_TRUE(adventureEmoteDelayMs(0) == 5000u && adventureEmoteDelayMs(5999) == 10999u);
  EXPECT_TRUE(adventureEmoteDelayMs(123456) >= 5000u && adventureEmoteDelayMs(123456) <= 10999u);
}

static void testPickupFloatsOnceNearTheEnd() {
  Pet pet = hatchedPet(4);
  EXPECT_TRUE(!adventurePickupDue(pet, 1000));  // no trip
  EXPECT_TRUE(pet.startExpedition(15, 1000, 99, 0));  // ends at 1900
  EXPECT_TRUE(!adventurePickupDue(pet, 1500));
  EXPECT_TRUE(!adventurePickupDue(pet, 1854));        // 46 s left
  EXPECT_TRUE(adventurePickupDue(pet, 1855));         // 45 s left
  EXPECT_TRUE(adventurePickupDue(pet, 1899));
  EXPECT_TRUE(!adventurePickupDue(pet, 1900));        // ready: the chest takes over
  EXPECT_EQ(adventurePickupRise(0), 0);
  EXPECT_TRUE(adventurePickupRise(900) > ADV_PICKUP_RISE_PX / 2);  // easing out: fast start
  EXPECT_EQ(adventurePickupRise(ADV_PICKUP_MS), ADV_PICKUP_RISE_PX);
  EXPECT_EQ(adventurePickupRise(100000), ADV_PICKUP_RISE_PX);
  EXPECT_TRUE(adventurePickupRise(600) <= adventurePickupRise(1200));
}

static void testClaimRecordsWhatTheExtrasBecame() {
  // walk bonus earned and room in the bag: one more item of the bonus kind
  Pet pet = hatchedPet(4);
  EXPECT_TRUE(pet.startExpedition(15, 1000, 99, 2, EXP_SITE_COAST));  // reward: care kit, bonus kind: tonic
  pet.expeditionSteps = Pet::expeditionStepGoal(15);
  EXPECT_TRUE(pet.claimExpedition(1900) == EXP_ITEM_CARE);
  EXPECT_EQ(pet.lastClaimBonus, EXP_GAIN_ITEM);
  EXPECT_EQ(pet.lastClaimLucky, EXP_GAIN_NONE);
  EXPECT_EQ(pet.itemCounts[EXP_ITEM_ENERGY], 1);

  // the bonus kind is already at the cap: it turns into energy
  Pet full = hatchedPet(4);
  EXPECT_TRUE(full.startExpedition(15, 1000, 99, 2, EXP_SITE_COAST));
  full.expeditionSteps = Pet::expeditionStepGoal(15);
  full.itemCounts[EXP_ITEM_ENERGY] = EXP_ITEM_MAX;
  full.energy = 50;
  EXPECT_TRUE(full.claimExpedition(1900) != EXP_ITEM_NONE);
  EXPECT_EQ(full.lastClaimBonus, EXP_GAIN_ENERGY);
  EXPECT_EQ(full.energy, 50 + ADV_BONUS_ENERGY_GAIN);

  // the reward and the bonus are the same kind: the extra one is still counted
  Pet same = hatchedPet(4);
  EXPECT_TRUE(same.startExpedition(15, 1000, 99, 0, EXP_SITE_COAST));  // reward: tonic, bonus kind: tonic
  same.expeditionSteps = Pet::expeditionStepGoal(15);
  EXPECT_TRUE(same.claimExpedition(1900) == EXP_ITEM_ENERGY);
  EXPECT_EQ(same.itemCounts[EXP_ITEM_ENERGY], 2);
  EXPECT_EQ(same.lastClaimBonus, EXP_GAIN_ITEM);

  Pet none = hatchedPet(4);
  EXPECT_TRUE(none.startExpedition(15, 1000, 99, 2, EXP_SITE_COAST));
  EXPECT_TRUE(none.claimExpedition(1900) != EXP_ITEM_NONE);
  EXPECT_EQ(none.lastClaimBonus, EXP_GAIN_NONE);
}

static void testRevealEntries() {
  AdvRevealEntry e[ADV_REVEAL_MAX];
  EXPECT_EQ(adventureRevealEntries(EXP_ITEM_CARE, EXP_GAIN_NONE, EXP_ITEM_NONE, EXP_GAIN_NONE, EXP_ITEM_NONE, e), 1);
  EXPECT_EQ(e[0].item, EXP_ITEM_CARE);
  EXPECT_EQ(e[0].source, ADV_SRC_MAIN);
  EXPECT_EQ(adventureRevealEntries(EXP_ITEM_CARE, EXP_GAIN_NONE, EXP_ITEM_NONE, EXP_GAIN_ITEM, EXP_ITEM_TRAIN, e), 2);
  EXPECT_TRUE(e[1].source == ADV_SRC_WALK && e[1].kind == EXP_GAIN_ITEM && e[1].item == EXP_ITEM_TRAIN);
  EXPECT_EQ(adventureRevealEntries(EXP_ITEM_CARE, EXP_GAIN_NONE, EXP_ITEM_NONE, EXP_GAIN_ENERGY, EXP_ITEM_TRAIN, e), 2);
  EXPECT_TRUE(e[1].source == ADV_SRC_WALK && e[1].kind == EXP_GAIN_ENERGY && e[1].item == EXP_ITEM_ENERGY);
  // all three openings: main, lucky, walk bonus, in that order
  EXPECT_EQ(adventureRevealEntries(EXP_ITEM_CARE, EXP_GAIN_ITEM, EXP_ITEM_SNACK, EXP_GAIN_ENERGY, EXP_ITEM_TRAIN, e), 3);
  EXPECT_TRUE(e[1].source == ADV_SRC_LUCKY && e[1].item == EXP_ITEM_SNACK);
  EXPECT_TRUE(e[2].source == ADV_SRC_WALK && e[2].kind == EXP_GAIN_ENERGY);
  EXPECT_EQ(adventureRevealEntries(EXP_ITEM_CARE, EXP_GAIN_ENERGY, EXP_ITEM_SNACK, EXP_GAIN_NONE, EXP_ITEM_NONE, e), 2);
  EXPECT_TRUE(e[1].source == ADV_SRC_LUCKY && e[1].kind == EXP_GAIN_ENERGY);
}

static void testRevealTimeline() {
  EXPECT_EQ(adventureRevealStage(0), ADV_REVEAL_CLOSED);
  EXPECT_EQ(adventureRevealStage(349), ADV_REVEAL_CLOSED);
  EXPECT_EQ(adventureRevealStage(350), ADV_REVEAL_OPENING);
  EXPECT_EQ(adventureRevealStage(ADV_REVEAL_OPEN_MS), ADV_REVEAL_POP);
  EXPECT_EQ(adventureRevealStage(1500), ADV_REVEAL_SETTLED);
  EXPECT_EQ(adventureRevealLid(0), 0);
  EXPECT_EQ(adventureRevealLid(350), 0);  // closed until the lid starts to move
  EXPECT_TRUE(adventureRevealLid(499) >= ADV_REVEAL_CRACK_DEG - 1 && adventureRevealLid(499) < ADV_REVEAL_CRACK_DEG);
  EXPECT_EQ(adventureRevealLid(ADV_REVEAL_HALF_MS), ADV_REVEAL_HALF_DEG);
  EXPECT_EQ(adventureRevealLid(ADV_REVEAL_OPEN_MS), ADV_REVEAL_UPRIGHT_DEG);  // upright when the item starts to pop
  EXPECT_EQ(adventureRevealLid(ADV_REVEAL_SWING_MS), ADV_REVEAL_LID_PEAK_DEG);
  EXPECT_EQ(adventureRevealLid(950), ADV_REVEAL_LID_REST_DEG);
  EXPECT_EQ(adventureRevealLid(5000), ADV_REVEAL_LID_REST_DEG);
  bool smooth = true;
  for (uint32_t t = 10; t <= 1200; t += 10) {
    int d = (int)adventureRevealLid(t) - (int)adventureRevealLid(t - 10);
    if (t <= ADV_REVEAL_SWING_MS ? d < 0 : d > 0) smooth = false;  // opens monotonically, then settles back
    if (d > 8 || d < -8) smooth = false;                         // no jump between frames
  }
  EXPECT_TRUE(smooth);
  EXPECT_EQ(adventureRevealPop(ADV_REVEAL_OPEN_MS - 1), 0);  // nothing pops before the lid has swung open
  EXPECT_TRUE(adventureRevealPop(ADV_REVEAL_OPEN_MS) == 0 && adventureRevealPop(ADV_REVEAL_OPEN_MS + 50) > 0);
  EXPECT_EQ(adventureRevealPop(ADV_REVEAL_OPEN_MS + 400), 1150);  // overshoot
  EXPECT_EQ(adventureRevealPop(ADV_REVEAL_OPEN_MS + 800), 1000);
  EXPECT_EQ(adventureRevealPop(9000), 1000);
  EXPECT_TRUE(!adventureRevealSkippable(100) && adventureRevealSkippable(150));
  EXPECT_TRUE(!adventureRevealDone(2199) && adventureRevealDone(2200));
  EXPECT_TRUE(ADV_REVEAL_POP_MS <= 1500);  // the animation itself stays near 1.5 s
}

static void testRevealLayoutFitsTheRoundPanel() {
  const UiRect *R = ADV_RECTS_REVEAL;
  for (int i = 0; i < ADV_R_COUNT; i++) {
    EXPECT_TRUE(rectInside(R[i], 228));
    for (int j = i + 1; j < ADV_R_COUNT; j++) EXPECT_TRUE(!overlap(R[i], R[j]));
  }
  EXPECT_EQ(R[ADV_R_CHEST].w, 14 * ADV_REVEAL_CHEST_SCALE);
  EXPECT_EQ(R[ADV_R_CHEST].h, 12 * ADV_REVEAL_CHEST_SCALE);
  EXPECT_TRUE(R[ADV_R_TITLE].w - 12 >= 17 * 12);  // "WALK BONUS EARNED" fits at text size 2
}

static void testFitSize() {
  EXPECT_EQ(advFitSize(11, 148), 2);
  EXPECT_EQ(advFitSize(13, 148), 1);
}

// ---- Adventure story, luck and saves (adventure.h) ----

static AdvContext storyContext(uint8_t site, uint8_t minutes, uint8_t lucky = EXP_ITEM_NONE, uint16_t petDex = 4,
                               uint8_t startHour = 10, uint8_t pers = PERS_BALANCED) {
  AdvContext c = { site, minutes, startHour, pers, false, lucky, petDex };
  return c;
}

static uint8_t storyKindCount(const AdvStory &st, uint8_t kind) {
  uint8_t n = 0;
  for (uint8_t i = 0; i < st.count; i++)
    if (st.ev[i].kind == kind) n++;
  return n;
}

// Invariants of one generated story; true when all hold.
static bool storyIsSound(const AdvStory &st, const AdvContext &c, uint32_t seed) {
  uint8_t mins = c.minutes;
  if (st.count != (mins == 15 ? 3 : mins == 30 ? 4 : 5)) return false;
  if (st.ev[0].kind != ADV_EV_START || st.ev[0].sec != 0) return false;
  if (st.ev[1].sec < 60 || st.ev[1].sec > 120) return false;             // the first moment comes a minute or two in
  for (uint8_t i = 0; i < st.count; i++) {
    if (i && st.ev[i].sec <= st.ev[i - 1].sec) return false;           // strictly increasing
    if (st.ev[i].sec >= mins * 60 - 59) return false;                    // the last one is a minute before the end
    for (uint8_t j = 0; j < i; j++)
      if ((st.ev[i].text == st.ev[j].text && st.ev[i].slot == st.ev[j].slot) ||
          (st.ev[i].opener && st.ev[i].opener == st.ev[j].opener) || (st.ev[i].tail && st.ev[i].tail == st.ev[j].tail))
        return false;  // no repeated line, opener or tail
    if (st.ev[i].text >= STR_COUNT) return false;
  }
  if ((storyKindCount(st, ADV_EV_LUCKY) == 1) != (c.luckyItem < EXP_ITEM_COUNT)) return false;
  uint8_t setups = storyKindCount(st, ADV_EV_ARC_SETUP), payoffs = storyKindCount(st, ADV_EV_ARC_PAYOFF);
  if (setups != payoffs || setups > 1 || (mins == 15 && setups)) return false;
  if (setups) {
    uint8_t a = 0, b = 0;
    for (uint8_t i = 0; i < st.count; i++) {
      if (st.ev[i].kind == ADV_EV_ARC_SETUP) a = i;
      if (st.ev[i].kind == ADV_EV_ARC_PAYOFF) b = i;
    }
    if (b <= a || st.ev[b].text != st.ev[a].text + 1) return false;      // the payoff follows its own setup
  }
  for (uint8_t i = 0; i < ADV_ROUTE_POINTS; i++)
    if (st.wayY[i] > ADV_ROUTE_SPAN) return false;
  for (uint8_t i = 0; i < st.count; i++) {
    const AdvEvent &e = st.ev[i];
    if (e.kind == ADV_EV_SIGHT && (e.slot == c.petDex || adventureEventEmote(e.kind) != EMOTE_EXCLAIM)) return false;
    if (e.kind == ADV_EV_RARE && e.slot == c.petDex) return false;
  }
  (void)seed;
  return true;
}

static bool allStoriesAreSound(uint8_t site, uint8_t minutes, uint8_t lucky, uint16_t petDex, uint32_t seeds) {
  AdvContext c = storyContext(site, minutes, lucky, petDex);
  for (uint32_t seed = 1; seed <= seeds; seed++) {
    AdvStory st;
    adventureStory(seed * 2654435761UL, c, &st);
    if (!storyIsSound(st, c, seed)) return false;
  }
  return true;
}

static void testStoriesAreSoundForEverySiteAndLength() {
  for (uint8_t site = 0; site < EXPEDITION_SITE_COUNT; site++)
    for (uint8_t mi = 0; mi < 3; mi++)
      for (uint8_t lucky : { (uint8_t)EXP_ITEM_NONE, (uint8_t)EXP_ITEM_CARE }) {
        EXPECT_TRUE(allStoriesAreSound(site, ADV_CHIP_MINUTES[mi], lucky, 278, 1500));
      }
}

static void testSameSeedTellsTheSameStory() {
  AdvContext c = storyContext(EXP_SITE_FOREST, 60, EXP_ITEM_SNACK);
  AdvStory a, b, other;
  adventureStory(424242, c, &a);
  adventureStory(424242, c, &b);
  adventureStory(424243, c, &other);
  EXPECT_TRUE(memcmp(&a, &b, sizeof(a)) == 0);
  EXPECT_TRUE(memcmp(&a, &other, sizeof(a)) != 0);
  char t1[160], t2[160];
  adventureEventText(a.ev[1], t1, sizeof(t1));
  adventureEventText(b.ev[1], t2, sizeof(t2));
  EXPECT_TRUE(strcmp(t1, t2) == 0 && t1[0] != 0);
}

// Trips with the same inputs bring home the same haul.
static void testSameInputsGiveTheSameHaul() {
  Pet one = hatchedPet(7), two = hatchedPet(7);
  EXPECT_TRUE(one.startExpedition(30, 3600 * 12, 40, 1, EXP_SITE_COAST, 99, 777, 0, 1));
  EXPECT_TRUE(two.startExpedition(30, 3600 * 12, 40, 1, EXP_SITE_COAST, 99, 777, 0, 1));
  EXPECT_EQ(one.expeditionRewardItem, two.expeditionRewardItem);
  EXPECT_EQ(one.expeditionLuckyItem, two.expeditionLuckyItem);
  EXPECT_TRUE(one.expeditionLuckyItem < EXP_ITEM_COUNT);
  EXPECT_TRUE(one.expeditionFit == two.expeditionFit && one.expeditionSeed == 777);
}

static void testRareMomentIsAboutOneTripInFifteen() {
  uint32_t rare = 0, trips = 6000;
  AdvContext c = storyContext(EXP_SITE_VOLCANO, 30);
  for (uint32_t seed = 1; seed <= trips; seed++) {
    AdvStory st;
    adventureStory(seed * 2654435761UL, c, &st);
    rare += storyKindCount(st, ADV_EV_RARE);
  }
  EXPECT_TRUE(rare > trips / 25 && rare < trips / 10);
}

// A rare moment is a legend or a resident of the site and never gives a reward kind of event.
static bool rareMomentsAreFlavour() {
  for (uint8_t site = 0; site < EXPEDITION_SITE_COUNT; site++) {
    AdvContext c = storyContext(site, 60);
    for (uint32_t seed = 1; seed <= 3000; seed++) {
      AdvStory st;
      adventureStory(seed * 2246822519UL, c, &st);
      for (uint8_t i = 0; i < st.count; i++) {
        if (st.ev[i].kind != ADV_EV_RARE) continue;
        bool legend = DEX_TBL[st.ev[i].slot].rarity == R_LEGENDARIO;
        bool shiny = st.ev[i].text == ADV_G_RARE_SHINY;
        if (st.ev[i].slotKind != ADV_SLOT_MON || (!legend && !shiny) || (legend && st.ev[i].text != ADV_G_RARE_LEG)) return false;
      }
    }
  }
  return true;
}

static void testRareMomentsAreFlavour() { EXPECT_TRUE(rareMomentsAreFlavour()); }

// All three arcs of every site turn up, and every site has all four kinds of lines it should.
static void testEveryArcAndSightingAppears() {
  for (uint8_t site = 0; site < EXPEDITION_SITE_COUNT; site++) {
    bool arc[ADV_ARCS_PER_SITE] = { false, false, false };
    uint8_t residents = 0;
    AdvContext c = storyContext(site, 60);
    for (uint32_t seed = 1; seed <= 600; seed++) {
      AdvStory st;
      adventureStory(seed * 2654435761UL, c, &st);
      for (uint8_t i = 0; i < st.count; i++) {
        if (st.ev[i].kind == ADV_EV_ARC_SETUP) arc[(st.ev[i].text - ADV_G_ARC) / 2 % ADV_ARCS_PER_SITE] = true;
        if (st.ev[i].kind == ADV_EV_SIGHT) residents |= 1;
      }
    }
    EXPECT_TRUE(arc[0] && arc[1] && arc[2]);
    EXPECT_TRUE(residents == 1);
  }
}

// The first sighting names the resident that the main screen draws (the same seed and pick).
static void testFirstSightingIsTheDrawnResident() {
  uint32_t seed = 0;
  AdvStory st;
  AdvContext c = storyContext(EXP_SITE_COAST, 60, EXP_ITEM_NONE, 4, 10);
  for (seed = 1; seed < 200; seed++) {
    adventureStory(seed, c, &st);
    if (storyKindCount(st, ADV_EV_SIGHT)) break;
  }
  uint8_t i = 0;
  while (st.ev[i].kind != ADV_EV_SIGHT) i++;
  int hour = c.startHour + st.ev[i].sec / 3600;
  EXPECT_EQ(st.ev[i].slot, residentPick(ADV_BIOME_COAST, isVisualNight(hour, false), adventureResidentSeed(seed), 4, nullptr, nullptr));
}

static void testEventsDueFollowTheClock() {
  AdvContext c = storyContext(EXP_SITE_COAST, 30);
  AdvStory st;
  adventureStory(99, c, &st);
  EXPECT_EQ(st.ev[0].sec, 0);
  EXPECT_EQ(adventureStoryDue(st, 0), 1);  // the start line is there from the first second
  EXPECT_EQ(adventureStoryDue(st, st.ev[0].sec), 1);
  EXPECT_EQ(adventureStoryDue(st, st.ev[1].sec - 1), 1);
  EXPECT_EQ(adventureStoryDue(st, 1800), st.count);
  EXPECT_TRUE(adventureMarkPermille(st.ev[0], 30) < adventureMarkPermille(st.ev[2], 30));
  EXPECT_TRUE(adventureMarkPermille(st.ev[2], 30) <= 1000);
  // seconds since the start follow the saved end time
  Pet pet = hatchedPet(4);
  EXPECT_TRUE(pet.startExpedition(30, 5000, 99, 0, EXP_SITE_COAST, 99, 1234));
  EXPECT_EQ(adventureElapsedSec(pet, 5000), 0u);
  EXPECT_EQ(adventureElapsedSec(pet, 5100), 100u);
  EXPECT_EQ(adventureElapsedSec(pet, 99999), 1800u);
}

static bool templateHasSlots(StrId id, int slots) {
  int n = 0;
  for (const char *p = T(id); *p; p++)
    if (*p == '%') { if (p[1] != 's') return false; n++; }
  return n == slots;
}

// Every sentence with its longest noun fits the TRIP postcard plate in two lines: at size 2 in English, at size 1
// (the fallback of the drawing code) in the other languages.
static uint8_t gFitSize = 2;
static bool textFits(const char *text) {
  char lines[4][ADV_LINE_MAX];
  return adventureWrap(text, advPostcardCols(ADV_POSTCARD_TRIP_TEXT_W, gFitSize), 4, lines) <= ADV_POSTCARD_LINES;
}
static bool sentenceFits(StrId tmpl, const char *slot) {
  char sentence[160];
  snprintf(sentence, sizeof(sentence), T(tmpl), slot);
  if (!textFits(sentence)) std::cerr << "too long (lang " << (int)gLang << "): " << sentence << "\n";
  return textFits(sentence);
}

static bool groupFits(int first, int count, int slots, const char *slotText) {
  bool ok = true;
  for (int id = first; id < first + count; id++) ok = ok && templateHasSlots((StrId)id, slots) && sentenceFits((StrId)id, slotText);
  return ok;
}

static bool allSentencesFit(Lang lang) {
  gLang = lang;
  gFitSize = lang == LANG_EN ? 2 : 1;
  bool ok = groupFits(ADV_G_START, 9, 0, "") && groupFits(ADV_G_SCENE, 12, 0, "") && groupFits(ADV_G_WEATHER, 8, 0, "") &&
            groupFits(ADV_G_MISH, 9, 0, "") && groupFits(ADV_G_PERS, 15, 0, "") && groupFits(ADV_G_ARC, 18, 0, "") &&
            groupFits(ADV_G_OPEN_WX, 16, 0, "") && groupFits(ADV_G_OPEN_PERS, 10, 0, "") && groupFits(ADV_G_TAIL, 15, 0, "");
  for (int spot = ADV_G_SPOT; spot < ADV_G_SPOT + 18; spot++) ok = ok && groupFits(ADV_G_AT, 4, 1, T((StrId)spot));
  for (int thing = ADV_G_THING; thing < ADV_G_THING + 18; thing++) ok = ok && groupFits(ADV_G_FIND, 3, 1, T((StrId)thing));
  for (int item = 0; item < EXP_ITEM_COUNT; item++) ok = ok && groupFits(ADV_G_LUCKY, 2, 1, T((StrId)(S_ITEM_SNACK + item)));
  for (int16_t dex = 1; dex <= DEX_COUNT; dex++)
    ok = ok && groupFits(ADV_G_SEE, 4, 1, dexName(dex)) && groupFits(ADV_G_RARE_LEG, 2, 1, dexName(dex));
  return ok;
}

static bool allStoryStringsAreAscii() {
  for (int l = 0; l < LANG_COUNT; l++) {
    gLang = (Lang)l;
    for (int id = S_ADV_POSTCARD; id < STR_COUNT; id++) {
      const char *t = T((StrId)id);
      if (!t[0]) return false;
      for (; *t; t++)
        if ((unsigned char)*t < 32 || (unsigned char)*t > 126) return false;
    }
  }
  gLang = LANG_EN;
  return true;
}

static void testStoryTextFitsThePlateInEveryLanguage() {
  for (int l = 0; l < LANG_COUNT; l++) EXPECT_TRUE(allSentencesFit((Lang)l));
  gLang = LANG_EN;
  EXPECT_TRUE(allStoryStringsAreAscii());
  EXPECT_EQ(ADV_FIT_COLS, advPostcardCols(ADV_POSTCARD_TRIP_TEXT_W, 2));  // the generator judges fit at the plate width
  for (int16_t dex = 1; dex <= DEX_COUNT; dex++) EXPECT_TRUE(strlen(dexName(dex)) <= strlen(ADV_FIT_MON));
}

// The story picks openers and tails with the English fit check; the finished lines then fit in every language
// (English at size 2, the others at size 1) for every site and length.
static bool everyGeneratedLineFits(Lang lang, uint32_t seeds, uint32_t *withOpener, uint32_t *withTail, uint32_t *lines) {
  gLang = lang;
  gFitSize = lang == LANG_EN ? 2 : 1;
  for (uint8_t site = 0; site < EXPEDITION_SITE_COUNT; site++)
    for (uint8_t mi = 0; mi < 3; mi++)
      for (uint8_t pers = 0; pers <= PERS_LAZY; pers++) {
        AdvContext c = storyContext(site, ADV_CHIP_MINUTES[mi], EXP_ITEM_CARE, 278, 10 + pers * 3, pers);
        for (uint32_t seed = 1; seed <= seeds; seed++) {
          AdvStory st;
          adventureStory(seed * 2654435761UL, c, &st);
          for (uint8_t i = 0; i < st.count; i++) {
            char text[160];
            adventureEventText(st.ev[i], text, sizeof(text));
            if (!textFits(text)) { std::cerr << "no fit: " << text << "\n"; return false; }
            (*lines)++;
            if (st.ev[i].opener) (*withOpener)++;
            if (st.ev[i].tail) {
              (*withTail)++;
              const AdvEvent &e = st.ev[i];
              if (!(e.kind == ADV_EV_SIGHT || e.kind == ADV_EV_MISHAP || (e.kind == ADV_EV_SCENERY && e.slotKind == ADV_SLOT_NOUN))) return false;
            }
          }
        }
      }
  return true;
}

static void testComposedLinesFitInEveryLanguage() {
  for (int l = 0; l < LANG_COUNT; l++) {
    uint32_t opener = 0, tail = 0, lines = 0;
    EXPECT_TRUE(everyGeneratedLineFits((Lang)l, 120, &opener, &tail, &lines));
    EXPECT_TRUE(opener > lines / 8 && opener < lines / 2);  // roughly a third get an opener
    EXPECT_TRUE(tail > lines / 20 && tail < lines / 2);     // tails are rarer: only after a find, a sighting or a mishap
  }
  gLang = LANG_EN;
}

// Trips of one kind do not all read alike: 15-minute coast trips tell mostly different stories.
static void testStoriesVary() {
  gLang = LANG_EN;
  AdvContext c = storyContext(EXP_SITE_COAST, 15);
  const uint32_t trips = 500;
  char seen[trips][160];
  uint32_t distinct = 0;
  for (uint32_t seed = 1; seed <= trips; seed++) {
    AdvStory st;
    adventureStory(seed * 2654435761UL, c, &st);
    char key[160], second[100];
    adventureEventText(st.ev[1], key, sizeof(key));
    adventureEventText(st.ev[2], second, sizeof(second));
    strncat(key, second, sizeof(key) - strlen(key) - 1);
    bool dup = false;
    for (uint32_t j = 0; j < distinct && !dup; j++) dup = strcmp(seen[j], key) == 0;
    if (!dup) strcpy(seen[distinct++], key);
  }
  EXPECT_TRUE(distinct > trips * 9 / 10);
}

static void testWrapBreaksAtWordsAndCutsLongWords() {
  char lines[3][ADV_LINE_MAX];
  EXPECT_EQ(adventureWrap("one two three", 7, 3, lines), 2);
  EXPECT_TRUE(strcmp(lines[0], "one two") == 0 && strcmp(lines[1], "three") == 0);
  EXPECT_EQ(adventureWrap("abcdefghij", 4, 3, lines), 3);
  EXPECT_TRUE(strcmp(lines[0], "abcd") == 0 && strcmp(lines[2], "ij") == 0);
  EXPECT_EQ(adventureWrap("a b c d e f g h", 3, 2, lines), 4);  // more than maxLines: reports it does not fit
}

static void testLuckOddsRaiseWithFitTimeAndMood() {
  // coast, 30 minutes, noon: base 10
  EXPECT_EQ(adventureLuck(EXP_SITE_COAST, 30, TYPE_NORMAL, TYPE_NONE, 20, 0).percent, 10);
  EXPECT_EQ(adventureLuck(EXP_SITE_COAST, 15, TYPE_NORMAL, TYPE_NONE, 12, 0).percent, 6 + 5);   // day favours the coast
  EXPECT_EQ(adventureLuck(EXP_SITE_COAST, 15, TYPE_NORMAL, TYPE_NONE, 20, 0).percent, 6);
  EXPECT_EQ(adventureLuck(EXP_SITE_COAST, 60, TYPE_NORMAL, TYPE_NONE, 20, 0).percent, 14);
  EXPECT_EQ(adventureLuck(EXP_SITE_COAST, 30, TYPE_WATER, TYPE_NONE, 20, 0).percent, 10 + 10);
  EXPECT_EQ(adventureLuck(EXP_SITE_COAST, 30, TYPE_NORMAL, TYPE_FLYING, 20, 0).percent, 10 + 10);  // the second type counts
  EXPECT_EQ(adventureLuck(EXP_SITE_COAST, 30, TYPE_NORMAL, TYPE_NONE, 20, 1).percent, 10 + 3);
  EXPECT_EQ(adventureLuck(EXP_SITE_COAST, 30, TYPE_NORMAL, TYPE_NONE, 20, 2).percent, 10 + 6);
  EXPECT_EQ(adventureLuck(EXP_SITE_VOLCANO, 30, TYPE_DRAGON, TYPE_NONE, 19, 0).percent, 10 + 10 + 5);
  EXPECT_EQ(adventureLuck(EXP_SITE_VOLCANO, 30, TYPE_FIRE, TYPE_NONE, 12, 0).percent, 10 + 10);
  EXPECT_EQ(adventureLuck(EXP_SITE_FOREST, 30, TYPE_BUG, TYPE_NONE, 23, 0).percent, 10 + 10 + 5);
  EXPECT_EQ(adventureLuck(EXP_SITE_FOREST, 30, TYPE_GRASS, TYPE_NONE, 3, 0).percent, 10 + 10 + 5);  // after midnight
  EXPECT_EQ(adventureLuck(EXP_SITE_FOREST, 30, TYPE_GRASS, TYPE_NONE, 12, 0).percent, 10 + 10);
  EXPECT_EQ(adventureLuck(EXP_SITE_FOREST, 30, TYPE_FIRE, TYPE_NONE, 22, 0).percent, 10 + 5);
  EXPECT_EQ(adventureLuck(EXP_SITE_FOREST, 30, TYPE_FIRE, TYPE_NONE, 21, 0).percent, 10);
  EXPECT_EQ(adventureLuck(EXP_SITE_COAST, 45, TYPE_WATER, TYPE_NONE, 12, 2).percent, 0);  // not a trip length
}

static bool luckNeverPassesTheCap() {
  for (uint8_t site = 0; site < EXPEDITION_SITE_COUNT; site++)
    for (uint8_t mi = 0; mi < 3; mi++)
      for (int hour = 0; hour < 24; hour++)
        for (uint8_t mood = 0; mood < 3; mood++)
          for (uint8_t type : { (uint8_t)TYPE_NORMAL, (uint8_t)ADV_FIT_TYPES[site][0] }) {
            AdvLuck l = adventureLuck(site, ADV_CHIP_MINUTES[mi], type, TYPE_NONE, hour, mood);
            if (l.percent > ADV_LUCK_CAP || l.stars > 3 || l.stars != adventureLuckStars(l.percent)) return false;
          }
  return true;
}

static void testLuckStaysUnderTheCapAndStarsFollow() {
  EXPECT_TRUE(luckNeverPassesTheCap());
  EXPECT_EQ(adventureLuck(EXP_SITE_COAST, 60, TYPE_WATER, TYPE_NONE, 12, 2).percent, ADV_LUCK_CAP);  // everything at once
  EXPECT_EQ(adventureLuckStars(0), 0);
  EXPECT_EQ(adventureLuckStars(ADV_STAR_MIN[0]), 1);
  EXPECT_EQ(adventureLuckStars(ADV_STAR_MIN[2]), 3);
  EXPECT_EQ(adventureLuckStars(ADV_LUCK_CAP), 3);
}

static bool luckReasonsFit() {
  for (int l = 0; l < LANG_COUNT; l++) {
    gLang = (Lang)l;
    for (uint8_t site = 0; site < EXPEDITION_SITE_COUNT; site++) {
      char buf[40];
      for (int mask = 0; mask < 4; mask++) {
        AdvLuck lk = { 0, 0, (mask & 1) != 0, (mask & 2) != 0 };
        adventureLuckReason(buf, sizeof(buf), site, lk);
        if (strlen(buf) > 30) return false;  // the luck row has room for 30 size-1 characters in any language
        if (l == LANG_EN && strlen(buf) * 12 > ADV_LUCK_WHY_W) return false;  // English always fits size 2
      }
    }
  }
  gLang = LANG_EN;
  char buf[40];
  AdvLuck both = { 20, 2, true, true };
  adventureLuckReason(buf, sizeof(buf), EXP_SITE_FOREST, both);
  return strcmp(buf, "FIT + NIGHT") == 0;
}

static void testLuckRowTextFits() { EXPECT_TRUE(luckReasonsFit()); }

// Trips of a pet with a stored fit keep it, whatever the pet becomes later.
static void testTripKeepsWhatItNeedsFromTheStart() {
  Pet p = hatchedPet(7);  // Squirtle, water: a good fit on the coast
  p.fullness = p.joy = p.hygiene = p.energy = 100;
  p.bond = 60;
  EXPECT_TRUE(p.startExpedition(60, 3600 * 12, 99, 0, EXP_SITE_COAST, 99, 5, 99));
  EXPECT_EQ(adventureFitStars(p.expeditionFit), 3);
  EXPECT_TRUE(adventureFitGood(p.expeditionFit) && adventureFitTime(p.expeditionFit));
  EXPECT_EQ(p.expeditionMon, 7);
  p.speciesId = 4;  // evolves into something else mid-trip
  AdvContext c = adventureContext(p);
  EXPECT_TRUE(c.fit);
  EXPECT_EQ(c.petDex, 7);
  EXPECT_EQ(c.startHour, 12);
  EXPECT_EQ(c.site, EXP_SITE_COAST);
}

// Extra supplies per trip, measured over many trips: between 10 and 25 percent of one item.
static uint32_t luckyTripsOverTheGrid(uint32_t *trips) {
  const int16_t dexes[4] = { 4, 7, 1, 19 };  // fire, water, grass and a type that fits nowhere
  uint32_t lucky = 0, count = 0;
  for (uint8_t site = 0; site < EXPEDITION_SITE_COUNT; site++)
    for (uint8_t mi = 0; mi < 3; mi++)
      for (int hour = 0; hour < 24; hour++)
        for (uint8_t tier = 0; tier < 3; tier++)
          for (int16_t dex : dexes)
            for (uint8_t roll = 0; roll < 100; roll += 3) {
              Pet p = hatchedPet(dex);
              p.fullness = p.joy = p.hygiene = p.energy = tier == 0 ? 40 : tier == 1 ? 70 : 100;
              p.bond = tier == 0 ? 0 : tier == 1 ? 30 : 60;
              if (!p.startExpedition(ADV_CHIP_MINUTES[mi], 100000UL * 86400UL / 100000UL + hour * 3600UL, 99, roll % 4,
                                     (ExpeditionSite)site, 99, 1000 + roll, roll, (uint8_t)(roll / 3))) continue;
              count++;
              if (p.expeditionLuckyItem < EXP_ITEM_COUNT) lucky++;
            }
  *trips = count;
  return lucky;
}

static void testLuckyFindAddsAboutAFifthOfAnItemPerTrip() {
  uint32_t trips = 0, lucky = luckyTripsOverTheGrid(&trips);
  EXPECT_TRUE(trips > 1000);
  EXPECT_TRUE(lucky * 100 >= trips * 10 && lucky * 100 <= trips * 25);
}

static void testLuckyItemObeysCapAndTokenRules() {
  // coast table: tonic, care kit, snack. Everything at the cap but the snack, which is the main find: none left.
  Pet p = hatchedPet(7);
  p.itemCounts[EXP_ITEM_ENERGY] = p.itemCounts[EXP_ITEM_CARE] = EXP_ITEM_MAX;
  p.itemCounts[EXP_ITEM_SNACK] = EXP_ITEM_MAX - 1;
  EXPECT_TRUE(p.expeditionLuckyFor(EXP_SITE_COAST, EXP_ITEM_SNACK, 0) == EXP_ITEM_NONE);
  p.itemCounts[EXP_ITEM_SNACK] = 0;
  EXPECT_TRUE(p.expeditionLuckyFor(EXP_SITE_COAST, EXP_ITEM_SNACK, 0) == EXP_ITEM_SNACK);  // only the snack has room
  // a maxed training stat set never gives a token
  Pet v = hatchedPet(4);
  v.trAtk = v.trDef = v.trSpe = 100;
  v.itemCounts[EXP_ITEM_CARE] = v.itemCounts[EXP_ITEM_SNACK] = v.itemCounts[EXP_ITEM_ENERGY] = EXP_ITEM_MAX;
  EXPECT_TRUE(v.expeditionLuckyFor(EXP_SITE_VOLCANO, EXP_ITEM_CARE, 0) == EXP_ITEM_NONE);
  Pet w = hatchedPet(4);
  EXPECT_TRUE(w.expeditionLuckyFor(EXP_SITE_VOLCANO, EXP_ITEM_CARE, 0) == EXP_ITEM_TRAIN);
  // the main find is a different kind when the table allows
  EXPECT_TRUE(w.expeditionLuckyFor(EXP_SITE_VOLCANO, EXP_ITEM_TRAIN, 0) == EXP_ITEM_CARE);
  // the lucky roll must be under the luck percent: 99 never rolls it, 0 always does
  Pet n = hatchedPet(7);
  EXPECT_TRUE(n.startExpedition(15, 3600 * 12, 99, 0, EXP_SITE_COAST, 99, 9, 35));
  EXPECT_EQ(n.expeditionLuckyItem, EXP_ITEM_NONE);
  Pet y = hatchedPet(7);
  EXPECT_TRUE(y.startExpedition(15, 3600 * 12, 99, 0, EXP_SITE_COAST, 99, 9, 0));
  EXPECT_TRUE(y.expeditionLuckyItem < EXP_ITEM_COUNT);
}

static void testLuckyFindIsClaimedOrBecomesEnergy() {
  Pet p = hatchedPet(7);
  EXPECT_TRUE(p.startExpedition(15, 3600 * 12, 99, 0, EXP_SITE_COAST, 99, 9, 0, 0));
  uint8_t lucky = p.expeditionLuckyItem;
  uint8_t main = p.expeditionRewardItem;
  EXPECT_TRUE(lucky < EXP_ITEM_COUNT);
  uint32_t end = p.expeditionEndEpoch;
  EXPECT_TRUE(p.claimExpedition(end) == (ExpeditionItem)main);
  EXPECT_EQ(p.lastClaimLucky, EXP_GAIN_ITEM);
  EXPECT_EQ(p.itemCounts[lucky] + (lucky != main ? p.itemCounts[main] : 0), 1 + (lucky == main ? 1 : 1));
  EXPECT_EQ(p.expeditionSeed, 0u);
  EXPECT_TRUE(p.expeditionLuckyItem == EXP_ITEM_NONE);

  // the bag filled up with the lucky kind while away: +10 energy instead
  Pet q = hatchedPet(7);
  EXPECT_TRUE(q.startExpedition(15, 3600 * 12, 99, 0, EXP_SITE_COAST, 99, 9, 0, 0));
  q.itemCounts[q.expeditionLuckyItem] = EXP_ITEM_MAX;
  q.energy = 40;
  uint8_t mainQ = q.expeditionRewardItem;
  q.itemCounts[mainQ] = mainQ == q.expeditionLuckyItem ? EXP_ITEM_MAX - 1 : 0;
  EXPECT_TRUE(q.claimExpedition(q.expeditionEndEpoch) != EXP_ITEM_NONE);
  EXPECT_EQ(q.lastClaimLucky, EXP_GAIN_ENERGY);
  EXPECT_EQ(q.energy, 40 + ADV_BONUS_ENERGY_GAIN);
}

// A save written by 1.1.0 has no story keys: the trip claims normally and shows no story.
static void testTripFromBeforeTheStoryStillClaims() {
  Pet p = hatchedPet(7);
  EXPECT_TRUE(p.startExpedition(30, 3600 * 12, 99, 0, EXP_SITE_COAST, 99, 4242, 0, 0));
  EXPECT_TRUE(p.expeditionLuckyItem < EXP_ITEM_COUNT);
  for (const char *key : { "exseed", "exlucky", "exfit", "exmon" }) p.dbgPrefs().remove(key);
  p.dbgPrefs().putBool("init", true);  // a pet that was never begun() has no save marker yet
  p.begin();
  EXPECT_EQ(p.expeditionSeed, 0u);
  EXPECT_EQ(p.expeditionLuckyItem, EXP_ITEM_NONE);
  EXPECT_TRUE(!adventureHasStory(p));
  EXPECT_TRUE(p.expeditionActive(3600 * 12 + 60));
  uint8_t before = p.expeditionItemCount();
  EXPECT_TRUE(p.claimExpedition(p.expeditionEndEpoch) != EXP_ITEM_NONE);
  EXPECT_EQ(p.expeditionItemCount(), before + 1);
  EXPECT_EQ(p.lastClaimLucky, EXP_GAIN_NONE);
}

static void testSeedAndLuckySurviveRestartAndBackup() {
  Pet p = hatchedPet(7);
  EXPECT_TRUE(p.startExpedition(60, 3600 * 12, 99, 1, EXP_SITE_COAST, 99, 0xCAFE1234UL, 0, 2));
  uint8_t lucky = p.expeditionLuckyItem, fit = p.expeditionFit;
  EXPECT_TRUE(lucky < EXP_ITEM_COUNT);
  p.expeditionSeed = 0;
  p.expeditionLuckyItem = EXP_ITEM_NONE;
  p.expeditionFit = 0;
  p.expeditionMon = 0;
  p.dbgPrefs().putBool("init", true);
  p.begin();  // the restart reads the saved keys
  EXPECT_TRUE(p.expeditionSeed == 0xCAFE1234UL && p.expeditionLuckyItem == lucky && p.expeditionFit == fit && p.expeditionMon == 7);

  uint8_t bytes[Pet::BACKUP_MAX_BYTES];
  size_t n = p.exportBackup(bytes, sizeof(bytes));
  Pet r;
  EXPECT_TRUE(r.importBackup(bytes, n));
  EXPECT_TRUE(r.expeditionSeed == 0xCAFE1234UL && r.expeditionLuckyItem == lucky && r.expeditionFit == fit && r.expeditionMon == 7);
  r.expeditionSeed = 0;
  r.begin();
  EXPECT_TRUE(r.expeditionSeed == 0xCAFE1234UL);  // and it was saved by the import
  AdvStory a, b;
  adventureStory(p.expeditionSeed, adventureContext(p), &a);
  adventureStory(r.expeditionSeed, adventureContext(r), &b);
  EXPECT_TRUE(memcmp(&a, &b, sizeof(a)) == 0);
}

// Builds a version-3 backup (the 1.1.0 layout: the same bytes without the story fields) of a pet.
static size_t makeV3Backup(const Pet &p, uint8_t *bytes) {
  size_t n = p.exportBackup(bytes, Pet::BACKUP_MAX_BYTES);
  n -= 8;  // seed (4), lucky (1), fit (1), mon (2) were appended in version 4
  bytes[4] = 3; bytes[5] = 0;
  bytes[6] = (uint8_t)(n & 255); bytes[7] = (uint8_t)(n >> 8);
  memset(bytes + 8, 0, 4);
  uint32_t hash = 2166136261UL;
  for (size_t i = 0; i < n; i++) hash = (hash ^ bytes[i]) * 16777619UL;
  memcpy(bytes + 8, &hash, 4);
  return n;
}

static void testVersion3BackupStillImports() {
  Pet p = hatchedPet(7);
  p.itemCounts[EXP_ITEM_SNACK] = 2;
  EXPECT_TRUE(p.startExpedition(30, 3600 * 12, 99, 0, EXP_SITE_FOREST, 99, 777, 0));
  uint8_t bytes[Pet::BACKUP_MAX_BYTES];
  size_t n = makeV3Backup(p, bytes);
  Pet r;
  EXPECT_TRUE(r.importBackup(bytes, n));
  EXPECT_EQ(r.expeditionSite, EXP_SITE_FOREST);
  EXPECT_EQ(r.expeditionMinutes, 30);
  EXPECT_EQ(r.itemCounts[EXP_ITEM_SNACK], 2);
  EXPECT_EQ(r.expeditionSeed, 0u);                       // a trip from before the story: no story, no lucky find
  EXPECT_EQ(r.expeditionLuckyItem, EXP_ITEM_NONE);
  EXPECT_TRUE(r.claimExpedition(r.expeditionEndEpoch) != EXP_ITEM_NONE);
  EXPECT_TRUE(!r.importBackup(bytes, n - 1));
  bytes[40] ^= 1;
  EXPECT_TRUE(!r.importBackup(bytes, n));               // the checksum still guards the old layout
}

static void testStoryLayoutsFitTheRoundPanel() {
  const UiRect &t = ADV_POSTCARD_TRIP;
  EXPECT_TRUE(rectInside(t, 228));
  EXPECT_TRUE(t.y + t.h <= ADV_DOTS_Y - 6);
  for (int i : { (int)ADV_T_NAME, (int)ADV_T_TIME, (int)ADV_T_PATH, (int)ADV_T_WALK }) EXPECT_TRUE(!overlap(t, ADV_RECTS_TRIP[i]));
  // two two-line sentences at size 2 (20 px per line step, 16 px glyph rows) and the gap fit with padding
  EXPECT_TRUE(ADV_POSTCARD_SHOWN * (ADV_POSTCARD_LINES * 20 - 4) + ADV_POSTCARD_GAP <= t.h - 12);
  EXPECT_EQ(t.w - 2 * 10, ADV_POSTCARD_TRIP_TEXT_W);
  EXPECT_EQ(advPostcardCols(ADV_POSTCARD_TRIP_TEXT_W, 2), 25);
  EXPECT_EQ(advPostcardCols(ADV_POSTCARD_REVEAL_TEXT_W, 1), 48);
  EXPECT_EQ(ADV_POSTCARD_REVEAL.w - ADV_POSTCARD_REVEAL_TEXT_X - 10, ADV_POSTCARD_REVEAL_TEXT_W);
  const UiRect &r = ADV_POSTCARD_REVEAL;
  EXPECT_TRUE(rectInside(r, 228));
  EXPECT_TRUE(!overlap(r, ADV_RECTS_REVEAL[ADV_R_TITLE]) && !overlap(r, ADV_RECTS_REVEAL[ADV_R_LABEL]));
  EXPECT_TRUE(ADV_POSTCARD_REVEAL_HEAD_H + ADV_EVENT_MAX * ADV_POSTCARD_LINES * advRevealLineH(1) + (ADV_EVENT_MAX - 1) * advRevealGap(1) + ADV_POSTCARD_REVEAL_FOOT <= r.h);  // five two-line sentences at size 1
  EXPECT_TRUE(ADV_POSTCARD_REVEAL_HEAD_H + ADV_EVENT_MAX * ADV_POSTCARD_LINES * advRevealLineH(2) + (ADV_EVENT_MAX - 1) * advRevealGap(2) + ADV_POSTCARD_REVEAL_FOOT <= r.h);  // and at size 2
  EXPECT_TRUE(ADV_RECTS_DEST[ADV_D_LUCK].y + ADV_RECTS_DEST[ADV_D_LUCK].h < ADV_RECTS_DEST[ADV_D_HINT].y);
  EXPECT_TRUE(ADV_RECTS_DEST[ADV_D_HINT].y + ADV_RECTS_DEST[ADV_D_HINT].h <= ADV_DOTS_Y - 6);
}

static void testEventEmotesMatchTheKind() {
  EXPECT_EQ(adventureEventEmote(ADV_EV_SIGHT), EMOTE_EXCLAIM);
  EXPECT_EQ(adventureEventEmote(ADV_EV_SCENERY), EMOTE_QUESTION);
  EXPECT_EQ(adventureEventEmote(ADV_EV_LUCKY), EMOTE_SPARKLE);
  for (uint8_t k = ADV_EV_START; k <= ADV_EV_RARE; k++)
    EXPECT_TRUE(adventureEventEmote(k) >= EMOTE_QUESTION && adventureEventEmote(k) <= EMOTE_SPARKLE);
}

static void testSiteBiomesMatchTheDestinations() {
  for (uint8_t d = 0; d < ADV_DEST_COUNT; d++) EXPECT_EQ(adventureSiteBiome(ADV_DEST[d].site), ADV_DEST[d].biome);
}

int main() {
  testPagesFollowTheTripState();
  testOpenPageAndRemap();
  testTripVisibleWhileAwayOrReady();
  testDestinationsMatchTheRewardTables();
  testChipsAndGoReasons();
  testBadgeState();
  testTimeLeftText();
  testProgress();
  testBounceStaysSmall();
  testPageLayoutsFitTheRoundPanel();
  testTouchTargetsAreLargeEnough();
  testBadgeSitsClearOfTheOtherMainScreenElements();
  testFitSize();
  testSceneFollowsTheDestinationUntilClaimed();
  testAwayOnlyWhileTheTimerRuns();
  testExploreEmotesStayInRange();
  testPickupFloatsOnceNearTheEnd();
  testClaimRecordsWhatTheExtrasBecame();
  testRevealEntries();
  testRevealTimeline();
  testRevealLayoutFitsTheRoundPanel();
  testStoriesAreSoundForEverySiteAndLength();
  testSameSeedTellsTheSameStory();
  testSameInputsGiveTheSameHaul();
  testRareMomentIsAboutOneTripInFifteen();
  testRareMomentsAreFlavour();
  testEveryArcAndSightingAppears();
  testFirstSightingIsTheDrawnResident();
  testEventsDueFollowTheClock();
  testStoryTextFitsThePlateInEveryLanguage();
  testComposedLinesFitInEveryLanguage();
  testStoriesVary();
  testWrapBreaksAtWordsAndCutsLongWords();
  testLuckOddsRaiseWithFitTimeAndMood();
  testLuckStaysUnderTheCapAndStarsFollow();
  testLuckRowTextFits();
  testTripKeepsWhatItNeedsFromTheStart();
  testLuckyFindAddsAboutAFifthOfAnItemPerTrip();
  testLuckyItemObeysCapAndTokenRules();
  testLuckyFindIsClaimedOrBecomesEnergy();
  testTripFromBeforeTheStoryStillClaims();
  testSeedAndLuckySurviveRestartAndBackup();
  testVersion3BackupStillImports();
  testStoryLayoutsFitTheRoundPanel();
  testEventEmotesMatchTheKind();
  testSiteBiomesMatchTheDestinations();
  if (failures) {
    std::cerr << failures << " adventure test(s) failed\n";
    return 1;
  }
  std::cout << "adventure tests passed\n";
  return 0;
}
