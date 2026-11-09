# Intent: Apply Archipelago Received Items to Player Inventory

## 1. Goal
Items a player receives from the Archipelago multiworld (sent by other players or the server) should show up in every player's character inventory, so receiving an item has a real effect in the game. An item must never be given twice for the same receipt, whether it also came from a normal in-game pickup, from a reconnect, or from a restart.

## 2. User Tasks & Experience
- **Trigger:** The player connects to Archipelago, or another player (or the server) sends an item while connected.
- **Feedback:** The item appears in the character inventory of every player in the party. It is applied right away when possible. If that is much more involved than waiting, applying it when the player is next in play is acceptable.
- **Action:** The player uses the item as they would any other inventory item.
- **Completion:** The inventory reflects each received item exactly once, no matter how many times the player reconnects, restarts the game, or starts a new game against the same multiworld.

### Behavior details
- **Previously received items are not re-applied.** On connection, Archipelago re-delivers items the player already received. Only items not obtained before are applied. This memory persists across game restarts and new games.
- **Items from the player's own in-game pickups are not applied twice.** If an item was obtained through normal gameplay (chest, standing item, or other in-game route), the matching Archipelago notification is ignored. For now, the same item may still be received again in-game if it comes from a different source.
- **Trap items from other players.** When another player sends a death trap or bomb trap, the receiving player gets a poison apple in their inventory instead of the trap being spawned.
- **Trap items from in-game locations.** When a death or bomb trap is randomized into a location in the player's own game, it still spawns as it does today.
- **Co-op.** Received items go to every player in the party.
- **Chest checks.** A chest's location check is sent when its item is picked up, not when the chest is opened, provided this change is not too invasive.

## 3. Scope Boundaries
### In-Scope
- Applying items received from Archipelago to every party member's character inventory.
- Remembering which Archipelago items and checked locations have already been handled, across sessions and new games, so nothing is applied twice.
- Ignoring the Archipelago echo of items already obtained through an in-game pickup.
- Giving a poison apple in place of death and bomb traps received from other players.
- Moving the chest location check from chest-open to item pickup, if not too invasive.

### Out-of-Scope
- Changing how death and bomb traps behave when randomized into a location in the player's own game.
- Preventing the same item from being received in-game a second time from a different source.
- Changes to how other item types are randomized or placed.

## 4. Constraints
- Existing in-game pickup behavior and existing location-check behavior must keep working.
- The "already handled" memory must survive restarts and new games for the same multiworld.
- Prefer the least invasive approach to timing: immediate application unless deferral is much simpler.

## 5. Verification & Acceptance Criteria
- [ ] An item sent by another player appears in every party member's inventory.
- [ ] Reconnecting to the same multiworld does not re-apply items that were already received.
- [ ] Restarting the game or starting a new game and reconnecting does not re-apply previously received items.
- [ ] An item picked up in-game does not get applied again when Archipelago reports it back.
- [ ] A death or bomb trap sent by another player gives a poison apple instead of spawning a trap.
- [ ] A death or bomb trap randomized into a local location still spawns as before.
- [ ] A chest's location check is sent on item pickup rather than chest open (if included).
