# Intent: Runestone Pickup Does Not Send Archipelago Location Check

## 1. Goal
When a player picks up a runestone that is an Archipelago location, the game reports that location as checked to the Archipelago server, the same way chest locations are reported. This keeps the multiworld in sync, so the item randomized to that location is credited and progression that depends on it works for everyone in the session.

## 2. Problem Context & User Experience
- **Current Behavior:** In the Town - Fields level, the player picked up a runestone location while connected to the Archipelago server in a single-player game. The in-game pickup behaved as expected and the player received the item randomized to that location (a keyring). The game wrote no log entry about the location check, and the Archipelago server logged no received check. The location was never reported as checked.
- **Expected Behavior:** Picking up the runestone location produces a local log entry for the location check, like chest locations do. The Archipelago server receives the check and logs it, like it does for chest locations.

## 3. Scope Boundaries
### In-Scope
- Reporting the location check to the Archipelago server when a runestone location is picked up, observed in Town - Fields.
- Local log output for the runestone location check, consistent with chest location checks.
- Confirming the server receives the check.

### Out-of-Scope
- Receiving items from Archipelago. This is out of scope now and stays out of scope.
- Changes to chest location checks or other location types that already report correctly.
- Changes to how the randomized item is shown or granted to the player locally.

## 4. Constraints
- Runestone location checks must follow the same reporting and logging behavior players and maintainers already see for chest locations.
- Existing behavior for locations that already report correctly must not change.
- The location must be reported once per pickup and must not be reported for pickups that do not count as that location.

## 5. Verification & Acceptance Criteria
- [ ] Picking up the Town - Fields runestone location while connected to an Archipelago server writes a local log entry for the location check.
- [ ] The Archipelago server logs that it received the location check from the game.
- [ ] The player still receives the randomized item locally, as before.
- [ ] Chest location checks continue to be sent and logged as before.
