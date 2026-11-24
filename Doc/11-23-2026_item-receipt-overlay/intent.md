# Intent: Item Receipt Overlay

**Date:** November 23, 2026
**Status:** Approved intent, ready to drive requirements and design

## 1. Background and Problem

When Archipelago randomization is on, the items a player receives no longer match their
in-world appearance: a chest that looks like it holds an apple may contain a potion from
another world, and items may arrive directly from the Archipelago server. Today these
receipts are signaled only by the brief pickup card already in the HUD, which disappears
almost immediately. There is no place a player can look to confirm, in the moment, *what
item was actually received* and *what it is called in the Archipelago sense*.

This is a recall and trust problem. In a multiworld run, knowing exactly which randomized
item you just got (and knowing it came from randomization rather than from the vanilla
level) matters for strategy, and for catching misbehavior or misconfiguration of the
randomizer.

## 2. Who This Is For

- **Players running with Archipelago on** — solo or in a party, whether the item was
  applied locally by the game's randomization or delivered/applied from the Archipelago
  server.
- **Players of any seat in a party** — the receipt should be visible to the local player
  observing the scene.

## 3. What the Product Should Do

- **Log every randomized item receipt.** When a receipt results from Archipelago
  randomization — whether the item is applied locally (for example, drawn from a
  randomized chest or barrel) or applied by the Archipelago server on behalf of the
  party — it appears as an entry in a receipt log.
- **Name the item as the Archipelago item.** Entries show the received item's name. When
  the receipt carries an Archipelago item name, that name is what the log reflects, so a
  player can recognize the cross-world item rather than the local card it rendered as.
- **Present the log as a top-right overlay.** Receipts appear in a small log at the
  top-right of the play area, newest entry added on receipt, right-aligned in the corner.
- **Keep the log short and transient.** At most the 5 most recent receipts are shown; a
  new receipt beyond that evicts the oldest entry. Each entry remains fully visible for
  roughly 9 seconds, then fades out over the final second and is gone after about 10
  seconds.
- **Remain purely observational.** The log reflects receipts; it never influences them.
  Item application, inventory, sounds, cards, and all other existing behavior are
  unchanged by the log's presence.

## 4. Desired User Experience

A player watching their own or their party's play sees, in the top-right corner, a
quiet stream of "you received X" lines that stay long enough to read (about 9 seconds
at full strength), fade gently over one second, and disappear. With a burst of pickups,
the corner never grows beyond five lines. The experience feels like a receipt printer
tapping out recent entries — current, bounded, and gone when stale — rather than a
chat log or a menu.

## 5. Boundaries: What the Product Should Not Do

- **No receipts when Archipelago randomization is not in play.** Vanilla (non-randomized)
  pickups and all play with Archipelago off produce no log entries.
- **No persistent or scrollable history.** The overlay is a rolling, ephemeral window;
  there is no archive, journal, or way to review old receipts after they fade.
- **No interaction.** The log cannot be clicked, paused, expanded, or configured.
- **No gameplay effect.** The log changes no simulation state, no item outcomes, no save
  data, and no existing HUD card behavior.
- **No networking.** The log displays locally what the local game already received; it
  transmits nothing and synchronizes with nothing.

## 6. Constraints

- **Presentation-only.** The feature must be observable from the render path only; it
  must not introduce or mutate any simulated state, and it must not become a dependency
  of item-application logic.
- **Consistent with existing HUD conventions.** It should read as a first-class HUD
  element using the same text-rendering and scene-draw patterns the play scene already
  uses for its other overlays.
- **Bounded cost.** Display is capped (5 entries) and lifetime-capped (about 10 s) so the
  overlay never degrades frame budget or screen readability.

## 7. Assumptions (Confirmed)

- Receipts to be logged are exactly the randomized ones: locally applied by
  randomization, or applied through the Archipelago server. This was confirmed with the
  requester: "every item that is randomized" goes into the receipt log.
- The top-right corner, a 5-entry cap with oldest-evicted, and a ~10-second lifetime
  with a final 1-second fade are the agreed presentation parameters.
- A single shared log is sufficient (one overlay for the local view), rather than a
  per-character log.

## 8. Success Measures

- In a play session with Archipelago on, every randomized receipt — whether it arrived
  from a locally randomized source or from the Archipelago server — appears in the
  top-right log within the same frame it is received, named as the Archipelago item.
- Rapid successive receipts leave at most 5 entries, with the oldest evicted.
- Each entry is fully legible for about 9 seconds, fades during the final second, and is
  fully gone by about 10 seconds.
- A session with Archipelago off (or with only vanilla pickups) shows no log entries.
- Item application, cards, sounds, and saves are byte-for-byte unaffected by the log's
  presence; no existing test or behavior changes because of it.

## 9. Intent Statement

Give Archipelago players an immediate, bounded, top-right receipt log of every randomized
item they receive — locally applied or server-applied — so the cross-world item's
identity is never lost to the moment it was received, without the log ever influencing
the game itself.
