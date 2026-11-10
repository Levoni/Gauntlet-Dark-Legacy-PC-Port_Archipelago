# Intent: Randomized Barrel Location Check Not Sent When Death Is Spawned

## 1. Goal
When a player destroys a randomized barrel that releases Death, the barrel's location check is reported to the Archipelago server, because there is no pickup to collect. Players should never lose progress in the multiworld because of what happened to come out of a barrel.

## 2. Problem Context & User Experience
- **Current Behavior:** A tester destroyed a barrel that had been randomized as an Archipelago location. The barrel spawned Death, and the location check was not sent to the server. The barrel's item was never delivered to the multiworld, and the location stayed unchecked.
- **Expected Behavior:** Destroying a randomized barrel whose content is Death sends its location check, since Death cannot be picked up. Barrels with normal pickups keep sending their check only when the pickup is picked up. Death is still spawned as it is today.

## 3. Scope Boundaries
### In-Scope
- Sending the location check for a randomized barrel when destroying it spawns Death. Death is the only randomized barrel content whose check timing changes: it is sent on destruction/spawn.
- Keeping Death's spawn behavior from a barrel unchanged.

### Out-of-Scope
- Changes to how barrels are randomized or which barrels are locations.
- Changes to the behavior of barrels that spawn normal pickups. Their checks continue to be sent only when the pickup is actually picked up, not when the barrel is destroyed.
- Changes to Death's behavior, difficulty, or spawn rules.
- Location checks for other object types (chests, pickups, and so on), unless the same defect is found there and the user separately requests it.

## 4. Constraints
- A randomized barrel's location check must be sent only once per location, with no duplicates if the barrel is revisited or the level is reloaded.
- Existing behavior for connected and unconnected (offline) play must stay as it is.
- Existing automated tests are the behavioral contract and must keep passing.

## 5. Verification & Acceptance Criteria
- [ ] Destroying a randomized barrel that spawns Death sends that barrel's location check to the server.
- [ ] Death still spawns from that barrel as before.
- [ ] Destroying a randomized barrel that spawns a normal pickup still does not send its check until that pickup is actually picked up.
- [ ] The check is not sent twice for the same barrel.
- [ ] The location shows as checked on the server after the barrel is destroyed.
