# Feature Discovery: Item Pickup from Ground (Loose Items)

**Date:** October 29, 2026  
**Commit SHA:** (current working state)

## Scope

This investigation traces how loose items placed in levels are detected when players touch them, the judgment system that decides whether to take them, and how item effects are applied to player inventory and save state.

## Relevant Code

- `src/game/world/PlacedItems.h` — `Collector`, `Pickup`, `PickupJudge`, `StagedPickupJudge`: core detection and judgment structures
- `src/game/world/PlacedItems.cpp` — `pickupFor()`, `collect()`, `collectUsing()`: proximity detection and collection flow
- `src/game/players/ItemPickup.h/cpp` — `takeItem()`: applies item effects to `CharacterSave`
- `src/game/screens/PartyPickups.h/cpp` — `collect()`, `take()`, `takeCurrency()`: integration layer that bridges detection to application
- `src/engine/archipelago/ArchipelagoClient.h/cpp` — item mappings for randomizer support

## Execution Flow

### 1. Collector Building (`PartyPickups::collectors`)
Each frame, the game builds a list of `Collector` structs from living players:

**Collector struct:**
- `position`: Character's world position (or chest's held item position if player is reaching into an open chest)
- `radius`: How far the character's touch reaches sideways (0.75 units default)
- `height`: Vertical slack above/below item (half the character's height)

For each player:
- If standing and not departed: uses actor's position and reach radius
- If reaching into an open chest: adjusts position to the chest's held item location

### 2. Item Proximity Detection (`PlacedItems::pickupFor`)
For each item in the level, checks if any collector touches it:

**Takeable check:** Item must satisfy `visible && !taken && !contained && noGrabSeconds <= 0.0f`

**Touch detection** (`Item::touchedBy`):
- Horizontal: `distance² ≤ (item.radius + collector.radius)²`
- Vertical: `|height_difference| ≤ item.height + collector.height`
- Both conditions must be true

**Pickup creation:** If touched, creates a `Pickup` struct:
```cpp
struct Pickup {
    usize item;        // Index in level's item array
    usize collector;   // Which player touched it
    s32 subtype;       // ItemKind (Gold=1, Keys=2, Food=3, etc.)
    s32 realm;         // For crystals, which realm (-1 for others)
    s32 amount;        // Quantity (gold, keys, health, powerup charge)
    u32 flags;         // Properties (potion color, powerup type)
    f32 strength;      // Powerup strength/duration multiplier
    Vec3 position;     // Item location
    s32 opener;        // Player who released it from chest (-1 if level-placed)
};
```

### 3. Judge System (`PlacedItems::collectUsing`)
The game uses a callback-based decision system for each touched item:

**PickupJudge (simple):** Returns `std::optional<s32>`
- `std::nullopt` → leave item lying
- `0` → take entire item
- `n > 0` → take what fits, leave `n` units

**StagedPickupJudge (powerful):** Returns `PickupDecision`
- `accepted=false` → refuse entire transaction, abort all pickups this frame
- `left` → amount to leave (same as PickupJudge)

**Collection loop per item:**
1. Offer item to judge via `judge(pickup)`
2. If judge refuses (`!decision.accepted`), return `std::nullopt` to abort frame
3. If `decision.left > 0`, update `item.value` to remainder, take partial amount
4. If full take:
   - Set `item.taken=true`, `item.visible=false`
   - Determine burst effect: `kGemEffects[realm]` for crystals, `kRuneEffect` for runes, `kGargoyleEffect` for gargoyle pieces
   - Start particle effect at item location
   - Add to pickups vector

### 4. Item Judgment and Handling (`PartyPickups::take`)
For each pickup, determine if the player can/should take it:

**Gold/Keys:** Special currency handling via `takeCurrency()`
- Checks wallet capacity (99,999 max)
- Checks key inventory capacity (9 keys max)
- Returns `PickupDecision` for multi-player theft logic

**All other items:** Call `judgePickup()` which:
- Gets character class powerup time multiplier
- Determines if items activate immediately or queue
- Calls `takeItem(save, ItemOffer{...}, powerupTime, activatePowerups)`

**Refusal handling:**
- If player can't take it (inventory full), refuse with appropriate outcome
- Play help/lesson message
- Leave item lying

**Acceptance:**
- Set player gesture to `PlayerDeed::Pick`
- Update HUD with pickup card
- Play sound effect
- Set message/lesson
- Return partial amount if any remainder

### 5. Item Application (`takeItem`)
Apply item effects to player's `CharacterSave`:

**Gold:**
- Add to `save.gold` (capped at 99,999)
- Track lifetime in `save.progress().lifetime.goldFound` (uncapped)
- Card: "GOLD" if ≥10, else "JUNK"

**Keys:**
- Call `inventory.addKeys(amount)` (9 key cap)
- Partial take if overflow
- Card: "KEY_RING" if >1, else "KEY"

**Food/Healing:**
- Max health = base 500 + 100 per level, capped at 9,999
- Positive: heal, clamp to level max
- Negative (poison): damage through `Damage::modify()` with gas flag (armor can convert to healing)
- Card: "FRUIT"/"MEAT"/"BADFRUIT"/"BADMEAT" based on amount

**Potions:**
- Call `inventory.addPotions(color_kind, amount)` (9 total cap, by color)
- Partial take if overflow
- Card: "MAGIC"

**Powerups (Weapon/Armor/Speed/Magic/Special):**
- Call `inventory.addPowerup()` with kind, flags, duration, strength
- Duration = `offer.amount * powerupTime` (character-specific multiplier)
- Activate immediately or queue based on `activatePowerups`
- Card: "SPECIALS" with type-specific sound

**Runestones:**
- Call `relics.addRune(id)` (each rune once only)
- Shared: all standing players gain it
- Card: "RUNESTONE"

**Crystals:**
- Handled separately in `PartyPickups::collect()` after `take()` returns
- Shared: all standing players increment their realm count
- Unlocks realm gate when threshold met
- Announces unlock (once per realm per playthrough)

**Gargoyle Keys:**
- Call `relics.addGargoylePiece(id)`
- Shared: all standing players gain one for their statues
- Card: "GOLDNICON"

**Legend Items:**
- Call `relics.addLegend(id)`
- Story progression items
- Card: "LEGEND"

**Scrolls:**
- Display page (no item kept)
- Outcome: `Shown` (not `Taken`)

### 6. Multi-Player Sharing
**Per-player items:** Gold, keys, potions, powerups awarded to collector only

**Party-wide items:** Crystals, runestones, gargoyle pieces shared among all standing players
- Fallen players already holding runestones keep them (don't count toward crystal gates)

**Theft complaints:** If opener ≠ taker, opener plays character-specific complaint voice

## Important Logic

- **Proximity-based every frame**: Detection runs during `PartyPickups::collect()` called from level update loop. No persistent "pickup zones"—just continuous collision tests.

- **Partial take handling**: Inventory overflow leaves remainder in level at same location. Example: 12 keys on 5-key pickup → 5 keys taken, 7 left as new pickup.

- **Powerup duration calculation**: `offer.amount * powerupTime` where `powerupTime` varies by character class (wizard has longer durations than warrior, etc.). Value is in ticks (1/30 second).

- **Armor vs poison**: Poison (negative food) is treated as gas damage. Armor powerups like "Gold Invulnerability" apply their armor value to reduce/negate poison and potentially convert to healing.

- **Lifetime gold tracking**: Separate from wallet. `save.progress().lifetime.goldFound` records all gold ever collected (uncapped), used for statistics/challenges. Wallet `save.gold` is capped at 99,999.

- **Collector reach adjustment**: When reaching into an open chest, collector position is adjusted to the chest's held item position so inventory distance checks work from the item's location, not the player's.

- **Grace period on thrown items**: Items thrown from chest/enemy can't be taken for `noGrabSeconds` (default varies by item type). `Item::noGrabSeconds` counts down each frame.

- **Burst effects**: Triggered after full item take (before removed from world):
  - Crystals: realm-specific gem burst (GETGEMORANGE, GETGEMRED, etc.)
  - Runestones: GETRUNE effect
  - Gargoyle pieces: GETGARG effect
  - Others: no effect

## External Dependencies

- **Database:** None directly; item types/definitions loaded from `WorldLayout::itemInfos()` and `WorldLayout::itemInstances()`.
- **Save system:** `CharacterSave` is modified in memory; persistence to disk handled elsewhere.
- **Archipelago:** Item randomization mappings exist (`ITEM_NAME_TO_MAPPING`) but actual integration into level item spawning not yet complete (TODO).

## Gaps / Unverified Findings

- **Archipelago integration completeness**: Mappings exist but actual randomized item injection into loose item placements is not yet implemented.
- **Dropped item lifecycle edge cases**: How items dropped by dead players or traps interact with the collection system (e.g., can they trigger partial takes?).
- **Challenge mode rules**: Whether challenge mode has special item handling beyond gold wallet checks.
- **Save persistence timing**: When exactly `CharacterSave` changes are written to disk/persistence layer.

