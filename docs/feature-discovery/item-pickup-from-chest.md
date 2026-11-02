# Feature Discovery: Item Pickup Flow From Chest

**Date:** October 29, 2026  
**Commit SHA:** (current working state)

## Scope

This investigation traces the complete flow of how items are applied to player inventory, save state, or the global environment when a player picks up an item from a chest in Gauntlet Dark Legacy PC Port.

## Relevant Code

- `src/game/world/Chests.h` — `ChestEvent` struct: the event emitted when a chest is opened or item collected
- `src/game/world/Chests.cpp` — `Chests::update()`: detects player collisions with chests and emits events
- `src/game/screens/LevelFixtures.cpp` — `dispatchChestEvent()`: processes chest events and applies outcomes
- `src/game/players/ItemPickup.cpp` — `takeItem()`: applies items to player's `CharacterSave` and inventory
- `src/game/screens/PartyPickups.cpp` — `judgePickup()`: adapts item pickup for display and saves

## Execution Flow

### 1. Chest Detection and Event Emission (`Chests::update`)
When a player collides with a chest:
- `Chests::update()` receives player positions and collision radii as `ChestVisitor` structs
- For each shut chest touched by a visitor:
  - If locked and visitor has no keys: emits `ChestEvent::Kind::Refused`
  - If locked and visitor has keys: emits `ChestEvent::Kind::Unlocked`, consumes a key from the visitor
  - Resolves the chest's contents record (including random selection from choice lists)
  - Emits `ChestEvent::Kind::Opened` when the chest animation finishes
- For gold chests, emits `ChestEvent::Kind::Collected` when touched (if visitor has wallet capacity)

**Key code:**
- `Chests::resolveContents()` — resolves random item selection from choice lists using seeded RNG
- `Chests::contentsRecord()` — maps multi-key pickups to the level's KEYRING record

### 2. Event Processing (`LevelFixtures::dispatchChestEvent`)
The game receives `ChestEvent` and applies the outcome:

**For `Kind::Unlocked`:**
- Calls `actor.save().progress().inventory.spendKey()` if chest is locked
- Plays chest-open sound; if trapped, plays fuse sound
- Checks if a special "enemy release" callback should fire instead
- Creates a dropped item in the chest using either:
  - A custom pickup publisher callback (if provided)
  - Or `m_resources->world.placeItemRecord()` to materialize the item
- Stores the dropped item ID in `chest.held`

**For `Kind::Opened`:**
- If trapped, triggers explosion effect via `detonateChest()`
- If no pickup was held and not a gold chest, removes the chest

**For `Kind::Collected`:**
- Calls `takeItem()` to apply gold to the player's save state
- Plays pickup sound
- Displays "GOLD" card

**For `Kind::Refused`:**
- Shows help/tutorial message about needing a key

### 3. Item Application to Save (`takeItem`)
Once a dropped item is physically in the world, when a player touches it, `takeItem()` is called with an `ItemOffer` struct:

The function applies items based on their kind to the player's `CharacterSave`:

**Gold:**
- Adds to `save.gold` (capped at 99,999)
- Tracks lifetime gold in `save.progress().lifetime.goldFound` (uncapped)
- Returns card display: "GOLD" if ≥ 10, else "JUNK"

**Keys:**
- Calls `inventory.addKeys(amount)` to add to key count (capped at 9)
- Returns card display: "KEY_RING" if count > 1, else "KEY"

**Potions:**
- Calls `inventory.addPotions(kind, amount)` — max 9 potions total, by kind
- Returns card display: "MAGIC"

**Food:**
- Calculates max health based on experience level
- Positive amount: heals, clamped to level max (minimum 1)
- Negative amount: poison damage, modified by worn armor powerups
- Returns card display: "FRUIT", "MEAT", "BADFRUIT", or "BADMEAT" based on amount

**Powerups (Weapon/Armor/Speed/Magic/Special):**
- Calls `inventory.addPowerup()` with kind, flags, duration, and strength
- Duration is `offer.strength * powerupTime` where `powerupTime` varies by character class
- Activates immediately or queues based on `activatePowerups` flag
- Returns card display: "SPECIALS" with associated sound effect

**Runestones:**
- Calls `relics.addRune(id)` — each rune can be held only once
- Returns card display: "RUNESTONE"

**Legend Items:**
- Calls `relics.addLegend(id)` — story progression items
- Returns card display: "LEGEND"

**Gargoyle Keys:**
- Calls `relics.addGargoylePiece(id)` — collecting pieces unlocks statues
- Tracks count per gargoyle type
- Returns card display: "GOLDNICON"

**Scrolls:**
- Displays page (no item kept, scroll consumed)

All changes are written directly to `CharacterSave`, which is then persisted by the save system.

## Important Logic

- **Seeded random pickup selection** (`Chests::resolveContents`): Each random chest draw advances the shared seed by 439 to ensure consistency across save loads. The seed is stored in `Chests::Simulation::seed`.

- **Multi-key bundles**: Keys in quantities > 1 are displayed as "KEYRING" and map to a specific KEYRING item record in the level's item definitions (not a player inventory count).

- **Key spending**: When a locked chest is touched, the key is spent immediately (before the chest opens) by `Inventory::spendKey()`.

- **Dropped item lifecycle**: After the chest emits `Unlocked`, a pickup is materialized and stored in the chest's `held` slot. The player then collides with this pickup in the world to actually take it.

- **Wallet capacity**: Gold pickups check remaining wallet space before applying. At capacity, gold cannot be picked up (unless in a "challenge" mode where a coin objective can still count).

- **Armor power on poison**: Negative food (poison) damage is filtered through `Damage::modify()` with the `kGas` flag, allowing armor powerups like "Gold Invulnerability" to convert poison to healing.

## External Dependencies

- **Database:** None directly verified in inspected scope; item definitions are loaded from `WorldLayout::itemInfos()` and `WorldLayout::itemInstances()`.
- **APIs:** None verified in inspected scope.
- **Other:** 
  - `CharacterSave::progress()` provides access to `Inventory` and `Relics` objects that hold persistent state.
  - `LevelWorld` (realm/level metadata) influences item behavior (e.g., challenge mode rules).
  - `ClassDataSet` provides character-specific `powerupTime` multiplier for powerup duration.

## Gaps / Unverified Findings

- **Save persistence**: The inspected code applies changes to `CharacterSave` in memory. The actual persistence to disk/file is not traced in this scope.
- **Archipelago integration**: Open editor files reference `ArchipelagoClient.h/cpp`, but no direct integration with the item pickup flow was found in the inspected code. Whether the randomizer modifies chest contents before they are resolved is not verified.
- **Inventory overflow/limits**: How items are handled when inventory is full (beyond the specific handling for gold, keys, potions) is partially covered but not exhaustively verified.
