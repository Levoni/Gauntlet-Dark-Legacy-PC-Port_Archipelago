# Intent: Scout only locations that exist in the seed

## 1. Goal
In Archipelago mode, the game asks the server about chest locations only when they exist in
the player's generated seed, so the server never errors and chest assignments arrive. This
keeps working as generation settings change which chests are included.

## 2. Problem Context & User Experience
- **Current Behavior:** After connecting, the game scouts every chest location it knows
  (1467). The seed only contains a subset chosen by generation settings. The server raises an
  error on the first location that is not in the seed ("No location 1 for player 1") and
  drops the connection. No assignments are received, the client reconnects but never scouts
  again, and every chest stays vanilla ("kept vanilla (no assignment yet)").
- **Expected Behavior:** The game scouts only locations that the seed reports as valid. The
  server answers without error and chests in the seed receive their Archipelago items. After
  a reconnect the game learns the valid locations again and scouts again.

## 3. Scope Boundaries
### In-Scope
- Using the seed's list of valid locations, provided by the Gauntlet Dark Legacy world in
  slot data, to decide which locations are scouted.
- Skipping scouting, keeping all chests vanilla, and reporting it in the log when a seed
  provides no valid locations.
- Learning the valid locations and scouting again after every successful reconnect.

### Out-of-Scope
- Changes to the Archipelago world's generation logic or which settings exist.
- Changes to the bundled Archipelago client library.
- Duplicated chest log lines at level start (tracked separately).
- Sending location checks when chests are opened.

## 4. Constraints
- The bundled Archipelago client library must not be modified or patched.
- The game must never scout a location the seed has not reported as valid.
- Local and netplay games are unaffected.

## 5. Verification & Acceptance Criteria
- [ ] Connecting to a seed with a restricted location set causes no server error.
- [ ] Every scouted location is one the seed reported as valid.
- [ ] Chests in the seed show their assigned items at level start.
- [ ] A seed without valid locations triggers no scouting, a logged warning, and vanilla chests.
- [ ] After a reconnect, valid locations are refreshed and scouting happens again.
