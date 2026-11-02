# Feature Discovery: Chest Data Loading and Item Swapping

**Date**: October 2026  
**Investigation Scope**: Chest system architecture and item content modification points  
**Status**: Complete

## Summary

Investigated how Chests load their contained items from level data and identified the available points where chest contents can be modified to swap items for new ones (e.g., for Archipelago randomizer integration).

## Scope

The investigation covers:
- How chests are initialized with item data from level layouts
- When and how chest contents are resolved (especially random lists)
- The execution path from chest opening to item spawning
- Available APIs for modifying chest contents at runtime

## Relevant Code

| File | Symbol | Purpose |
|------|--------|---------|
| `src/game/world/Chests.h` / `.cpp` | `Chests::bind()`, `Chests::update()`, `Chests::resolveContents()` | Core chest system: binding, opening, contents resolution |
| `src/engine/assets/WorldLayout.h` | `ItemInfo`, `ItemInstance` | Item type/subtype definitions and level placement data |
| `src/game/screens/LevelFixtures.cpp` | `dispatchChestEvent()`, `placeItemRecord()` | Chest event handling and item spawning |

## Execution Flow

### Phase 1: Level Load (Chests::bind)

```
Chests::bind()
  ├─ Iterates WorldLayout::itemInstances()
  ├─ For each container item (type ItemInfo::kContainer):
  │   ├─ Creates Chest struct
  │   ├─ Extracts initial contents from instance parameter[0] (s16)
  │   ├─ Extracts count from instance parameter[4] (s16)
  │   └─ Places chest figure and collision box
  └─ Returns success if any chests were added
```

**Key Data Points:**
- `chest.contents`: Item record index (from authored level data)
- `chest.count`: Quantity (keys, stack size, or gold amount)
- `chest.instance`: Original instance ID for parameter access

### Phase 2: Runtime Resolution (Chests::update → resolveContents)

When a visitor opens a shut chest:
1. `Chests::resolveContents()` is called with `chest.contents` and current RNG seed
2. If `contents` points to a `kChoiceList` item:
   - A random pick is made from its `ItemInfo::choices` vector
   - RNG seed is advanced by `kSeedStep` (439)
   - Process repeats (max 8 hops) for nested lists
3. Final resolved record is stored back into `chest.contents`

**Properties:**
- **Deterministic**: Same seed + same instance index = same outcome
- **Irreversible**: Once a chest is opened, its resolved contents replace the original
- **Seed-based**: Affects all random outcomes in a level consistently

### Phase 3: Item Spawn (dispatchChestEvent in LevelFixtures.cpp)

```
ChestEvent::Kind::Opened
  ├─ event.contents = resolved item record index
  ├─ Calls world.placeItemRecord(device, event.contents, event.position, chest.count)
  │   └─ Creates physical pickup at position
  │   └─ Applies item properties (health, armor, gold amount)
  └─ Chest is removed or marked gone
```

## Important Logic

### ItemInstance Parameters (byte offsets)

```cpp
struct ItemInstance {
  std::array<u8, 12> params;  // Interpretation varies by item type
};

// For chests/containers:
// Bytes 0–1: Item record index (contents)
// Bytes 4–5: Count/quantity (keys, stack size, gold)
// Other bytes: Item-specific metadata
```

### ItemInfo Structure

```cpp
struct ItemInfo {
  s32 type;           // kPowerup, kContainer, kChoiceList, etc.
  s32 subtype;        // kGold, kRunestone, kKey, etc.
  std::string name;   // "GOLD", "KEY", "CHEST", etc.
  s32 value;          // Gold amount, armor points, etc.
  std::vector<s32> choices;  // For kChoiceList: indices to pick from
};
```

### Key Constants

```cpp
static constexpr s32 kChoiceList = -1;      // Not an item; a randomizable list
static constexpr s32 kSeedStep = 439;       // RNG advance per pick
static constexpr s32 kTransmuted = 1;       // Transmute subtype marker
```

## Available Content Modification APIs

### 1. `Chests::changeContents(usize index, s32 record, ...)`

**When**: Chest must be shut (`state == kShut`)  
**What it does**:
- Swaps `chest.contents` to new record
- Optionally loads a new visual figure
- Preserves chest state for opening

**Use case**: Archipelago randomization, potion transmutation  
**Impact**: Affects only the specific chest

### 2. `Chests::transmute(usize index, s32 record, f32 power)`

**When**: Chest must be shut  
**What it does**:
- Swaps `chest.contents` to new record
- Makes chest "wobble" (rock animation) based on power
- Updates **all chests of the same `info` type** to subtype `kTransmuted`

**Use case**: Magic transmutation with side effects  
**Impact**: Potentially affects multiple chests of the same authored type

### 3. Direct Access (`m_sim.chests[index].contents = record`)**

**When**: Any time (no validation)  
**What it does**: Directly mutates the contents field  
**Caution**: Bypasses state checks; can cause undefined behavior if chest is mid-animation

## Entry Points for Archipelago Integration

The `ArchipelagoClient` currently provides:
- Location-to-chest mapping (e.g., "Chest 1" → instance 31)
- Item name-to-game-item mapping (e.g., "Gold" → ItemInfo subtype 1)

**Missing**: No hook exists to apply Archipelago randomization to chest contents. Integration would require:

1. After `LevelFixtures::load()` calls `m_chests.bind()`:
   - Query Archipelago server for chest location contents
   - For each chest, call `changeContents(index, newRecord, ...)`

2. Or: Modify `Chests::bind()` to accept a randomization callback

3. Or: Add a new `randomizeContents(map<index, record>)` batch method

## Gaps / Unverified Findings

- **Persistence across levels**: Chests support `LocalSnapshot` for save/restore, but no mechanism exists to preserve Archipelago-specific item swaps when transitioning between levels.

- **Choice list seeding**: The RNG seed behavior is deterministic and tied to the level's `m_sim.seed` field, but unclear if this is reset per level or persists across saves.

- **Transmutation scope**: `transmute()` modifies the subtype of **all chests of the same `info` type**. Unclear if this is intentional or a side effect to preserve for compatibility.

- **Retail behavior**: Comments in code reference original game functions (e.g., "ItemTouch (8005D730)"), but the exact chest-opening behavior in the original Gauntlet is not verified here.

## Related Existing Documentation

- `README.md` — General project overview
- `AGENTS.md` — Agent workflow standards (mentions Archipelago but no chest integration details)
- `LEVEL_DATA_README.md` — Level data format (may reference item instances)

No existing documentation on chest randomization or Archipelago integration patterns was found.

---

**Commit SHA (if applicable)**: [Document version captured during investigation]

**Next Steps for Implementation**: Clarify whether to use `changeContents()`, `transmute()`, or a new batch method; determine persistence requirements across level transitions.
