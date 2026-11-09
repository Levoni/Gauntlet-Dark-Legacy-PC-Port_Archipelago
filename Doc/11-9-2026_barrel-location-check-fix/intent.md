# Intent: Barrel Item Locations Not Reported to the Archipelago Server

## 1. Goal
When a seed has barrel randomization turned on, breaking an item-holding barrel and collecting its item must report that barrel's location as checked to the Archipelago server, so the multiworld sees the progress and the item the barrel was holding is counted as found. When the seed has barrel randomization turned off, barrels must behave as vanilla and report nothing.

## 2. Problem Context & User Experience
- **Current Behavior:** While playing a connected Archipelago seed, the player breaks an item-holding barrel and is given an item in game, but no location check for that barrel reaches the Archipelago server. The location stays unchecked for the rest of the multiworld, so the item it holds is never marked as found and other players are not credited with it.
- **Expected Behavior:** With the `barrel_randomization` slot option on, collecting the item from an item-holding barrel that the seed lists as a valid location sends exactly one location check for that barrel. With the option off, absent, or invalid, barrels stay vanilla and no check is sent for them. The slot option governs both halves of barrel behavior consistently: whether a barrel's contents are replaced and whether its location is reported.

## 3. Scope Boundaries
### In-Scope
- Reporting item-holding barrel locations as checked when the player obtains the barrel's item, for seeds with barrel randomization on.
- Confirming the `barrel_randomization` slot option is read and honored for both the in-game item replacement and the location check, with no check sent when it is off.
- Making sure the item granted by the barrel is not applied a second time when the server echoes the check back.
- Confirming a barrel location is reported only once per session, and only when the connection is ready and the seed lists the location as valid.
- Regression coverage so that barrel checks cannot silently stop being sent again.

### Out-of-Scope
- Changes to how chest, runestone, legend, gargoyle key, or other location types are reported, except where fixing barrels reveals the same defect.
- Changes to how barrel contents are chosen or displayed for vanilla (non-randomized) barrels.
- Plain, exploding, and poison barrels, which hold no item and are not locations.
- Changes to the Archipelago world definition, slot option names, or location and item tables.

## 4. Constraints
- Vanilla gameplay must be unchanged when barrel randomization is off or when the client is not connected in Archipelago mode.
- Item grants must not be duplicated: the player receives the barrel's item once, whether the item comes from the in-game pickup or from the server echo.
- A barrel location must never be reported for a barrel the seed did not treat as a valid location.
- Existing tests are the API contract and must continue to pass unchanged.

## 5. Verification & Acceptance Criteria
- [ ] With `barrel_randomization` on, breaking an item-holding barrel and collecting its item sends one location check for that barrel's location.
- [ ] Each barrel location is reported at most once per session, even if the barrel's item is collected by different players or the level is re-entered.
- [ ] With `barrel_randomization` off, absent, or not a boolean or 0/1, breaking and collecting from a barrel sends no location check.
- [ ] A barrel that is not listed as a valid location for the seed sends no check.
- [ ] No check is sent before the connection is ready or when Archipelago mode is not selected.
- [ ] The player receives the barrel's item exactly once, including after the server echoes the check.
- [ ] Chest, runestone, legend, and gargoyle key location reporting behaves as before.
