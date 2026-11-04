# Intent: Mirror Shard Randomizer Locations

## 1. Goal

Make each mirror shard that the vanilla game awards for defeating a specific boss
available as an Archipelago randomizer location, so that when the
`shard_item_randomization` slot flag is enabled, the multiworld can place a
randomized item at each of those shards. The shard items are already present in
the Archipelago item pool; this effort adds the matching locations so the pool
has somewhere to place them.

When `shard_item_randomization` is disabled, the game continues to award mirror
shards to the player exactly as it does in the vanilla game, with no change in
behavior.

## 2. User Tasks & Experience

- **Trigger:** A seed is generated with `shard_item_randomization` enabled, and a
  player connects to that multiworld.
- **Feedback:** From the multiworld's perspective, each vanilla mirror shard now
  appears as a distinct, named location that the generator can treat as a valid
  placement target for a randomized item.
- **Action:** The player progresses through the game toward the boss encounters
  that award mirror shards in the vanilla game.
- **Completion:** Every mirror shard that the vanilla game grants for beating a
  specific boss has a corresponding, uniquely identifiable Archipelago location
  that the seed recognizes as valid.

## 3. Scope Boundaries

### In-Scope

- Defining an Archipelago location for each mirror shard that the vanilla game
  awards for defeating a specific boss, matching the set of mirror shard items
  already in the Archipelago pool.
- Each shard location being uniquely identifiable and keyed to the specific boss
  reward it represents (tower order), consistent with how the existing mirror
  shard items are identified.
- Associating each shard location with the boss level the player enters to defeat
  that boss, and naming it `<Realm> - Mirror Shard`.
- Ensuring each shard location is recognized as a valid location for the seed, so
  the randomizer can place an item there.
- Preserving vanilla behavior when `shard_item_randomization` is off: shards are
  awarded to the player on boss defeat as they are today.

### Out-of-Scope

- Sending a location check to the Archipelago server when a player earns a mirror
  shard. (A later story.)
- Applying or granting the randomized item that the server places at a shard
  location when the player reaches it. (A later story.)
- Any change to how mirror shard items are received from the server or applied to
  the player's state.
- Changes to other location categories (chests, barrels, runestones, legends,
  gargoyle keys, beat-level, crystal-type).
- Any change to the generator/world side of the Archipelago item pool, which
  already contains the mirror shard items.

## 4. Constraints

- The set of shard locations must correspond one-to-one with the mirror shards the
  vanilla game awards for beating specific bosses, and with the mirror shard items
  already in the Archipelago pool.
- Shard locations must coexist with the existing location categories without
  colliding with or altering their identifiers or behavior.
- The feature must gate on the existing `shard_item_randomization` slot flag, which
  is already read from slot data; no new slot flag is introduced.

## 5. Verification & Acceptance Criteria

- [ ] There is exactly one Archipelago location for each mirror shard that the
      vanilla game awards for defeating a specific boss, matching the count and
      identity of the mirror shard items already in the pool.
- [ ] Each shard location is uniquely identifiable and tied to the specific boss
      reward (tower order) it represents.
- [ ] Each shard location is reported as valid for a seed that has
      `shard_item_randomization` enabled, so the randomizer can place an item
      there.
- [ ] When `shard_item_randomization` is disabled, mirror shards are awarded to the
      player on boss defeat exactly as in the vanilla game, with no behavioral
      change.
- [ ] No existing location category's identifiers or behavior is changed by the
      addition of shard locations.
