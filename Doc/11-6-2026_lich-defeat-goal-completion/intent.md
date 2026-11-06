# Intent: Report Archipelago Goal Completion When the Lich Is Defeated

## 1. Goal

In Archipelago mode, defeating the Lich (the town realm's boss) should tell the
Archipelago server that this slot has completed its goal — the "Victory" condition of
the seed. The randomizer models the win as an event location ("Lich defeated") holding
the event item "Victory"; reaching that event is Archipelago's goal/completion
condition. Today the game detects and reacts to boss defeats (it already fires the
mirror-shard location check when a realm's boss falls) but never reports goal
completion to the server, so beating the randomizer leaves the slot marked incomplete
in the multiworld. This change closes that gap: defeating the Lich reports the slot's
goal as complete.

Event locations in Archipelago have no real location id and are never sent with a
`LocationChecks` packet. Goal completion is reported with a `StatusUpdate` carrying
`ClientStatus.CLIENT_GOAL`. The client already exposes exactly this through
`ArchipelagoClient::completeStory()` (which calls `AP_StoryComplete()` →
`StatusUpdate` status 30). So "sending the Lich-defeated / Victory location" means
"call `completeStory()` once when the Lich dies," not sending a new location id.

## 2. User Tasks & Experience

- **Trigger:** A player in the current run defeats the Lich (the town realm's boss,
  `bossType` 41) through normal play, at the same moment the realm's boss defeat is
  already recognized.
- **Feedback:** The multiworld marks this slot's goal as complete, as it does for any
  client that reports `CLIENT_GOAL` (the server/other clients reflect the completed
  goal; release/collect behavior follows the room's settings). The defeating player's
  local experience — the victory sequence, shard grant, wizard visit, return to the
  tower — is unchanged from vanilla.
- **Action:** No extra action is required of the player beyond defeating the Lich; the
  goal is reported automatically as a side effect of the in-game event.
- **Completion:** The slot's goal is reported complete on the server; re-triggering or
  replaying the Lich defeat does not change the outcome or cause errors.

## 3. Scope Boundaries

### In-Scope

- Reporting goal completion (`completeStory()` / `CLIENT_GOAL`) when the Lich
  (`bossType` 41) is defeated, at the existing boss-defeat site that already fires the
  mirror-shard notification.
- Guarding the report so it only fires while Archipelago mode is selected and the
  client is connected; outside Archipelago mode the game behaves exactly as vanilla.
- A general, boss-keyed entry point on `ArchipelagoClient` (analogous to
  `notifyShardEarned` / `notifyLevelBeaten`) that today reports completion only for the
  Lich but is shaped so other required bosses can be added later via slot data without
  reworking the call site.
- Allowing any player in a local co-op party to trigger the report; defeating the Lich
  reports the goal regardless of which party member landed the finishing blow.

### Out-of-Scope

- Making the set of required/goal bosses configurable from slot data. The hook is
  shaped to allow it later, but this story hard-codes the Lich only.
- Reporting completion for any boss other than the Lich (Dragon, Chimera, Yeti,
  Wraith, Plague Fiend, the temple's boss, or the tower's final bosses Skorne/Garm).
- Changing the mirror-shard, beat-level, or crystal-type location checks or their ids.
- Any new UI, on-screen notification, or feedback for goal completion beyond the
  multiworld's own reactions.
- Receiving items from the server, or any change to item scouting, swapping, or
  placement.
- De-duplicating or persisting the goal report across sessions beyond what
  `completeStory()` / the server already tolerate.

## 4. Constraints

- The goal report must only be sent while Archipelago mode is selected and the client
  is connected; outside Archipelago mode nothing is sent and gameplay is vanilla.
- The report must fire only for the Lich (`bossType` 41), not for any other boss.
- The mechanism must be `completeStory()` (`AP_StoryComplete` → `CLIENT_GOAL`); no new
  location id is introduced and no `LocationChecks` packet is sent for this event.
- Reporting completion must not change the local gameplay outcome of defeating the Lich
  (victory sequence, shard grant, wizard visit, and tower return stay as they are).
- The detection hook must live at the existing boss-defeat site (`BossSequence::fallen`
  / the `ArchipelagoClient::notify*` family) so it fires once per boss-defeat event and
  has `bossType` available, consistent with `notifyShardEarned`.
- Re-triggering the Lich defeat (e.g. a checkpoint rewind and replay) must not produce
  an error; a repeated `CLIENT_GOAL` report is acceptable and harmless.

## 5. Verification & Acceptance Criteria

- [ ] Defeating the Lich in Archipelago mode, while connected, reports goal completion
      to the server (`completeStory()` / `CLIENT_GOAL` is invoked).
- [ ] Defeating any boss other than the Lich (e.g. Dragon, Chimera) does not report
      goal completion.
- [ ] Outside Archipelago mode, defeating the Lich reports nothing and the defeat plays
      exactly as vanilla.
- [ ] When the client is not connected, defeating the Lich does not attempt a report
      beyond `completeStory()`'s own not-connected guard (no crash, no error).
- [ ] Any player in a local co-op party defeating the Lich triggers the report,
      regardless of which member landed the finishing blow.
- [ ] The local victory sequence, shard grant, wizard visit, and return to the tower
      after the Lich are unchanged by the added report.
- [ ] The new entry point is shaped so an additional required boss could be reported by
      changing only its internal boss-selection logic (future slot-data goal), without
      changing the `BossSequence::fallen` call site.
