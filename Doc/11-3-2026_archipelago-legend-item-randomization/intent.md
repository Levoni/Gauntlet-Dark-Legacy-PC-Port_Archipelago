# Intent: Randomize Legend Item Locations in Archipelago Runs

## 1. Goal
When a player starts an Archipelago run, Legend-type item locations should participate in
the multiworld item shuffle the same way chests, runestones, and gargoyle keys already do,
but only when the seed opts in. This lets seed authors include Legend items as randomized
checks, so the items found at Legend locations can be anything the multiworld placed there
rather than always the original legend item.

## 2. User Tasks & Experience
- **Trigger:** A player connects to an Archipelago seed whose slot data turns the
  `legend_randomization` setting on.
- **Feedback:** During play, a Legend location that the seed chose to randomize yields the
  multiworld item placed there instead of its original legend item; a Legend location the
  seed did not randomize still yields its original legend item.
- **Action:** The player reaches and collects Legend locations during normal play, exactly
  as they do today.
- **Completion:** Each Legend location grants the correct item for the run: the shuffled
  multiworld item when that location was randomized, or the original legend item when it
  was not.

## 3. Scope Boundaries
### In-Scope
- Treating Legend-type locations as eligible for Archipelago randomization, gated by a
  per-seed setting.
- Honoring the `legend_randomization` slot-data setting as the on/off switch for whether
  Legend locations participate at all.
- Honoring the seed's reported valid locations so that only the Legend locations the seed
  confirmed should be randomized are randomized; any other Legend location stays as its
  original legend item.
- Leaving Legend locations as their original legend items whenever the setting is off.

### Out-of-Scope
- Adding, removing, renaming, or re-mapping Legend locations. Every Legend location is
  already present in the existing location mapping and is referenced from there.
- Changing how other location types (chests, barrels, runestones, gargoyle keys, beat-level,
  crystal-type) are randomized.
- Introducing new progression items, inventory behavior, or boss-weakening logic tied to
  legend items.
- Defining or changing how the seed/world decides which Legend locations to include; the
  run only reacts to the setting and the valid-location list the seed sends.

## 4. Constraints
- **Setting name:** The on/off switch is the slot-data setting `legend_randomization` as
  sent by the seed. This exact name is an external contract and must be honored as given.
- **Opt-in by default-off:** When `legend_randomization` is absent, off, or not a usable
  on/off value, Legend locations stay vanilla.
- **Valid-location agreement:** A Legend location is randomized only when
  `legend_randomization` is on and that location is among the seed's reported valid
  locations; otherwise it stays its original legend item. This mirrors the existing
  gargoyle-key behavior.
- **Consistency with existing randomization:** Legend randomization should follow the same
  overall approach already used for gargoyle-key location randomization so player-facing
  behavior stays predictable across location types.

## 5. Verification & Acceptance Criteria
- [ ] With `legend_randomization` off (or unset), every Legend location grants its original
      legend item.
- [ ] With `legend_randomization` on, a Legend location that is in the seed's valid locations
      grants the multiworld item placed there.
- [ ] With `legend_randomization` on, a Legend location that is not in the seed's valid
      locations grants its original legend item.
- [ ] Turning on `legend_randomization` changes only Legend locations; chests, barrels,
      runestones, gargoyle keys, and other location types behave exactly as before.
- [ ] A Legend location that is randomized reports its check to the multiworld like other
      randomized locations do.
