#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include "adventure.h"
#include "i18n.h"
#include "nav_ui.h"
#include "pet.h"

// Pure logic of the Adventure badge and hub (no hardware): which pages exist, the
// destination table, the badge state and its text, the trip chips and the layout
// rows. Drawing and touch handling stay in the sketch. The UI calls the feature
// "Adventure"; code and saved fields keep the "expedition" names.

// ---- pages ----
// One page per destination, then TRIP (only while away or ready), BAG and JOURNAL.
enum : uint8_t { ADV_PAGE_DEST = 0, ADV_PAGE_TRIP, ADV_PAGE_BAG, ADV_PAGE_JOURNAL };
#define ADV_DEST_COUNT EXPEDITION_SITE_COUNT
#define ADV_PAGE_MAX (ADV_DEST_COUNT + 3)
#define ADV_PAGE_NONE 0xFF

struct AdvPage {
  uint8_t kind;  // ADV_PAGE_*
  uint8_t site;  // ExpeditionSite for ADV_PAGE_DEST, else 0
};

inline uint8_t adventurePageCount(bool tripVisible) {
  return (uint8_t)(ADV_DEST_COUNT + (tripVisible ? 3 : 2));
}

// The page at an index (clamped to the last page).
inline AdvPage adventurePageAt(bool tripVisible, uint8_t index) {
  uint8_t count = adventurePageCount(tripVisible);
  if (index >= count) index = (uint8_t)(count - 1);
  if (index < ADV_DEST_COUNT) return { ADV_PAGE_DEST, index };
  uint8_t k = (uint8_t)(index - ADV_DEST_COUNT);
  if (!tripVisible) k++;  // no TRIP page: BAG and JOURNAL move up
  return { (uint8_t)(ADV_PAGE_TRIP + k), 0 };
}

// Index of the TRIP page, or ADV_PAGE_NONE when it does not exist.
inline uint8_t adventureTripPageIndex(bool tripVisible) {
  return tripVisible ? (uint8_t)ADV_DEST_COUNT : (uint8_t)ADV_PAGE_NONE;
}

// Page the hub opens on: the TRIP page while away or ready; otherwise the page the hub
// was left on (when that page still exists) or the first destination.
inline uint8_t adventureOpenPage(uint8_t lastPage, bool tripVisible) {
  if (tripVisible) return adventureTripPageIndex(true);
  if (lastPage == ADV_PAGE_NONE || lastPage >= adventurePageCount(false)) return 0;
  return lastPage;
}

// Keeps the same page selected when the TRIP page appears (a trip starts) or disappears
// (the trip is claimed): the pages after it shift by one; the TRIP page itself falls back
// to the first destination.
inline uint8_t adventureRemapPage(uint8_t page, bool wasTripVisible, bool tripVisible) {
  if (wasTripVisible == tripVisible) return page;
  if (tripVisible) return page >= ADV_DEST_COUNT ? (uint8_t)(page + 1) : page;
  if (page == ADV_DEST_COUNT) return 0;
  return page > ADV_DEST_COUNT ? (uint8_t)(page - 1) : page;
}

inline bool adventureTripVisible(const Pet &p, uint32_t nowEpoch) {
  return p.expeditionActive(nowEpoch) || p.expeditionReady(nowEpoch);
}

// ---- destinations ----
#define ADV_FINDS_MAX 4

struct AdvDest {
  uint8_t site;                  // ExpeditionSite
  uint8_t biome;                 // drawScene biome used as the backdrop
  StrId name;
  uint8_t finds[ADV_FINDS_MAX];  // ExpeditionItem kinds this place can give (never the exact result)
  uint8_t findCount;
};

// The kinds mirror Pet::expeditionRewardFor: each site's table plus the training token, which the
// training-luck roll can give anywhere.
static const AdvDest ADV_DEST[ADV_DEST_COUNT] = {
  { EXP_SITE_COAST, ADV_BIOME_COAST, S_EXP_COAST, { EXP_ITEM_ENERGY, EXP_ITEM_CARE, EXP_ITEM_SNACK, EXP_ITEM_TRAIN }, 4 },
  { EXP_SITE_VOLCANO, ADV_BIOME_VOLCANO, S_EXP_VOLCANO, { EXP_ITEM_TRAIN, EXP_ITEM_CARE, EXP_ITEM_SNACK, EXP_ITEM_ENERGY }, 4 },
  { EXP_SITE_FOREST, ADV_BIOME_FOREST, S_EXP_FOREST, { EXP_ITEM_CARE, EXP_ITEM_SNACK, EXP_ITEM_ENERGY, EXP_ITEM_TRAIN }, 4 },
};

// Destination of a site id (the first one for an unknown id).
inline const AdvDest &adventureDest(uint8_t site) {
  for (uint8_t i = 0; i < ADV_DEST_COUNT; i++)
    if (ADV_DEST[i].site == site) return ADV_DEST[i];
  return ADV_DEST[0];
}

// Width of the reason text next to the stars of the luck row (px); English fits it at size 2.
#define ADV_LUCK_WHY_W 196

// Why the trip is lucky: "FIT + DAY", "GOOD FIT" or the time alone, or the no-bonus text. The English
// forms fit at text size 2 next to the stars.
inline void adventureLuckReason(char *buf, size_t n, uint8_t site, const AdvLuck &l) {
  StrId when = site == EXP_SITE_VOLCANO ? S_ADV_LUCK_EVE : site == EXP_SITE_FOREST ? S_ADV_LUCK_NIGHT : S_ADV_LUCK_DAY;
  if (l.fit && l.time) snprintf(buf, n, "%s + %s", T(S_ADV_LUCK_FITSHORT), T(when));
  else if (l.fit) snprintf(buf, n, "%s", T(S_ADV_LUCK_FIT));
  else if (l.time) snprintf(buf, n, "%s", T(when));
  else snprintf(buf, n, "%s", T(S_ADV_LUCK_NONE));
}

// ---- trip chips ----
#define ADV_CHIP_COUNT 3
static const uint8_t ADV_CHIP_MINUTES[ADV_CHIP_COUNT] = { 15, 30, 60 };
static const StrId ADV_CHIP_LABEL[ADV_CHIP_COUNT] = { S_EXP_15, S_EXP_30, S_EXP_60 };

// Bit i = chip i can start a trip right now (the single rule is Pet::canStartExpedition).
inline uint8_t adventureChipMask(const Pet &p, uint32_t nowEpoch) {
  uint8_t m = 0;
  for (uint8_t i = 0; i < ADV_CHIP_COUNT; i++)
    if (p.canStartExpedition(ADV_CHIP_MINUTES[i], nowEpoch)) m |= (uint8_t)(1 << i);
  return m;
}

// Keeps the selected chip when it can start; otherwise the longest chip that can; with
// none available the selection stays (the GO button is disabled anyway).
inline uint8_t adventureChipPick(uint8_t selected, uint8_t mask) {
  if (selected < ADV_CHIP_COUNT && (mask & (1 << selected))) return selected;
  for (int i = ADV_CHIP_COUNT - 1; i >= 0; i--)
    if (mask & (1 << i)) return (uint8_t)i;
  return selected < ADV_CHIP_COUNT ? selected : 0;
}

// Why the GO button is disabled (ADV_GO_OK when the trip can start).
enum : uint8_t {
  ADV_GO_OK = 0, ADV_GO_AWAY, ADV_GO_READY, ADV_GO_SLEEPING, ADV_GO_BAG_FULL, ADV_GO_NEED_ENERGY, ADV_GO_BLOCKED
};

inline uint8_t adventureGoReason(const Pet &p, uint8_t minutes, uint32_t nowEpoch) {
  if (p.canStartExpedition(minutes, nowEpoch)) return ADV_GO_OK;
  if (p.expeditionActive(nowEpoch)) return ADV_GO_AWAY;
  if (p.expeditionReady(nowEpoch)) return ADV_GO_READY;
  if (p.isEgg() || p.ceremony != CER_NONE) return ADV_GO_BLOCKED;
  if (p.sleeping) return ADV_GO_SLEEPING;
  if (p.expeditionInventoryFull()) return ADV_GO_BAG_FULL;
  if (p.energy < Pet::expeditionEnergyCost(minutes)) return ADV_GO_NEED_ENERGY;
  return ADV_GO_BLOCKED;
}

// ---- badge ----
enum : uint8_t { ADV_BADGE_HIDDEN = 0, ADV_BADGE_IDLE, ADV_BADGE_AWAY, ADV_BADGE_READY };

// overlayOpen: a menu, dialog or other screen element owns the main screen right now.
inline uint8_t adventureBadgeState(const Pet &p, uint32_t nowEpoch, bool overlayOpen) {
  if (overlayOpen || p.isEgg() || p.ceremony != CER_NONE) return ADV_BADGE_HIDDEN;
  if (p.expeditionReady(nowEpoch)) return ADV_BADGE_READY;
  if (p.expeditionActive(nowEpoch)) return ADV_BADGE_AWAY;
  return ADV_BADGE_IDLE;
}

// Time left as "12:34" (under 20 minutes) or "45m" (rounded up) so it fits the badge.
inline void adventureTimeLeftText(char *buf, size_t n, uint32_t secondsLeft) {
  if (secondsLeft >= 20UL * 60UL) snprintf(buf, n, "%um", (unsigned)((secondsLeft + 59UL) / 60UL));
  else snprintf(buf, n, "%02u:%02u", (unsigned)(secondsLeft / 60UL), (unsigned)(secondsLeft % 60UL));
}

inline uint32_t adventureSecondsLeft(const Pet &p, uint32_t nowEpoch) {
  return p.expeditionEndEpoch > nowEpoch ? p.expeditionEndEpoch - nowEpoch : 0;
}

// Trip progress 0..1000 (0 when no trip runs; 1000 once the timer is done).
inline uint16_t adventureProgressPermille(const Pet &p, uint32_t nowEpoch) {
  uint32_t total = (uint32_t)p.expeditionMinutes * 60UL;
  if (!p.expeditionEndEpoch || !total) return 0;
  uint32_t left = adventureSecondsLeft(p, nowEpoch);
  if (left == 0) return 1000;
  if (left >= total) return 0;
  return (uint16_t)((total - left) * 1000UL / total);
}

// Soft bounce of the chest on the ready badge: a short hop (0..3 px) every 1.6 s.
inline uint8_t adventureBounce(uint32_t nowMs) {
  static const uint8_t HOP[8] = { 0, 2, 3, 3, 2, 1, 0, 0 };
  uint32_t phase = nowMs % 1600UL;
  return phase < 640UL ? HOP[phase / 80UL] : 0;
}

// ---- trip on the main screen ----
// Biome of the main-screen scenery: the destination while a trip is away or waiting to be
// claimed, otherwise the home biome the caller passes (0 for an egg).
inline uint8_t adventureSceneBiome(const Pet &p, uint8_t homeBiome) {
  if (p.isEgg() || !p.expeditionEndEpoch || p.expeditionSite >= EXPEDITION_SITE_COUNT) return homeBiome;
  return adventureDest(p.expeditionSite).biome;
}

// The pet explores (busier idle behaviour, emotes) only while the trip timer runs.
inline bool adventureAway(const Pet &p, uint32_t nowEpoch) {
  return !p.isEgg() && p.expeditionActive(nowEpoch);
}

// Explore emotes (drawn next to the mood emotes of PetVoice, whose ids stay below these).
enum : uint8_t { EMOTE_QUESTION = 10, EMOTE_EXCLAIM, EMOTE_SPARKLE };
inline uint8_t adventureEmoteKind(uint32_t roll) {
  return (uint8_t)(EMOTE_QUESTION + roll % 3);
}
// The emote that goes with a story event (a sighting startles, a find or a joke sparkles).
inline uint8_t adventureEventEmote(uint8_t kind) {
  switch (kind) {
    case ADV_EV_SIGHT: case ADV_EV_MISHAP: case ADV_EV_RARE: return EMOTE_EXCLAIM;
    case ADV_EV_SCENERY: case ADV_EV_WEATHER: case ADV_EV_ARC_SETUP: return EMOTE_QUESTION;
    default: return EMOTE_SPARKLE;
  }
}
// Pause until the next explore emote: 5 to 10.9 s.
inline uint32_t adventureEmoteDelayMs(uint32_t roll) {
  return 5000UL + roll % 6000UL;
}

// The reward icon floats up once in the last ADV_PICKUP_LEAD_S seconds of a running trip.
#define ADV_PICKUP_LEAD_S 45
#define ADV_PICKUP_MS 1800
#define ADV_PICKUP_RISE_PX 60
inline bool adventurePickupDue(const Pet &p, uint32_t nowEpoch) {
  if (!p.expeditionActive(nowEpoch) || p.expeditionRewardItem >= EXP_ITEM_COUNT) return false;
  return adventureSecondsLeft(p, nowEpoch) <= ADV_PICKUP_LEAD_S;
}
// How far the icon has risen after elapsedMs (0..ADV_PICKUP_RISE_PX, easing out).
inline uint8_t adventurePickupRise(uint32_t elapsedMs) {
  if (elapsedMs >= ADV_PICKUP_MS) return ADV_PICKUP_RISE_PX;
  uint32_t p = elapsedMs * 1000UL / ADV_PICKUP_MS;
  uint32_t inv = 1000UL - p;
  uint32_t eased = 1000UL - inv * inv / 1000UL;
  return (uint8_t)(ADV_PICKUP_RISE_PX * eased / 1000UL);
}

// ---- claim reveal ----
// What the extras turned into when the trip was claimed is recorded by Pet::claimExpedition
// (lastClaimLucky, lastClaimBonus: EXP_GAIN_*): one more item when the bag can take it,
// otherwise +10 energy.
#define ADV_BONUS_ENERGY_GAIN 10

// One chest opening: the main find, the lucky find when there was one, then the walk bonus when earned.
enum : uint8_t { ADV_SRC_MAIN = 0, ADV_SRC_LUCKY, ADV_SRC_WALK };
#define ADV_REVEAL_MAX 3
struct AdvRevealEntry {
  uint8_t kind;    // EXP_GAIN_ITEM (an item icon) or EXP_GAIN_ENERGY (+10 energy, shown with the tonic icon)
  uint8_t item;    // ExpeditionItem to draw
  uint8_t source;  // ADV_SRC_*
};

inline uint8_t adventureRevealEntries(uint8_t reward, uint8_t luckyOutcome, uint8_t luckyItem, uint8_t bonusOutcome,
                                      uint8_t bonusItem, AdvRevealEntry out[ADV_REVEAL_MAX]) {
  uint8_t n = 0;
  out[n++] = { EXP_GAIN_ITEM, reward, ADV_SRC_MAIN };
  if (luckyOutcome == EXP_GAIN_ITEM) out[n++] = { EXP_GAIN_ITEM, luckyItem, ADV_SRC_LUCKY };
  else if (luckyOutcome == EXP_GAIN_ENERGY) out[n++] = { EXP_GAIN_ENERGY, EXP_ITEM_ENERGY, ADV_SRC_LUCKY };
  if (bonusOutcome == EXP_GAIN_ITEM) out[n++] = { EXP_GAIN_ITEM, bonusItem, ADV_SRC_WALK };
  else if (bonusOutcome == EXP_GAIN_ENERGY) out[n++] = { EXP_GAIN_ENERGY, EXP_ITEM_ENERGY, ADV_SRC_WALK };
  return n;
}

// Timeline of one opening (ms): the chest rattles closed, the lid cracks, swings back on its hinge
// and settles; the item pops out while the lid is still swinging. A tap skips it.
#define ADV_REVEAL_CLOSED_MS 350
#define ADV_REVEAL_CRACK_MS 500    // lid front edge lifted a little
#define ADV_REVEAL_HALF_MS 600     // lid half open, seen from the front
#define ADV_REVEAL_OPEN_MS 720     // lid upright and the item starts to pop (the pop sound is tied to it)
#define ADV_REVEAL_SWING_MS 800    // lid leans back to its peak
#define ADV_REVEAL_SETTLE_MS 950   // lid at rest
#define ADV_REVEAL_POP_MS 1500
#define ADV_REVEAL_HOLD_MS 700
#define ADV_REVEAL_SKIP_AFTER_MS 150
#define ADV_REVEAL_CRACK_DEG 16
#define ADV_REVEAL_HALF_DEG 45
#define ADV_REVEAL_UPRIGHT_DEG 90
#define ADV_REVEAL_LID_PEAK_DEG 110
#define ADV_REVEAL_LID_REST_DEG 105

enum : uint8_t { ADV_REVEAL_CLOSED = 0, ADV_REVEAL_OPENING, ADV_REVEAL_POP, ADV_REVEAL_SETTLED };

inline uint8_t adventureRevealStage(uint32_t elapsedMs) {
  if (elapsedMs < ADV_REVEAL_CLOSED_MS) return ADV_REVEAL_CLOSED;
  if (elapsedMs < ADV_REVEAL_OPEN_MS) return ADV_REVEAL_OPENING;
  if (elapsedMs < ADV_REVEAL_POP_MS) return ADV_REVEAL_POP;
  return ADV_REVEAL_SETTLED;
}

// Lid angle in degrees, linear between the keyframes: closed, crack, half open, upright, peak
// (leaning back), rest.
inline uint8_t adventureRevealLid(uint32_t t) {
  static const uint16_t MS[6] = { ADV_REVEAL_CLOSED_MS, ADV_REVEAL_CRACK_MS, ADV_REVEAL_HALF_MS, ADV_REVEAL_OPEN_MS,
                                  ADV_REVEAL_SWING_MS, ADV_REVEAL_SETTLE_MS };
  static const uint8_t DEG[6] = { 0, ADV_REVEAL_CRACK_DEG, ADV_REVEAL_HALF_DEG, ADV_REVEAL_UPRIGHT_DEG,
                                  ADV_REVEAL_LID_PEAK_DEG, ADV_REVEAL_LID_REST_DEG };
  if (t <= MS[0]) return 0;
  for (int i = 1; i < 6; i++) {
    if (t >= MS[i]) continue;
    int a = DEG[i - 1], b = DEG[i];
    return (uint8_t)(a + (b - a) * (int)(t - MS[i - 1]) / (MS[i] - MS[i - 1]));
  }
  return ADV_REVEAL_LID_REST_DEG;
}

// Size of the popping item in permille (0 before the pop, a 1150 overshoot, then 1000).
inline uint16_t adventureRevealPop(uint32_t elapsedMs) {
  if (elapsedMs < ADV_REVEAL_OPEN_MS) return 0;
  uint32_t t = elapsedMs - ADV_REVEAL_OPEN_MS;  // 0..700 is the pop phase
  if (t < 400) return (uint16_t)(1150UL * t / 400UL);
  if (t < 700) return (uint16_t)(1150UL - 150UL * (t - 400UL) / 300UL);
  return 1000;
}

inline bool adventureRevealDone(uint32_t elapsedMs) {
  return elapsedMs >= ADV_REVEAL_POP_MS + ADV_REVEAL_HOLD_MS;
}
inline bool adventureRevealSkippable(uint32_t elapsedMs) {
  return elapsedMs >= ADV_REVEAL_SKIP_AFTER_MS;
}

// ---- layout ----
// Reveal chest geometry for one frame. Lives here because the Arduino builder puts its
// generated prototypes above any struct defined in the .ino.
struct ChestPose {
  int x, y, s;
  int hy, fy, in, band;  // hinge y, lid front edge y, front inset per side, front band height (px)
  bool outer;            // the lid still shows its outer (top and front) face
  int deg;
  int lh, lt, lk;        // swung-back lid: height above the hinge, top band thickness, top inset per side (px)
  bool lidFront;         // the lid's front face is still seen above its inner face
};

// Badge: an untilted rounded tab nested into the left edge. Its outer side lies off screen (x < 0)
// and the round bezel hides it, so only the inner corners show. Content is centred on
// ADV_BADGE_CX with at least ADV_BADGE_MARGIN px to the border.
static const UiRect ADV_BADGE_TAB = { -24, 94, 124, 92 };
#define ADV_BADGE_RADIUS 12
#define ADV_BADGE_CX 58          // horizontal middle of the content (centre of the part left of the bezel curve)
#define ADV_BADGE_MARGIN 8
#define ADV_BADGE_ICON_CY 129    // compass / ring centre
#define ADV_BADGE_CHEST_Y 110    // chest top-left y (the chest is 42 x 36 at scale 3, x = centre - 21)
#define ADV_BADGE_TEXT_TOP 158   // top of the text row (size 2: 14 px, size 1: 8 px)
#define ADV_BADGE_TEXT_MAX_W 64  // widest text drawn (px); size 2 only when it fits, else size 1

// Touch target: the tab plus a margin. While a call-to-action button (evolve, farewell, runaway)
// is on screen, the lower part is cut off so those buttons (y >= 172) keep their touches.
static const UiRect ADV_BADGE_HIT = { 0, 84, 108, 126 };
#define ADV_BADGE_HIT_CTA_H 88  // (cut so y stays above 172)

inline bool advBadgeHit(int x, int y, bool ctaShown) {
  UiRect r = ADV_BADGE_HIT;
  if (ctaShown) r.h = ADV_BADGE_HIT_CTA_H;
  return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h;
}

// Text size for the badge label: 2 when its width fits ADV_BADGE_TEXT_MAX_W, else 1.
inline uint8_t advBadgeTextSize(int chars) {
  return chars * 12 <= ADV_BADGE_TEXT_MAX_W ? 2 : 1;
}

// True when the point lies inside the round panel with the given margin.
inline bool advInsideCircle(int x, int y, int r) {
  int dx = x - 233, dy = y - 233;
  return dx * dx + dy * dy <= r * r;
}

// Page element rows (shared by drawing and touch handling). Everything stays inside the
// circle of radius 228 around (233, 233) and above the pager dots (y 372).
enum : uint8_t { ADV_D_NAME = 0, ADV_D_FINDS, ADV_D_CHIP0, ADV_D_CHIP1, ADV_D_CHIP2, ADV_D_GO, ADV_D_LUCK, ADV_D_HINT, ADV_D_COUNT };
static const UiRect ADV_RECTS_DEST[ADV_D_COUNT] = {
  { 133, 34, 200, 34 },   // place name ribbon
  { 93, 80, 280, 48 },    // find icons
  { 66, 142, 104, 60 },   // chips
  { 181, 142, 104, 60 },
  { 296, 142, 104, 60 },
  { 133, 218, 200, 60 },  // GO
  { 83, 290, 300, 26 },   // luck: stars and why
  { 83, 326, 300, 26 },   // walk bonus, or why GO is disabled
};

enum : uint8_t { ADV_T_NAME = 0, ADV_T_TIME, ADV_T_PATH, ADV_T_WALK, ADV_T_CLAIM, ADV_T_NOTE, ADV_T_COUNT };
static const UiRect ADV_RECTS_TRIP[ADV_T_COUNT] = {
  { 133, 34, 200, 34 },   // place name ribbon
  { 143, 78, 180, 44 },   // time left
  { 70, 138, 326, 64 },   // path with the pet marker
  { 93, 214, 280, 26 },   // walk bonus line
  { 133, 252, 200, 60 },  // CLAIM (ready only)
  { 83, 322, 300, 26 },   // note under CLAIM
};

// Postcard plate of the TRIP page, below the walk bonus line. It takes the place of CLAIM and its
// note, so it is only drawn while the trip is away. The last two lines of the story at text size 2
// (newest in ink, the one before it muted); a line that does not fit two lines falls back to size 1.
static const UiRect ADV_POSTCARD_TRIP = { 70, 252, 326, 96 };
#define ADV_POSTCARD_TRIP_TEXT_W 306  // text width inside the plate (10 px padding each side)
#define ADV_POSTCARD_LINES 2          // a sentence wraps to at most two lines
#define ADV_POSTCARD_SHOWN 2          // lines on the TRIP page
#define ADV_POSTCARD_GAP 6
// Characters per line for a text width at a size (6 px per size step).
inline uint8_t advPostcardCols(int textWidthPx, uint8_t size) { return (uint8_t)(textWidthPx / (6 * size)); }

enum : uint8_t { ADV_B_TITLE = 0, ADV_B_TILE0, ADV_B_TILE1, ADV_B_TILE2, ADV_B_TILE3, ADV_B_COUNT };
static const UiRect ADV_RECTS_BAG[ADV_B_COUNT] = {
  { 133, 34, 200, 34 },   // title
  { 62, 88, 168, 92 },    // snack, energy / care, train
  { 236, 88, 168, 92 },
  { 62, 188, 168, 92 },
  { 236, 188, 168, 92 },
};

enum : uint8_t {
  ADV_J_TITLE = 0, ADV_J_TODAY, ADV_J_TOTAL, ADV_J_RANK, ADV_J_BONUS,
  ADV_J_GOAL0, ADV_J_GOAL1, ADV_J_GOAL2, ADV_J_SEALS, ADV_J_SEAL0, ADV_J_SEAL1, ADV_J_SEAL2, ADV_J_COUNT
};
static const UiRect ADV_RECTS_JOURNAL[ADV_J_COUNT] = {
  { 133, 30, 200, 26 },   // title
  { 80, 70, 148, 42 },    // steps today
  { 238, 70, 148, 42 },   // steps total
  { 103, 120, 260, 20 },  // trail rank
  { 73, 144, 320, 12 },   // shiny luck and catch bonus
  { 70, 164, 326, 28 },   // daily step goals
  { 70, 198, 326, 28 },
  { 70, 232, 326, 28 },
  { 133, 272, 200, 12 },  // seals label
  { 82, 288, 94, 36 },    // coast, volcano, forest
  { 186, 288, 94, 36 },
  { 290, 288, 94, 36 },
};

// Claim reveal (full-screen): title ribbon, the popping item, the chest and the label.
enum : uint8_t { ADV_R_TITLE = 0, ADV_R_ITEM, ADV_R_CHEST, ADV_R_LABEL, ADV_R_COUNT };
static const UiRect ADV_RECTS_REVEAL[ADV_R_COUNT] = {
  { 124, 34, 218, 34 },   // site name, or the walk bonus title
  { 173, 76, 120, 108 },  // the item pops up here
  { 184, 200, 98, 84 },   // chest at scale 7 (14 x 12 units)
  { 83, 300, 300, 30 },   // what was found
};
#define ADV_REVEAL_CHEST_SCALE 7
// The postcard screen that opens the reveal: the whole story (up to five sentences) on one plate.
static const UiRect ADV_POSTCARD_REVEAL = { 70, 80, 326, 214 };
#define ADV_POSTCARD_REVEAL_TEXT_X 24   // text starts this far into the plate (after the bullet)
#define ADV_POSTCARD_REVEAL_TEXT_W 292  // from there to 10 px before the right edge
#define ADV_POSTCARD_REVEAL_HEAD_H 32   // heading and rule above the text
#define ADV_POSTCARD_REVEAL_FOOT 6      // padding under the text
// Line step and gap between sentences: size 2 is tight so that five two-line sentences still fit.
inline int advRevealLineH(uint8_t size) { return size == 2 ? 16 : 10; }
inline int advRevealGap(uint8_t size) { return size == 2 ? 4 : 8; }

// Pager row (the settings/picker pager): previous / close / next.
static const UiRect ADV_NAV_PREV = { 126, 392, 56, 44 };
static const UiRect ADV_NAV_CLOSE = { 190, 392, 86, 44 };
static const UiRect ADV_NAV_NEXT = { 284, 392, 56, 44 };
#define ADV_DOTS_Y 372

// Largest text size (2 or 1) at which `chars` characters (6 px per size step) fit in widthPx.
inline uint8_t advFitSize(int chars, int widthPx) {
  return chars * 12 <= widthPx ? 2 : 1;
}
