---
paths:
  - "/TamaPoke.ino"
  - "/*_ui.h"
---

# UI and UX

The screen is a round 466×466 AMOLED operated by a finger. The owner cares about UI and UX as much as about the logic: treat layout and navigation as part of the feature, not as polish afterwards. Before you write any drawing code, find out how the existing screens solve the same problem.

## Layout

- **No overlap, ever.** Before drawing an element, know the bounds of everything around it. Stack rows from the previous row's real height (see `battleResultRows()` and the other `*Rows()` helpers in `nav_ui.h`), not from fixed y values copied from another screen.
- **Design for the worst case**: the longest English string, the largest numbers, and every optional element shown at once (for example a battle result with CAUGHT *and* stat gains *and* an evolution). Screenshot that case, not only the common one.
- **Everything inside the circle.** Use `rectInsideCircle()`; corners of a rectangle that look fine in the middle are cut off near the edge.
- Keep text readable: no text on top of sprites or busy backgrounds without a backing shape, and no smaller text size than similar screens use.

## Reuse and consistency

- Before drawing a control (back control, pager, page dots, swipe chevron, button, badge, header, result row), grep for the existing helper and use it. If a similar element exists, the new one matches it exactly: size, radius, colors, font, text size, spacing and position.
- If you need something new that will appear on more than one screen, make it a shared helper (pure geometry in `nav_ui.h`, drawing in the sketch) instead of a second copy.
- When the owner points at a reference ("make it look like X", a screenshot), reuse X's drawing code and constants, then compare your screenshot with X side by side before you report it done.

## Navigation

- Every screen has a visible way out, and the same gesture means the same thing everywhere (see the back-target helpers in `nav_ui.h`).
- Every working swipe shows its chevron. Chevrons sit at the edge where the other content lives and point **outward** to that edge, never along the finger (the rule and helpers are in the `swipe hints` section of `nav_ui.h`).
- A new screen or gesture also updates the in-game guide (`help_guide.h`).

## Touch

- Tap targets are at least as large as the existing buttons on similar screens, with hit zones that match what is drawn (see the `*Hit()` helpers). Keep targets away from the edge where the circle cuts them off.
- Every tap gives visible feedback (state change, highlight or sound); a tap that seems to do nothing is a bug.

## Checking

- Screenshot every changed screen state with the emulator (`emulator` skill), including the worst case above, and look at the images yourself before reporting done.
- English is the layout reference; other languages only need to fit (see `AGENTS.md`).
