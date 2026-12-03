#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "dayphase.h"
#include "dex.h"
#include "i18n.h"
#include "pet.h"
#include "scene_residents.h"

// Pure logic of the Adventure story and luck (no hardware): the luck odds, the fit of a pet
// to a site, and a short story that is derived from one 32-bit seed per trip, so a restart
// shows the same lines and no event list has to be saved. Text lives in the i18n tables as
// sentence templates with at most one noun slot.

#define ADV_BIOME_COAST 1
#define ADV_BIOME_FOREST 2
#define ADV_BIOME_VOLCANO 3

inline uint8_t adventureSiteBiome(uint8_t site) {
  return site == EXP_SITE_VOLCANO ? ADV_BIOME_VOLCANO : site == EXP_SITE_FOREST ? ADV_BIOME_FOREST : ADV_BIOME_COAST;
}

// ---- luck ----
// Chance in percentage points (0..99) that a trip brings one extra supply (the lucky find).
// Every number lives in this block so it can be tuned on the board.
static const uint8_t ADV_LUCK_BASE[3] = { 6, 10, 14 };  // 15 / 30 / 60 min
#define ADV_LUCK_FIT_BONUS 10    // the pet's type suits the site
#define ADV_LUCK_TIME_BONUS 5    // the trip starts in the site's favoured time of day
static const uint8_t ADV_LUCK_MOOD[3] = { 0, 3, 6 };   // by mood tier, the tiers of Pet::expeditionTrainingChance
#define ADV_LUCK_CAP 35
static const uint8_t ADV_STAR_MIN[3] = { 8, 16, 25 };  // percent needed for 1, 2 and 3 stars

// Types that suit a site (coast, volcano, forest).
static const uint8_t ADV_FIT_TYPES[3][2] = {
  { TYPE_WATER, TYPE_FLYING }, { TYPE_FIRE, TYPE_DRAGON }, { TYPE_GRASS, TYPE_BUG },
};
// Favoured start hours [from, to) per site; forest wraps over midnight.
static const uint8_t ADV_FAV_FROM[3] = { 6, 18, 22 };
static const uint8_t ADV_FAV_TO[3] = { 18, 22, 6 };

inline uint8_t adventureMinutesIndex(uint8_t minutes) {
  return minutes == 15 ? 0 : minutes == 30 ? 1 : minutes == 60 ? 2 : 0xFF;
}

inline bool adventureTypeFits(uint8_t site, uint8_t type1, uint8_t type2) {
  if (site >= EXPEDITION_SITE_COUNT) return false;
  for (uint8_t i = 0; i < 2; i++) {
    uint8_t t = ADV_FIT_TYPES[site][i];
    if (t == type1 || t == type2) return true;
  }
  return false;
}

inline bool adventureTimeFavoured(uint8_t site, int hour) {
  if (site >= EXPEDITION_SITE_COUNT) return false;
  uint8_t from = ADV_FAV_FROM[site], to = ADV_FAV_TO[site];
  return from < to ? (hour >= from && hour < to) : (hour >= from || hour < to);
}

struct AdvLuck {
  uint8_t percent;  // 0..ADV_LUCK_CAP
  uint8_t stars;    // 0..3 for the UI
  bool fit;
  bool time;
};

inline uint8_t adventureLuckStars(uint8_t percent) {
  uint8_t s = 0;
  for (uint8_t i = 0; i < 3; i++)
    if (percent >= ADV_STAR_MIN[i]) s = (uint8_t)(i + 1);
  return s;
}

// moodTier: 0 none, 1 good, 2 great (Pet::expeditionMoodTier).
inline AdvLuck adventureLuck(uint8_t site, uint8_t minutes, uint8_t type1, uint8_t type2, int startHour, uint8_t moodTier) {
  AdvLuck l = { 0, 0, false, false };
  uint8_t mi = adventureMinutesIndex(minutes);
  if (mi == 0xFF || site >= EXPEDITION_SITE_COUNT) return l;
  l.fit = adventureTypeFits(site, type1, type2);
  l.time = adventureTimeFavoured(site, startHour);
  uint16_t p = ADV_LUCK_BASE[mi] + (l.fit ? ADV_LUCK_FIT_BONUS : 0) + (l.time ? ADV_LUCK_TIME_BONUS : 0) +
               ADV_LUCK_MOOD[moodTier > 2 ? 2 : moodTier];
  l.percent = (uint8_t)(p > ADV_LUCK_CAP ? ADV_LUCK_CAP : p);
  l.stars = adventureLuckStars(l.percent);
  return l;
}

// The luck of a trip that would start now with this pet (the destination page and Pet::startExpedition).
inline AdvLuck adventureLuckForPet(const Pet &p, uint8_t site, uint8_t minutes, uint32_t epoch) {
  int16_t id = p.speciesId;
  const DexEntry &d = DEX_TBL[id > 0 && id <= DEX_COUNT ? id : 0];
  return adventureLuck(site, minutes, d.type1, d.type2, sceneHourFromEpoch(epoch), p.expeditionMoodTier());
}

// What a trip remembers from its start (saved in "exfit", so evolving mid-trip changes nothing):
// bits 0-1 luck stars, bit 2 good fit, bit 3 favoured time, bits 4-6 personality (PERS_*).
inline uint8_t adventureFitPack(const AdvLuck &l, uint8_t personality) {
  return (uint8_t)((l.stars & 3) | (l.fit ? 4 : 0) | (l.time ? 8 : 0) | ((personality & 7) << 4));
}
inline uint8_t adventureFitStars(uint8_t fit) { return fit & 3; }
inline bool adventureFitGood(uint8_t fit) { return fit & 4; }
inline bool adventureFitTime(uint8_t fit) { return fit & 8; }
inline uint8_t adventureFitPersonality(uint8_t fit) {
  uint8_t p = (fit >> 4) & 7;
  return p > PERS_LAZY ? (uint8_t)PERS_BALANCED : p;
}

// ---- random numbers ----
// A tiny splitmix-style generator: the same seed always gives the same sequence.
struct AdvRng {
  uint32_t s;
  explicit AdvRng(uint32_t seed) : s(seed) {}
  uint32_t next() {
    s += 0x9E3779B9UL;
    uint32_t z = s;
    z = (z ^ (z >> 16)) * 0x85EBCA6BUL;
    z = (z ^ (z >> 13)) * 0xC2B2AE35UL;
    return z ^ (z >> 16);
  }
  uint32_t below(uint32_t n) { return n ? next() % n : 0; }
};

// ---- the story ----
#define ADV_EVENT_MAX 5
#define ADV_ROUTE_POINTS 5
#define ADV_ROUTE_SPAN 28        // seeded waypoint heights 0..28 (px, the TRIP page adds its own base)
#define ADV_RARE_ONE_IN 15       // about one trip in 15 has a rare moment
#define ADV_ARCS_PER_SITE 3

enum : uint8_t {
  ADV_EV_START = 0, ADV_EV_SCENERY, ADV_EV_SIGHT, ADV_EV_PERSONALITY, ADV_EV_WEATHER, ADV_EV_MISHAP,
  ADV_EV_ARC_SETUP, ADV_EV_ARC_PAYOFF, ADV_EV_LUCKY, ADV_EV_RARE, ADV_EV_NONE = 0xFF
};
enum : uint8_t { ADV_SLOT_NONE = 0, ADV_SLOT_NOUN, ADV_SLOT_MON, ADV_SLOT_ITEM };

// Layout of the story strings, from S_ADV_STORY0 on; the counts are the contract with i18n.cpp.
enum : uint16_t {
  ADV_G_START = S_ADV_STORY0,       // 3 per site
  ADV_G_SCENE = ADV_G_START + 9,    // 4 per site
  ADV_G_AT = ADV_G_SCENE + 12,      // 4 templates with a spot
  ADV_G_SPOT = ADV_G_AT + 4,        // 6 per site
  ADV_G_FIND = ADV_G_SPOT + 18,     // 3 templates with a thing
  ADV_G_THING = ADV_G_FIND + 3,     // 6 per site
  ADV_G_SEE = ADV_G_THING + 18,     // 4 templates with a resident
  ADV_G_PERS = ADV_G_SEE + 4,       // 3 per personality
  ADV_G_WEATHER = ADV_G_PERS + 15,  // 2 per weather
  ADV_G_MISH = ADV_G_WEATHER + 8,   // 3 per site
  ADV_G_ARC = ADV_G_MISH + 9,       // 18: (site * 3 + arc) * 2 + setup/payoff
  ADV_G_RARE_LEG = ADV_G_ARC + 18,
  ADV_G_RARE_SHINY = ADV_G_RARE_LEG + 1,
  ADV_G_LUCKY = ADV_G_RARE_SHINY + 1,  // 2 templates with the item
  ADV_G_OPEN_WX = ADV_G_LUCKY + 2,     // 16 openers: weather * 4 + day phase
  ADV_G_OPEN_PERS = ADV_G_OPEN_WX + 16,  // 2 interjections per personality
  ADV_G_TAIL = ADV_G_OPEN_PERS + 10,   // 3 reactions per personality
  ADV_G_END = ADV_G_TAIL + 15
};
static_assert((int)ADV_G_END == (int)STR_COUNT, "story string layout does not match the string table");

// Text width of the TRIP plate at size 2 (adventure_ui.h: advPostcardCols). Openers and tails are only
// chosen when the English line still fits two lines of this width, so the story never depends on the language.
#define ADV_FIT_COLS 25
#define ADV_FIT_MON "Wigglytuff"  // as long as the longest English species name

// Everything the story depends on besides the seed. It is rebuilt from the saved trip fields.
struct AdvContext {
  uint8_t site;
  uint8_t minutes;
  uint8_t startHour;    // RTC hour when the trip started
  uint8_t personality;  // PERS_* at the start
  bool fit;             // the pet's type suits the site
  uint8_t luckyItem;    // ExpeditionItem or EXP_ITEM_NONE
  uint16_t petDex;      // never shown as a sighted resident
};

struct AdvEvent {
  uint16_t sec;       // seconds after the start of the trip
  uint16_t text;      // StrId of the core sentence template
  uint16_t opener;    // StrId of an optional sentence in front of the core, 0 = none
  uint16_t tail;      // StrId of an optional sentence after the core, 0 = none
  uint16_t slot;      // StrId of the noun, a dex number or an ExpeditionItem, by slotKind
  uint8_t kind;       // ADV_EV_*
  uint8_t slotKind;   // ADV_SLOT_*
};

struct AdvStory {
  uint8_t count;
  AdvEvent ev[ADV_EVENT_MAX];
  uint8_t wayY[ADV_ROUTE_POINTS];  // seeded heights of the route waypoints, 0..ADV_ROUTE_SPAN
};

// Legendary glimpses per site (rare moment, flavour only).
static const uint16_t ADV_LEGEND[3][3] = {
  { 245, 249, 382 },  // coast: Suicune, Lugia, Kyogre
  { 244, 146, 383 },  // volcano: Entei, Moltres, Groudon
  { 251, 243, 385 },  // forest: Celebi, Raikou, Jirachi
};

// Seed of the background resident while away: the first sighting names the resident that is drawn.
inline uint32_t adventureResidentSeed(uint32_t tripSeed) { return (tripSeed >> 7) ^ 0x5BD1E995UL; }

// ---- word wrap ----
// Greedy word wrap of `text` to `cols` characters into at most `maxLines` lines of ADV_LINE_MAX
// bytes each. Returns the number of lines needed; more than maxLines means it does not fit
// (the lines written are then cut off).
#define ADV_LINE_MAX 56
inline uint8_t adventureWrap(const char *text, uint8_t cols, uint8_t maxLines, char lines[][ADV_LINE_MAX]) {
  if (cols == 0 || cols >= ADV_LINE_MAX) cols = ADV_LINE_MAX - 1;
  uint8_t count = 0, len = 0;
  char cur[ADV_LINE_MAX];
  cur[0] = 0;
  const char *p = text;
  auto flush = [&]() {
    if (count < maxLines) { memcpy(lines[count], cur, len); lines[count][len] = 0; }
    count++;
    len = 0;
    cur[0] = 0;
  };
  while (*p) {
    while (*p == ' ') p++;
    const char *w = p;
    while (*p && *p != ' ') p++;
    size_t wl = (size_t)(p - w);
    if (!wl) break;
    while (wl > cols) {  // a word longer than a line is cut
      if (len) flush();
      memcpy(cur, w, cols);
      len = cols;
      flush();
      w += cols;
      wl -= cols;
    }
    if (len && len + 1 + wl > cols) flush();
    if (len) cur[len++] = ' ';
    memcpy(cur + len, w, wl);
    len = (uint8_t)(len + wl);
    cur[len] = 0;
  }
  if (len || count == 0) flush();
  return count;
}

inline uint8_t advNthFree(const uint8_t *kind, uint8_t n, uint8_t k) {
  for (uint8_t i = 1; i < n; i++) {
    if (kind[i] != ADV_EV_NONE) continue;
    if (k == 0) return i;
    k--;
  }
  return 0;
}

inline uint16_t advResident(uint8_t site, int hour, uint32_t seed, uint16_t petDex) {
  return residentPick(adventureSiteBiome(site), isVisualNight(hour, false), seed, petDex, nullptr, nullptr);
}

inline bool advUnique(const AdvStory *s, uint8_t upTo, uint16_t text, uint16_t slot) {
  for (uint8_t i = 0; i < upTo; i++)
    if (s->ev[i].text == text && s->ev[i].slot == slot) return false;
  return true;
}

// The pieces of a line in one language, joined by single spaces, each piece starting with a capital.
inline void advCompose(const char *opener, const char *core, const char *tail, char *buf, size_t n) {
  size_t len = 0;
  const char *parts[3] = { opener, core, tail };
  buf[0] = 0;
  for (uint8_t i = 0; i < 3; i++) {
    if (!parts[i] || !parts[i][0]) continue;
    size_t start = len ? len + 1 : 0;
    snprintf(buf + len, n - len, "%s%s", len ? " " : "", parts[i]);
    if (buf[start] >= 'a' && buf[start] <= 'z') buf[start] = (char)(buf[start] - 'a' + 'A');
    len = strlen(buf);
  }
}

inline const char *advSlotText(Lang lang, uint8_t slotKind, uint16_t slot, bool english) {
  if (slotKind == ADV_SLOT_NOUN) return TL(lang, (StrId)slot);
  if (slotKind == ADV_SLOT_MON) return english ? ADV_FIT_MON : dexName((int16_t)slot);
  if (slotKind == ADV_SLOT_ITEM) return TL(lang, (StrId)(S_ITEM_SNACK + (slot < EXP_ITEM_COUNT ? slot : 0)));
  return "";
}

// Does opener + core + tail fit two lines of the TRIP plate at size 2? Judged on the English text.
inline bool advLineFits(const AdvEvent &e) {
  char core[96], line[200], wrapped[3][ADV_LINE_MAX];
  snprintf(core, sizeof(core), TL(LANG_EN, (StrId)e.text), advSlotText(LANG_EN, e.slotKind, e.slot, true));
  advCompose(e.opener ? TL(LANG_EN, (StrId)e.opener) : "", core, e.tail ? TL(LANG_EN, (StrId)e.tail) : "", line, sizeof(line));
  return adventureWrap(line, ADV_FIT_COLS, 2, wrapped) <= 2;
}

// Roughly a fifth of the lines get a short sentence in front (weather and time of day, or the pet's
// interjection) and a reaction after finds, sightings and mishaps, when the whole line still fits and none repeats in the story.
inline void advDecorate(AdvStory *s, uint8_t i, AdvRng &r, uint8_t weather, uint8_t personality, uint8_t hour) {
  AdvEvent &e = s->ev[i];
  const uint32_t rollOpen = r.below(100), pick = r.below(2), pick2 = r.below(2);
  const bool canOpen = e.kind == ADV_EV_START || e.kind == ADV_EV_SCENERY || e.kind == ADV_EV_SIGHT ||
                       e.kind == ADV_EV_MISHAP || e.kind == ADV_EV_PERSONALITY;
  // a reaction only follows something the pet does or meets: a find or a spot, a sighting, a mishap
  const bool canTail = (e.kind == ADV_EV_SCENERY && e.slotKind == ADV_SLOT_NOUN) || e.kind == ADV_EV_SIGHT || e.kind == ADV_EV_MISHAP;
  auto used = [&](uint16_t id) {
    for (uint8_t k = 0; k < i; k++)
      if (s->ev[k].opener == id || s->ev[k].tail == id) return true;
    return false;
  };
  auto addTail = [&]() {
    if (!canTail) return;
    uint16_t id = (uint16_t)(ADV_G_TAIL + personality * 3 + (pick2 == 0 ? 0 : e.kind == ADV_EV_MISHAP ? 2 : 1));
    if (used(id)) return;
    e.tail = id;
    if (!advLineFits(e)) e.tail = 0;
  };
  auto addOpener = [&]() {
    if (!canOpen || rollOpen >= 75) return;
    uint16_t id = pick == 0 ? (uint16_t)(ADV_G_OPEN_WX + weather * 4 + dayPhaseFromHour(hour))
                            : (uint16_t)(ADV_G_OPEN_PERS + personality * 2 + pick2);
    if (used(id)) return;
    e.opener = id;
    if (!advLineFits(e)) e.opener = 0;
  };
  // tails are scarcer (few lines qualify), so they get the first try at the little room a line has
  addTail();
  addOpener();
}

inline void adventureStory(uint32_t seed, const AdvContext &c, AdvStory *out) {
  memset(out, 0, sizeof(*out));
  AdvRng r(seed);
  const uint8_t site = c.site < EXPEDITION_SITE_COUNT ? c.site : 0;
  const uint8_t mins = c.minutes == 30 || c.minutes == 60 ? c.minutes : 15;
  const uint8_t pers = c.personality > PERS_LAZY ? (uint8_t)PERS_BALANCED : c.personality;
  const uint16_t total = (uint16_t)(mins * 60U);
  const uint8_t n = mins >= 60 ? 5 : mins >= 30 ? 4 : 3;
  out->count = n;
  for (uint8_t i = 0; i < ADV_ROUTE_POINTS; i++) out->wayY[i] = (uint8_t)r.below(ADV_ROUTE_SPAN + 1);
  const uint8_t weather = (uint8_t)r.below(4);
  const bool rare = r.below(ADV_RARE_ONE_IN) == 0;
  const uint8_t rareVariant = (uint8_t)r.below(2);
  const bool lucky = c.luckyItem < EXP_ITEM_COUNT;

  // which kind sits in which slot
  uint8_t kind[ADV_EVENT_MAX];
  memset(kind, ADV_EV_NONE, sizeof(kind));
  kind[0] = ADV_EV_START;
  uint8_t freeN = (uint8_t)(n - 1), arc = 0;
  if (lucky) { kind[advNthFree(kind, n, (uint8_t)r.below(freeN))] = ADV_EV_LUCKY; freeN--; }
  if (rare && freeN > 0) { kind[advNthFree(kind, n, (uint8_t)r.below(freeN))] = ADV_EV_RARE; freeN--; }
  if (mins >= 30 && freeN >= 2 && r.below(100) < (mins >= 60 ? 60U : 45U)) {
    arc = (uint8_t)r.below(ADV_ARCS_PER_SITE);
    uint8_t a = (uint8_t)r.below(freeN), b = (uint8_t)r.below(freeN - 1);
    if (b >= a) b++;
    uint8_t lo = a < b ? a : b, hi = a < b ? b : a;
    uint8_t slotLo = advNthFree(kind, n, lo), slotHi = advNthFree(kind, n, hi);
    kind[slotLo] = ADV_EV_ARC_SETUP;
    kind[slotHi] = ADV_EV_ARC_PAYOFF;
    freeN = (uint8_t)(freeN - 2);
  }
  bool weatherUsed = false, persUsed = false, mishapUsed = false;
  uint8_t sights = 0;
  for (uint8_t i = 1; i < n; i++) {
    if (kind[i] != ADV_EV_NONE) continue;
    uint32_t roll = r.below(100);
    uint8_t k = ADV_EV_SCENERY;
    if (roll >= 35 && roll < 55 && sights < 2) { k = ADV_EV_SIGHT; sights++; }
    else if (roll >= 55 && roll < 70 && !persUsed) { k = ADV_EV_PERSONALITY; persUsed = true; }
    else if (roll >= 70 && roll < 82 && !weatherUsed) { k = ADV_EV_WEATHER; weatherUsed = true; }
    else if (roll >= 82 && !mishapUsed) { k = ADV_EV_MISHAP; mishapUsed = true; }
    kind[i] = k;
  }

  // moments: the start line at GO (so the TRIP page is never empty), the first other one a minute or two
  // in, the rest one per equal slot with seeded jitter, the last at least a minute before the end
  const uint16_t span1 = (uint16_t)(total - 60);
  uint16_t base = 0, slotW = 0;
  uint8_t sightIdx = 0;
  uint16_t sightDex[2] = { 0, 0 };
  for (uint8_t i = 0; i < n; i++) {
    AdvEvent &e = out->ev[i];
    e.kind = kind[i];
    if (i == 0) {
      e.sec = 0;
    } else if (i == 1) {
      e.sec = (uint16_t)(60 + r.below(61));
      base = (uint16_t)(e.sec + 45);
      slotW = (uint16_t)((span1 - base) / (n - 2));
    } else {
      e.sec = (uint16_t)(base + (i - 2) * slotW + slotW * 15U / 100U + r.below(slotW * 70U / 100U));
    }
    const int hour = (c.startHour + e.sec / 3600U) % 24;
    if (e.kind == ADV_EV_START) {
      e.text = (uint16_t)(ADV_G_START + site * 3 + r.below(3));
    } else if (e.kind == ADV_EV_WEATHER) {
      e.text = (uint16_t)(ADV_G_WEATHER + weather * 2 + r.below(2));
    } else if (e.kind == ADV_EV_PERSONALITY) {
      e.text = (uint16_t)(ADV_G_PERS + pers * 3 + r.below(3));
    } else if (e.kind == ADV_EV_MISHAP) {
      e.text = (uint16_t)(ADV_G_MISH + site * 3 + r.below(3));
    } else if (e.kind == ADV_EV_ARC_SETUP || e.kind == ADV_EV_ARC_PAYOFF) {
      e.text = (uint16_t)(ADV_G_ARC + (site * ADV_ARCS_PER_SITE + arc) * 2 + (e.kind == ADV_EV_ARC_PAYOFF ? 1 : 0));
    } else if (e.kind == ADV_EV_LUCKY) {
      e.text = (uint16_t)(ADV_G_LUCKY + r.below(2));
      e.slotKind = ADV_SLOT_ITEM;
      e.slot = c.luckyItem;
    } else if (e.kind == ADV_EV_RARE) {
      uint16_t dex = 0;
      if (rareVariant == 1) dex = advResident(site, hour, adventureResidentSeed(seed) + 7, c.petDex);
      if (dex) {
        e.text = ADV_G_RARE_SHINY;
      } else {
        dex = ADV_LEGEND[site][r.below(3)];
        if (dex == c.petDex) dex = ADV_LEGEND[site][(dex == ADV_LEGEND[site][0]) ? 1 : 0];
        e.text = ADV_G_RARE_LEG;
      }
      e.slotKind = ADV_SLOT_MON;
      e.slot = dex;
    } else if (e.kind == ADV_EV_SIGHT) {
      uint16_t dex = 0;
      for (uint8_t k = 0; k < 3 && !dex; k++) {
        uint16_t d = advResident(site, hour, adventureResidentSeed(seed) + k, c.petDex);
        if (d && (sightIdx == 0 || d != sightDex[0])) dex = d;
      }
      if (dex) {
        sightDex[sightIdx < 2 ? sightIdx : 1] = dex;
        sightIdx++;
        e.text = (uint16_t)(ADV_G_SEE + r.below(4));
        e.slotKind = ADV_SLOT_MON;
        e.slot = dex;
      } else {
        e.kind = ADV_EV_SCENERY;
      }
    }
    if (e.kind == ADV_EV_SCENERY) {
      for (uint8_t tries = 0; tries < 8; tries++) {
        uint32_t sub = r.below(10);
        e.slotKind = ADV_SLOT_NONE;
        e.slot = 0;
        if (sub < 3) {
          e.text = (uint16_t)(ADV_G_SCENE + site * 4 + r.below(4));
        } else if (sub < 5) {
          e.text = (uint16_t)(ADV_G_AT + r.below(4));
          e.slotKind = ADV_SLOT_NOUN;
          e.slot = (uint16_t)(ADV_G_SPOT + site * 6 + r.below(6));
        } else {
          e.text = (uint16_t)(ADV_G_FIND + r.below(3));
          e.slotKind = ADV_SLOT_NOUN;
          e.slot = (uint16_t)(ADV_G_THING + site * 6 + r.below(6));
        }
        if (advUnique(out, i, e.text, e.slot)) break;
      }
    }
    advDecorate(out, i, r, weather, pers, (uint8_t)hour);
  }
}

// Number of events that have happened after elapsedSec seconds of the trip.
inline uint8_t adventureStoryDue(const AdvStory &s, uint32_t elapsedSec) {
  uint8_t n = 0;
  while (n < s.count && s.ev[n].sec <= elapsedSec) n++;
  return n;
}

// Position of an event mark along the route, 0..1000.
inline uint16_t adventureMarkPermille(const AdvEvent &e, uint8_t minutes) {
  uint32_t total = (uint32_t)minutes * 60UL;
  if (!total) return 0;
  uint32_t p = (uint32_t)e.sec * 1000UL / total;
  return (uint16_t)(p > 1000 ? 1000 : p);
}

// One line of the story in the active language: the optional opener, the core sentence, the optional tail.
inline void adventureEventText(const AdvEvent &e, char *buf, size_t n) {
  if (!n) return;
  char core[96];
  snprintf(core, sizeof(core), T((StrId)e.text), advSlotText(gLang, e.slotKind, e.slot, false));
  advCompose(e.opener ? T((StrId)e.opener) : "", core, e.tail ? T((StrId)e.tail) : "", buf, n);
}

// Context of the running trip from the saved fields.
inline AdvContext adventureContext(const Pet &p) {
  AdvContext c;
  uint32_t start = p.expeditionEndEpoch > (uint32_t)p.expeditionMinutes * 60UL
                       ? p.expeditionEndEpoch - (uint32_t)p.expeditionMinutes * 60UL : 0;
  c.site = p.expeditionSite < EXPEDITION_SITE_COUNT ? p.expeditionSite : (uint8_t)EXP_SITE_COAST;
  c.minutes = p.expeditionMinutes;
  c.startHour = (uint8_t)sceneHourFromEpoch(start);
  c.personality = adventureFitPersonality(p.expeditionFit);
  c.fit = adventureFitGood(p.expeditionFit);
  c.luckyItem = p.expeditionLuckyItem;
  c.petDex = p.expeditionMon;
  return c;
}

// A trip started before the story existed (or on a clock-less device) has no seed: no story.
inline bool adventureHasStory(const Pet &p) {
  return p.expeditionEndEpoch != 0 && p.expeditionSeed != 0 && p.expeditionMinutes != 0;
}

inline uint32_t adventureElapsedSec(const Pet &p, uint32_t nowEpoch) {
  uint32_t total = (uint32_t)p.expeditionMinutes * 60UL;
  if (!p.expeditionEndEpoch || nowEpoch >= p.expeditionEndEpoch) return total;
  uint32_t left = p.expeditionEndEpoch - nowEpoch;
  return left >= total ? 0 : total - left;
}
