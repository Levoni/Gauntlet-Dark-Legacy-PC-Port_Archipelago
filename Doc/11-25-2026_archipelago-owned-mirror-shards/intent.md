# Intent: Archipelago-Owned Mirror Shards in Every Archipelago Session

**Outcome type:** Feature (changes existing behavior)

**Supersedes:** the shard-family rules in `Doc/10-31-2026_archipelago-progression-items-locations/` and `Doc/11-3-2026_mirror-shard-randomizer-locations/` wherever they make shard behavior depend on the shard randomization slot option. Where those documents conflict with this one, this one wins. Their item IDs, location IDs, names and ID-block rules stay valid.

## 1. Goal

In an Archipelago-mode session, mirror shards belong to the Archipelago session. What decides how a shard is earned is the seed — the locations the seed declares valid — and never the shard randomization slot option. A player who is granted a Mirror Shard by the server always ends up holding that shard, and a realm whose shard the seed does not offer still awards the game's own mirror shard when its boss falls.

This matters because a player was granted several Mirror Shards by the server while the shard randomization option was off, and the shards did nothing: they were recorded and shown as received, but the game kept using the shards its characters had earned on their own. The player lost real progress they had been given, and the option silently decided whether a seed could place shard rewards at all.

## 2. How It Should Work

- **The seed decides, not the option.** For each of the ten mirror shard locations (tower order 1 to 10 — Town, Mountain, Castle, Sky, Forest, Desert, Ice, Dream, Temple, Underworld), all of which stay in the randomization pool:
  - The seed declares that location valid → defeating that realm's boss reports the location to the server, and the shard is held once the server's item arrives.
  - The seed does not declare that location valid → defeating that realm's boss grants the game's default mirror shard for that realm, and nothing is reported to the server.
  - The server is expected to publish its location list before play starts, so the only case where the answer is not yet known is a boss defeated while the connection is down: the report is held and sent when the connection is back.
- **Server-granted shards always count.** A Mirror Shard received from the server is held immediately, whatever realm it belongs to and whether or not that realm's shard location is valid in the seed.
- **One owner of shard state.** In Archipelago mode, everything that asks "does the party hold this shard?" gets its answer from the Archipelago session's shard state: the tower's realm gating, the window ceremony, the party HUD, the inventory panel, the rune meter and Sumner's hints. Locally stored shard progress is not consulted while in Archipelago mode.
- **The option no longer steers anything.** The shard randomization slot value is still received and still written to the log for diagnostics, but no game decision depends on it — not whether shard locations are offered, not whether shard checks are reported, not which shards count.
- **Before the seed is in hand, nothing is held.** In an Archipelago-mode session with no seed data yet — the connection screen, or a dropped connection — the shard state reads as holding no shards, and shard-gated realms stay shut until the seed's data arrives.
- **Shard state is per session.** Each new connection starts from an empty shard state and is refilled from what the server replays. Shards the server granted come back on their own. A default shard that the server never granted is not carried across connections or seeds: it must be earned again by defeating that boss in that session.
- **Archipelago saves stay in Archipelago.** Held shards are still written into the characters' saved progress so the window ceremony keeps working, but a save written by an Archipelago game is marked as such and cannot be opened from Local or Netplay play, and an Archipelago game cannot open a save made outside Archipelago mode. Archipelago progress therefore never appears in another mode.

## 3. User Tasks & Experience

- **Trigger:** a player in Archipelago mode defeats a realm's boss, or the server grants a Mirror Shard while the player is playing.
- **Feedback:** the shard shows up everywhere shards already show — the tower's window ceremony, the party HUD, the inventory panel, the rune meter, Sumner's hints — and the item receipt the player was shown matches the shard they actually hold.
- **Action:** the player returns to the tower, or keeps playing where they are.
- **Completion:** the realms gated by shards (Temple, Underworld, Battlefield) open when the held shards meet the rule, with no reload needed for a shard received while the player is in the tower, and the window ceremony plays once for each newly held shard that has a ceremony (the window glass covers tower orders 1 to 8; the Temple shard completes the Underworld route instead, and the Underworld shard has no ceremony).

## 4. Scope Boundaries

### In-Scope

- Mirror shard ownership and every reader of it, in Archipelago mode only.
- Reporting a realm's mirror shard location when its boss falls, for every seed that declares that location valid, including holding and sending a report that was due while the connection was down.
- Granting the game's default mirror shard for realms whose shard location the seed does not declare valid.
- Treating server-granted Mirror Shards as held regardless of which realm or which locations the seed offers.
- Removing the shard randomization option's influence over game behavior while keeping its log entry.
- How shard state behaves before a seed is in hand, across reconnections, and against locally stored shard progress.
- Marking saves written in Archipelago mode and refusing them in other modes, in both directions.

### Out-of-Scope

- The Archipelago world (server) side: option definitions, the item pool, and which locations a seed declares valid. The player handles that separately, and the expectation is that the server always declares the shard locations of the available realms valid.
  - All ten mirror shard items and all ten mirror shard locations stay in the pool exactly as they are generated today.
- The realm unlock and level unlock families. Their slot options keep gating their own behavior exactly as they do today.
- Any game mode other than Archipelago mode. Normal single-player, netplay and non-Archipelago play keep their current mirror shard behavior.
- The mirror shard item IDs, location IDs, names and ID blocks, which stay as they are.
- The visual identity of the mirror shard item and the window ceremony's presentation.

## 5. Constraints

- Archipelago mode is the only mode whose shard behavior changes; every other mode must be untouched by this work.
- Existing item and location IDs, names and export formats must not change.
- Shard state must stay consistent for every reader at the same moment — no reader may fall back to locally stored shards while another uses the session's state.
- Shard state must remain safe to read while the player is mid-level, so a shard granted during a level takes effect on the next tower return, and immediately when the player is already in the tower.
- A shard location that a seed declares valid must never be unreachable: if the seed offers it, defeating that boss must be able to report it.
- Archipelago saves and non-Archipelago saves must never be interchangeable, so Archipelago shard progress cannot reach another game mode.
- The server is expected to publish its mirror shard location list. If it does not, the game must still leave every shard earnable through its default award rather than locking the player out.

## 6. Verification & Acceptance Criteria

- [ ] With the shard randomization option off, missing, false or malformed, a seed that declares a realm's shard location valid still has that location reported when the boss falls, and the server's Mirror Shard is held when it arrives.
- [ ] A Mirror Shard granted by the server is held and visible in the window ceremony, party HUD, inventory panel, rune meter and Sumner's hints, whatever the option value and whatever the seed's valid locations.
- [ ] A realm whose shard location the seed does not declare valid awards the game's default mirror shard when its boss falls, and no location is reported for it.
- [ ] Shard-gated realms (Temple, Underworld, Battlefield) open from held shards alone, whether the shard came from the server or from a default award.
- [ ] In an Archipelago-mode session with no seed data yet, no shards read as held and shard-gated realms are shut; they respond once the seed's data arrives.
- [ ] After a reconnection, server-granted shards are held again, and a default shard the server never granted is not held until re-earned in that session.
- [ ] A character's locally stored shard progress has no effect on shard answers in Archipelago mode.
- [ ] The shard randomization slot value appears in the log and no game decision changes with it.
- [ ] Playing the same character outside Archipelago mode awards and reads mirror shards exactly as it does today.
- [ ] A shard granted while the player is inside a level is held on the next return to the tower and its ceremony plays once; a shard granted while the player is in the tower takes effect without a scene reload.
- [ ] Realm unlock and level unlock behavior is unchanged, with their options on, off, or absent.
- [ ] All ten mirror shard locations, Temple and Underworld included, are reported when a seed declares them valid and award the default shard when it does not.
- [ ] A save written during an Archipelago session cannot be loaded by a Local or Netplay game, an Archipelago game cannot load a save written outside Archipelago mode, and a pre-existing save with no mark still loads normally outside Archipelago mode.
- [ ] A boss defeated at a valid location while the connection is down has its report held and sent when the connection is back, with no default shard awarded for it.
- [ ] In a session whose world publishes no location list, or an empty or malformed one, every shard is still earnable through the default award and no location is reported.
