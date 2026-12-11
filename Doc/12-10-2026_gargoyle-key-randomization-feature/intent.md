# Intent: Gargoyle Key Randomization

Source: Plane ticket GAUNTLETDA-2, "Gargoyle Key randomization enhancement".

## 1. Goal
When the player enables the Gargoyle key randomization slot setting, the Gargoyle keys that Gargoyle mini-bosses normally drop become part of the Archipelago randomization. Each such mini-boss becomes a location that can hold any Archipelago item, and the Gargoyle keys become items that can be found elsewhere in the multiworld. This adds variety and a new set of checks to a randomized run. With the setting off, the game behaves as it does today.

## 2. User Tasks & Experience
- **Trigger:** The player defeats a Gargoyle mini-boss that drops a Gargoyle key in the vanilla game, in a slot with the Gargoyle key randomization setting on.
- **Feedback:** The mini-boss drops the item the Archipelago server assigned to that location, not the Gargoyle key. The exceptions are the two cases below.
  - If the assigned item is an exploding chest, a poison apple drops instead. This is a temporary stand-in because an exploding chest cannot be dropped by a mini-boss.
  - If the assigned item is Death, the Gauntlet Death enemy spawns at the spot where the drop would normally appear.
- **Action:** The player picks up the dropped item. For a poison apple, that means picking up the apple.
- **Completion:** Picking up the dropped item sends that location's check to the Archipelago server. The Gargoyle keys the player needs reach them as items from elsewhere in the multiworld.

## 3. Scope Boundaries
### In-Scope
- Only the Gargoyle mini-bosses that drop a Gargoyle key in the vanilla game.
- One new location for each of those mini-bosses, named `{Realm Name} - {Level Name} - Gargoyle {number}`.
- Gargoyle keys as items in the Archipelago item pool when the setting is on.
- Any item the Archipelago server designates can drop from these mini-bosses.
- Exploding chests drop a poison apple instead.
- Death spawns the Gauntlet Death enemy where the drop would normally appear.
- A slot setting that turns this behavior on or off.

### Out-of-Scope
- Mini-bosses that do not drop a Gargoyle key.
- Other drop sources or other randomization changes.
- A permanent in-game representation for exploding chests. The poison apple is a placeholder only.
- New Archipelago item types.

## 4. Constraints
- **Setting off:** Gargoyle mini-bosses drop their Gargoyle keys exactly as in the vanilla game, and no new locations are active.
- **Check timing:** A location's check is sent when the dropped item is picked up. Defeating the mini-boss alone does not send it.
- **Naming:** New location names follow the format `{Realm Name} - {Level Name} - Gargoyle {number}`.
- **Security:** None specific to this feature.
- **Privacy:** None specific to this feature.

## 5. Verification & Acceptance Criteria
- [ ] With the setting off, every Gargoyle mini-boss drops its Gargoyle key as in the vanilla game, and no Gargoyle locations are active.
- [ ] With the setting on, each Gargoyle mini-boss that drops a Gargoyle key in the vanilla game is a location named `{Realm Name} - {Level Name} - Gargoyle {number}`.
- [ ] With the setting on, Gargoyle keys are items in the multiworld that can be found at any location.
- [ ] With the setting on, a defeated Gargoyle mini-boss drops the item the server assigned to its location.
- [ ] When that item is an exploding chest, a poison apple drops instead.
- [ ] When that item is Death, the Gauntlet Death enemy spawns where the drop would normally appear.
- [ ] A location's check is sent when its dropped item is picked up, and not before.
- [ ] Mini-bosses that do not drop a Gargoyle key are unchanged.
