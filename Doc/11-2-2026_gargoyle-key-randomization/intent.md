# Intent: Gargoyle Key Location Randomization

## 1. Goal

Let an Archipelago run replace the item shown at Gargoyle key locations with the item the
Archipelago seed placed there, so that an eligible Gargoyle key location presents the
seed-assigned item in the level instead of the vanilla Gargoyle key. This brings Gargoyle keys
in line with the other randomizable location kinds for the purpose of what appears in the level,
controlled by the player's slot settings.

## 2. User Tasks & Experience

- **Trigger:** The player reaches a Gargoyle key location during a level in an Archipelago run.
- **Feedback:** When the location is eligible for randomization, the level presents the
  seed-assigned item at that location rather than the vanilla Gargoyle key. When it is not
  eligible, the vanilla Gargoyle key is shown as it is today.
- **Action:** The player continues the run and encounters the replaced item in the level.
- **Completion:** Each Gargoyle key location shows either the seed-assigned item (eligible) or
  the vanilla Gargoyle key (not eligible), according to the behavior rules below.

## 3. Behavior Rules

A Gargoyle key location has its in-level item replaced only when **both** conditions hold:

- The run's Gargoyle-key randomization slot setting is on.
- That specific Gargoyle key location is present in the run's set of valid locations.

From this, the following cases define the intended behavior:

- **Setting off:** Every Gargoyle key location shows the vanilla Gargoyle key, regardless of
  valid locations.
- **Setting on, location in valid locations:** That Gargoyle key location shows the
  seed-assigned item.
- **Setting on, location not in valid locations:** That Gargoyle key location shows the vanilla
  Gargoyle key.

Eligibility is evaluated per location, so a single run may replace the item at some Gargoyle key
locations while leaving others vanilla, depending on which ones the seed marked as valid.

## 4. Scope Boundaries

### In-Scope

- Replacing the in-level item shown at Gargoyle key locations with the seed-assigned item in an
  Archipelago run.
- Gating that replacement on the Gargoyle-key randomization slot setting combined with the run's
  valid-location set, evaluated per location.
- Reusing the Gargoyle key locations already defined in the location mapping as the set of
  locations this feature can act on.

### Out-of-Scope

- Sending the Archipelago location check when a Gargoyle key location is collected; this is
  handled in a future story.
- Applying or granting the item the player receives from Archipelago; this change only governs
  which item is shown in the level.
- Changing which Gargoyle key locations exist or adding new ones.
- Changing how Gargoyle keys gate progression in the game (the gargoyle gates and their
  requirements are unchanged).
- Randomizing other location kinds (chests, runestones, barrels, legends, crystals, etc.) or
  altering their existing behavior.
- Defining how a seed decides which Gargoyle key locations are valid; this feature only honors
  the valid-location set the run provides.

## 5. Constraints

- The Gargoyle-key randomization slot setting is identified by the slot-data key
  `gargoyle_key_randomization`, matching the naming of the existing randomization toggles.
- The feature must rely on the Gargoyle key locations already present in the location mapping
  rather than introducing a separate source of truth for those locations.
- When replacement does not apply to a location, that location's vanilla behavior must be
  preserved unchanged.

## 6. Verification & Acceptance Criteria

- [ ] With the Gargoyle-key randomization setting off, every Gargoyle key location shows the
      vanilla Gargoyle key, regardless of the valid-location set.
- [ ] With the setting on, a Gargoyle key location that is in the valid-location set shows the
      seed-assigned item in the level.
- [ ] With the setting on, a Gargoyle key location that is not in the valid-location set shows
      the vanilla Gargoyle key.
- [ ] Within a single run where the setting is on, Gargoyle key locations that are in the
      valid-location set show the seed-assigned item while those that are not remain vanilla.
- [ ] Non-Gargoyle-key locations (chests, runestones, and others) behave exactly as they did
      before this feature.
