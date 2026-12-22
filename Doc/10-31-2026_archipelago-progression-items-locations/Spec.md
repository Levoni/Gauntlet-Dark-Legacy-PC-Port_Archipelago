# Spec: Randomized Progression Items and Level/Crystal Completion Locations

> **Superseded in part by GAUNTLETDA-11** (`Doc/12-21-2026_server-placed-unlocks-and-legends/`): the client no longer reads the `level_unlock_items` and `realm_unlock_items` options. In an Archipelago session portals and realm doors always require their unlock items; the server places them in their vanilla locations when randomization is off.

Source intent: `intent.md` (same folder). Builds on `Doc/10-29-2026_archipelago-chest-item-swap/`.

## 1. Overview

In Archipelago mode, the game's progression gates can be turned into randomized items, and finishing parts of the game can be turned into randomized locations.

- **Items (three families, each switched on independently by the seed):**
  - Mirror shards (the boss window glass pieces).
  - Level unlocks (the portal to each level).
  - Realm unlocks (the crystal-gated realm doors).
- **Locations (added to the location table):**
  - One "beat level" location per randomizable level.
  - One "collect all crystals of a type" location per crystal type, apart from the first.

The Test levels are removed from the location table because they are never randomized.

Players are people playing a seed in Archipelago mode. The outcome is that the seed can hide any of these unlocks anywhere in the multiworld, and beating levels and filling crystal counts are things the seed can place rewards behind.

## 2. Goals

- G1. Let the seed replace the game's shard, portal, and realm-door conditions with ownership of Archipelago items, one family at a time.
- G2. Add "beat level" and "crystal type complete" locations to the location table with stable, predictable IDs.
- G3. Leave behavior identical to today whenever a family's option is off or Archipelago mode is not active.
- G4. Keep Archipelago-specific decisions inside the Archipelago client. Game code only asks it simple questions.

## 3. Non-Goals

- Sending location checks to the Archipelago server (the data and detection for these locations are in scope; the send is not).
- Final art for the new items. A placeholder apple is used.
- Granting any effect from other items received from the server, beyond what these unlock items need.
- Randomizing Test, Secret, or Tower levels, or the tower's own portals.
- Changing the runestone requirements. They remain game rules.
- Changing any existing item or location ID.

## 4. Users and Personas

- **Player:** plays a seed in Archipelago mode. Wants progression to open only when the seed says so, and wants clearing content to count as checks.
- **Seed generator / Archipelago world author (consumer of the data):** needs stable item names and IDs, location names and IDs, and the three slot-data option names. The world definition lives outside this repository.

## 5. User Experience

### 5.1 Option off, or not in Archipelago mode
Nothing changes. Shards, portals, realm doors, level completion, and crystal counting are as in the normal game.

### 5.2 Realm unlocks on
- A realm's crystal door stays shut until the player owns that realm's unlock item, regardless of crystals carried or a Sumner in the party.
- Crystals are still collected and counted as usual.
- Start markers that depend on a realm being open follow the same ownership rule.

### 5.3 Level unlocks on
- A level's portal in the tower stands open only when the player owns that level's unlock item. This applies to the first level of every realm too, and no longer depends on the previous level being beaten.
- The Battlefield's fourth level (H4) is randomized like any other level. Its existing requirement of all thirteen runestones still applies in addition to owning its unlock item.
- Temple, Underworld and Battlefield level portals also still need their realm to be open under the shard and runestone rules. Gargoyle gates keep their key requirements.
- A received unlock item opens its portal immediately if the player is in the tower. All characters in the party see the same owned items.

### 5.4 Shard randomization on
- The 10 shard bits (eight province bosses, plus the Temple boss and the Underworld boss) are read as owned shard items everywhere they are used. That covers opening the Temple, Underworld and Battlefield, the window ceremony, the party HUD, the inventory panel, and Sumner's hints.
- Defeating a boss no longer changes what those readers see.

### 5.5 Checks
- Beating a level (by its exit or its boss's fall, under the same conditions the game already uses to record it) detects that level's "beat level" location at that moment.
- When any party member's count of a crystal type reaches that type's gate threshold, or is marked complete by the game, at that moment, the matching "crystal type complete" location is detected. Progress from before the session is not credited.
- The player sees no new on-screen message from these checks, since sending is out of scope.

### 5.6 Placeholder appearance
Wherever an appearance is needed for a new item (for example when a chest holds one), it appears as an apple.

## 6. Functional Requirements

### Items
- FR-001. The client defines 10 shard items, 8 realm-unlock items, and 51 level-unlock items, each with a unique name and ID, as listed in section 8.
- FR-002. New item IDs are appended after the current last ID (1083), in the order listed in section 8. No existing ID changes.
- FR-003. All new items are classified as progression.
- FR-004. All new items use the Apple appearance (record name `APPLE`, power-up type, food subtype) until dedicated art exists.
- FR-005. The client records which items the server has told it the player owns, including those replayed when the connection starts, and forgets them when a new connection's item list begins and on shutdown.

### Options
- FR-006. The client reads three slot-data options: `level_unlock_items`, `realm_unlock_items`, `shard_item_randomization`.
- FR-007. Each option is true only when the slot data supplies a true boolean or a non-zero integer. A missing, malformed, or false value means off.
- FR-008. All three options are off unless Archipelago mode is selected.
- FR-009. The three options are independent of one another.
- FR-010. Options are cleared at the start of every connection and on shutdown, then re-read from that connection's slot data.

### Gating
- FR-011. With `realm_unlock_items` on, each realm gate (1 to 8) counts as met only if its realm-unlock item is owned. This applies to world-open checks, start markers, and the tower's physical crystal doors. A Sumner, and a crystal count marked complete, do not make a gate count as met.
- FR-012. With `level_unlock_items` on, a level's portal is open only if its level-unlock item is owned. The previous-level-beaten rule and the "first portal always open" rule no longer apply to it. Every requirement based on shards, runestones, or gargoyle keys still applies in addition, whether or not those are themselves randomized (for example the thirteen-runestone rule on H4, and the realm-open rule for the Temple, Underworld and Battlefield levels). Where `shard_item_randomization` is on, those shard requirements are met by owned shard items; where it is off, by boss-earned shards.
> **Superseded for mirror shards (2026-11-25)** by
> `Doc/11-25-2026_archipelago-owned-mirror-shards/Spec.md` v1.3: in any Archipelago session the
> session's shard set is the answer whether or not `shard_item_randomization` is on, and the
> option is log-only. The item ids, location ids and names in this document are unchanged.

- FR-013. With `shard_item_randomization` on, every reader of the shard bits sees the owned shard items instead of the boss-earned shards.
- FR-022. With `shard_item_randomization` on, a shard item received (including one received while the player is inside a level) is treated as a newly earned shard, so the window ceremony plays on the next return to the tower.
- FR-023. With `realm_unlock_items` on, the tower's "gate opened" announcement that normally follows reaching a crystal threshold is suppressed. The realm opens only through its item.
- FR-014. The three options are independent. A Temple, Underworld, or Battlefield level portal needs its unlock item (when `level_unlock_items` is on) and the realm to be open under the shard and runestone rules (using owned shard items when `shard_item_randomization` is on). Gargoyle gates keep their existing key requirements in every case.
- FR-024. When an item arrives while the player is in the tower, the effect is immediate for all three families: a matching portal opens, a matching realm door opens, and a matching shard counts, with no scene reload. The opening shows the same feedback as the game's own gate opening, apart from the announcement suppressed by FR-023.
- FR-025. Owned items apply to every character in the party identically. A character's own boss kills, beaten levels, or crystal counts do not change what the gates see while the matching option is on.

### Locations
- FR-015. A "beat level" location exists for each of the 51 randomizable levels (section 9). Its ID is one more than the highest existing ID in that level's 500-ID block, or the first ID of the block if the level has no existing entries.
- FR-016. A "crystal type complete" location exists for each crystal type 2 to 8, placed in the realm shown in section 10, with the IDs shown there.
- FR-017. Crystal type 1 (the 15-crystal Town gate) has no location.
- FR-018. Test-realm and Secret-realm locations are removed from the generated location table and from the exported location list, and the generator must not emit rows for either realm. At the time of writing, the exported list has no Secret rows, so removal there is a guard against future emission. The Secret levels' ID blocks stay reserved and unused.
- FR-019. Beat-level and crystal locations count as valid for a seed only if the seed's valid-locations slot data lists them, like any other location.
- FR-020. Detection of the two new location kinds works regardless of the three item options.
- FR-021. A location is detected at the moment its event happens: a level is beaten, or a character's crystal count reaches the threshold or is marked complete. Progress that already exists on a loaded character is not credited retroactively. Repeat events produce no additional effect.
- FR-026. Detection leaves no stored record and sends nothing. It is observable only through the log (section 16). The later send feature is responsible for storing or sending locations.

## 7. Product Behavior

| Topic | Rule |
|-|-|
| Items owned | Set of owned item IDs. Rebuilt from the server on every connection. Kept as last known if the connection drops mid-game. |
| Sumner | While a family's option is on, Sumner's automatic passing of that family's gates is ignored. |
| Crystal counting | Unchanged. A type's check fires on the gate threshold, which is the game's own cap for that type. |
| Beaten levels | Unchanged. The game's beaten-level records still update as before. They no longer open portals when `level_unlock_items` is on. |
| Boss shard awards | Still recorded as before in the game's data. They are ignored by readers while `shard_item_randomization` is on. |
| Detection scope | Completing a level in the tower hub, a Secret level, or a Test level never produces a location. |
| Idempotence | Completing the same level or crystal type again has no additional effect. |
| Retroactivity | Progress that predates the session is not credited. Only events during play detect locations. |

## 8. Data Model

### 8.1 Items (appended after ID 1083)

| Family | IDs | Count | Name pattern | Order |
|-|-|-|-|-|
| Mirror shard | 1084 to 1093 | 10 | `Mirror Shard - <Realm>` | Tower order: Town, Mountain, Castle, Sky, Forest, Desert, Ice, Dream, Temple, Underworld |
| Realm unlock | 1094 to 1101 | 8 | `<Realm> Realm Unlock` | Gate 1 to 8: Town, Mountain, Castle, Sky, Forest, Desert, Ice, Dream |
| Level unlock | 1102 to 1152 | 51 | `<Realm> - <Level> Unlock` | Level slot order 0 to 50 (section 9) |

The shard family's ninth and tenth items belong to the Temple and Underworld bosses. They have no window piece but gate later realms.

### 8.2 Locations

| Kind | Name pattern | Location type value | Instance id | Level |
|-|-|-|-|-|
| Beat level | `<Realm> - <Level> - Beat Level` | New value 5 | none | the level |
| Crystal type complete | `<Realm the gate opens> - Crystal Complete` (for example gate 2: `Mountain - Crystal Complete`) | New value 6 | none | none (exported as `"None"`) |
| Gargoyle key | `<Realm> - <Level> - Gargoyle Key <n>` | New value 7 | the key's instance | the level |

Gargoyle keys (added 2026-11-02) are the 23 serpent, eagle and lion key pickups placed in the randomizable levels; the Test level's keys are excluded. Each takes the IDs right after its level's beat-level location (for example Town - Fields: beat level 63, gargoyle key 64), so no earlier ID moved. The exported list also names the statue (`"gargoyle": "Serpent" | "Eagle" | "Lion"`). Like legend items, they are table-only: they are not item-swapped or detected yet. Runestones are item-swapped (not detected); see `Doc/11-2-2026_runestone-location-randomization/Spec.md`.

Types 5 and 6 are not chest locations, so they are never scouted for item swapping unless a later feature chooses to.

## 9. Randomizable Levels (51)

Level slot order is the order of the existing ID scheme, with a block of 500 IDs per level. Boss levels, the Underworld, and Battlefield H4 have blocks but no existing entries.

| Realm | Levels (slot index: first ID) |
|-|-|
| Town | G1 (0: 1), G2 (1: 501), G3 (2: 1001), G4 (3: 1501), G5 (4: 2001, boss) |
| Mountain | B1 (5: 2501), B2 (6: 3001), B3 (7: 3501), B4 (8: 4001), B5 (9: 4501), B6 (10: 5001, boss) |
| Castle | A1 (11: 5501), A6 (12: 6001), A2 (13: 6501), A3 (14: 7001), A4 (15: 7501), A5 (16: 8001, boss) |
| Sky | K2 (17: 8501), K3 (18: 9001), K4 (19: 9501), K1 (20: 10001), K5 (21: 10501, boss) |
| Forest | D1 (22: 11001), D2 (23: 11501), D3 (24: 12001), D4 (25: 12501), D5 (26: 13001, boss) |
| Desert | C1 (27: 13501), C2 (28: 14001), C3 (29: 14501), C4 (30: 15001), C5 (31: 15501, boss) |
| Ice | I1 (32: 16001), I2 (33: 16501), I3 (34: 17001), I4 (35: 17501), I5 (36: 18001, boss) |
| Dream | J1 (37: 18501), J2 (38: 19001), J3 (39: 19501), J6 (40: 20001), J4 (41: 20501), J5 (42: 21001, boss) |
| Temple | E1 (43: 21501), E2 (44: 22001, boss) |
| Underworld | F1 (45: 22501), F2 (46: 23001) |
| Battlefield | H1 (47: 23501), H2 (48: 24001), H3 (49: 24501), H4 (50: 25001) |

Excluded: the Test levels, the Secret levels (S1 to S9), and the tower levels (L1, L2). Displayed level names come from the level data, as the existing generator does.

Beat-level ID examples: G1 has IDs 1 to 62, so its beat-level ID is 63. G5 has no entries, so its beat-level ID is 2001. H3 has IDs up to 24588, so its beat-level ID is 24589.

## 10. Crystal Completion Locations

Rule: for each crystal type (gate 2 to 8), the location lives in the realm with the highest total of that crystal placed across its levels. The tower and Test levels are excluded from the totals.

| Type (gate) | Threshold | Realm | Realm total | ID | Name |
|-|-|-|-|-|-|
| 2 | 100 | Town | 125 | 25501 | Mountain - Crystal Complete |
| 3 | 125 | Mountain | 96 | 25502 | Castle - Crystal Complete |
| 4 | 150 | Castle | 114 | 25503 | Sky - Crystal Complete |
| 5 | 175 | Sky | 140 | 25504 | Forest - Crystal Complete |
| 6 | 200 | Forest | 150 | 25505 | Desert - Crystal Complete |
| 7 | 225 | Desert | 140 | 25506 | Ice - Crystal Complete |
| 8 | 250 | Ice | 191 | 25507 | Dream - Crystal Complete |

Each name is the realm that gate's door opens (decided 2026-11-02); the Realm column is where most of those crystals are found and is the location's realm.

- Block start: H4 is the last randomizable level and starts at 25001, so the crystal block starts at 25001 + 500 = 25501, one ID per type in gate order.
- Type 1 (15 crystals, only in the tower) has no location.
- Totals come from the level data and were computed by investigation, not yet checked by a script. The implementation must re-derive them from the level data.
- The realm totals are only for placement. The threshold is what triggers the check.

## 11. Integrations and Dependencies

| Dependency | Purpose | Direction | Failure behavior |
|-|-|-|-|
| Archipelago server slot data | Supplies the three options | Server to client | Missing or malformed option means off. A warning is logged once. |
| Archipelago server item stream | Supplies owned items | Server to client | If a connection drops, the last known owned set is kept until the next connection's item list begins. |
| Existing location generator and location table | Source of IDs and names | Build time | Regeneration must not change any existing non-Test ID. |
| Tower gating code, level-completion recording, crystal pickup | Places that ask or notify the client | Game to client | With no client or mode off, they behave as today. |

## 12. Technical Architecture

- The client owns the options, the owned-item set, and the decisions. Game code makes small, single-purpose calls: for example "is this realm gate unlocked", "is this level's portal unlocked", "which shards are owned", "this level was beaten", "this crystal count changed".
- Gating decisions already sit in a small number of places (tower access, the tower's crystal-door triggers, and the shard readers). The override is applied at those places, so the rest of the game sees consistent answers.
- Shard readers include tower access, the tower completion and window ceremony, the party HUD, the inventory panel, and Sumner hints. All must use the same source while the option is on.
- The location table and exported location list continue to come from the generator. The generator gains the two new location kinds and no longer emits Test-realm rows.
- The item table and exported item list gain the 69 new items, with the placeholder appearance.

## 13. Security and Privacy

No new data is collected or stored. Slot data and item IDs from the server are untrusted input. Unknown item IDs are ignored, and malformed option values are treated as off.

## 14. Performance

Gate checks happen during tower scene setup and per-frame trigger checks. Lookups use a small set and must not allocate or lock for long. The client's owned-item and option state is read from the game thread while the network thread writes it, so access must be thread-safe.

## 15. Reliability and Failure Handling

| Situation | Behavior |
|-|-|
| Not connected, with an option on | Options and owned items are whatever was last received. Before the first connection, all options are off and no items are owned, so the game uses its normal gating until slot data arrives. |
| Reconnect | Options and owned items reset at the start of the new connection, then are rebuilt from the replay. |
| Item received in the tower | Takes effect immediately (FR-024). |
| Item received in a level | Takes effect on entering the tower, since no gate is evaluated in a level. |
| Unknown item ID | Ignored and logged. |
| Starting an Archipelago game | The title screen stays on its loading screen until the connection is authenticated (slot data and owned items received). If the connection is refused, or the player backs out, the title menu returns and Archipelago mode is cleared. |

## 16. Observability

Log, at info level: each option's value when slot data is read; each new unlock item received (by name); each detected beat-level and crystal-type location (by ID and name). Log, at warning level, a malformed option value or an unknown item.

## 17. Configuration

| Name | Source | Meaning |
|-|-|-|
| `level_unlock_items` | Slot data | Level portals need owned unlock items |
| `realm_unlock_items` | Slot data | Realm crystal doors need owned unlock items |
| `shard_item_randomization` | Slot data | Shard readers use owned shard items |

Existing `valid_locations` slot data still decides which locations exist for a seed.

## 18. Implementation Considerations

- Regenerate the location table and exports after changing the generator. Confirm that every existing non-Test ID is unchanged and that no new ID collides with another level's block.
- The item-art generator uses the Test level's data for item records. Test level assets stay in the repository for that purpose. Only their locations are removed.
- Existing tests are the API contract. Removing Test locations does not appear to affect any existing test, but this must be confirmed by running the suite. Any change to an existing test needs the developer's explicit acknowledgement.
- The Secret levels' first block starts at ID 25501, which equals the first crystal ID. Secret levels are confirmed as never randomized and are kept out of the location table, so there is no collision. Randomizing them later would require moving the crystal block.
- Boss levels, the Underworld, and Test levels' blocks are not currently used. Beat-level IDs for boss levels fill them.
- Build order: options and owned-item tracking, then item and location tables, then gating overrides, then completion detection.

## 19. Acceptance Criteria

Criterion IDs map to tests to be written in the plan.

- AC-01. With all options off, shard, portal, realm-door, and level-completion behavior is identical to the current game.
- AC-02. With `realm_unlock_items` on, each of the 8 realm doors opens only when its item is owned, including with a Sumner in the party or a completed crystal count.
- AC-03. With `level_unlock_items` on, each of the 51 portals opens only when its item is owned, including the first portal in each realm and H4 (which also needs all thirteen runestones).
- AC-04. With `shard_item_randomization` on, the Temple, Underworld and Battlefield open only when the required shard items are owned, and the window ceremony, HUD, inventory, and hints reflect owned items.
- AC-05. Each option works alone, with the other two off.
- AC-06. Options absent, false, 0, malformed, or sent outside Archipelago mode are treated as off. True or non-zero integer values are on.
- AC-07. Options and owned items reset on a new connection and on shutdown.
- AC-08. The 69 new items have unique names, IDs 1084 to 1152 in the stated order, progression priority, and an apple appearance.
- AC-09. 51 beat-level locations exist with the IDs from section 8 and 9, and none for Test, Secret, or tower levels.
- AC-10. 7 crystal locations exist with IDs 25501 to 25507 in the realms from section 10, and none for crystal type 1.
- AC-11. No Test-realm or Secret-realm rows remain in the location table or the exported location list, and the generator does not emit them.
- AC-15. With the shard option on, a shard item received mid-level triggers the window ceremony on the next return to the tower.
- AC-16. With the realm option on, reaching a crystal threshold shows no "gate opened" announcement.
- AC-12. No existing non-Test item or location ID has changed.
- AC-13. Beating a level, and a character's crystal count reaching a type's gate threshold, each log the matching location when the event happens, with all item options off. A character that already held the threshold or had beaten the level before the session produces no log until a new event.
- AC-14. Nothing is sent to the Archipelago server, and no detected location is stored.
- AC-17. With the tower loaded, receiving a level, realm or shard item opens the matching portal, door, or world without reloading the scene.
- AC-18. With all options on, a Temple, Underworld or Battlefield level portal stays shut if its unlock item is owned but the shard or runestone requirement is unmet, and H4 stays shut without all thirteen runestones. Gargoyle gates still require their keys.
- AC-19. With the options on, every character in a multi-character party sees the same owned items, regardless of which character earned a boss kill or crystal.
- AC-20. Before the first connection, with Archipelago mode selected, the game uses normal gating.

## 20. Decisions and Assumptions

### Confirmed decisions
- Three independent boolean slot options named `level_unlock_items`, `realm_unlock_items`, `shard_item_randomization`.
- Owned items, not boss kills, drive every shard reader when the shard option is on.
- All levels with a portal are randomized except Test, Secret, and tower levels. H4 stays randomized.
- A crystal check fires when the type's counter reaches its gate threshold. The first crystal type is skipped.
- Crystal check IDs start at 25501, in gate order. Beat-level IDs follow each level's existing block.
- Test levels are removed from locations.
- Placeholder appearance is an apple.
- Secret levels are never randomized and are kept out of the location table and export.
- Detected locations are not stored or sent. Detection is event-based only, with no retroactive credit.
- An unlock item received in the tower takes effect immediately for all three families.
- Shard, runestone and gargoyle-key requirements stay in force when item options are on. Owned items replace only the checks the options name.
- All characters in the party see the same owned items.
- A shard item received mid-level is treated as a newly earned shard, so the ceremony plays on the next return to the tower.
- The "gate opened" announcement is suppressed when realm unlocks are on.
- The recommendations made earlier were accepted: the item IDs and name patterns in section 8; location type values 5 and 6 and the location name patterns; non-zero integers count as true for options; Sumner and completed crystal counts are ignored for any family whose option is on; a crystal type completes when any party member's count reaches the threshold.
- The game is not started until the Archipelago connection is authenticated, so the tower is never built before the options and owned items are known.

### Assumptions
- H4's thirteen-runestone rule stays in force alongside its unlock item. If wrong, H4 would need its rule removed.
- Realm totals in section 10 are correct. If a script finds a different winner, only a name and the location's realm change.
- A chest that holds one of the new items shows an apple and acts as an apple pickup. The unlock itself comes from the server's item stream.

## 21. Open Questions

There are no known open questions.
