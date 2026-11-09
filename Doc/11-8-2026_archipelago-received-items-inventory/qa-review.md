# QA Review: Apply Archipelago received items to player inventory

Reviewer: independent QA agent (static review of the uncommitted working tree vs HEAD on `feat/archipelago`). Findings: 10 (0 critical, 3 high, 4 medium, 3 low).

## High findings: all resolved

| Finding | Resolution |
|-|-|
| Received items lost when a member leaves the level fallen or the level is abandoned (`entrySave` not updated) | `applyReceivedItem` also gives non-food items to each member's `entrySave` (`ReceivedRecipient::entry`). Tests: "a received item also reaches the level-start image, food excepted", "pending receipts go to every member who has not departed". |
| Ledger written at shutdown without a party save, so a clean quit mid-level lost items | `persistArchipelagoChecks(withReceived)`: the ledger is written only from `saveLocalParty` (when no save failed). Shutdown writes only the checked locations. |
| A chest destroyed with its item still inside never reports its location | `LevelFixtures` reports the chest location when it discards the held item, with `obtained = false` so the item's echo is still applied. `checkLevelLocation` got an `obtained` parameter (default true). |

## Medium and low findings

| Finding | Status |
|-|-|
| Apply path / chest pickup route lack integration tests | Partly fixed: `applyPendingReceipts` now has tests (departed filtering, entry image, nothing drained when no recipient). The chest pickup flow through `PartyPickups::take` and the scene wiring remain manual checks (see the plan, Tasks 4 and 6). **Accepted risk.** |
| Applied inside the shared simulation step with no netplay guard | **Accepted:** online play is out of scope for this story (intent, spec section 3). Must be handled in the online story before Archipelago runs online. |
| A stale expected echo can swallow a later legitimate receipt if the local checked file was lost | **Accepted:** requires losing `archipelago-checked.json` while the server still has the check; the outcome is one missed filler item at worst. |
| Switching seed or slot within one process does not reload that identity's ledger; narrow reconnect race at identity change | **Accepted:** the single-file limitation is shared with checked locations; ledger-to-save reconciliation is out of scope. |
| Items dropped silently when every member has departed | Fixed: nothing is drained when there are no recipients. Test added. |
| Ledger load does not bound `processed` | **Accepted** (hand-edited file only). |
| Only the last recipient's card text is kept | **Accepted:** every recipient of one item gets the same card. |

## Verification after fixes
`[receipts]` (35 cases), `[archipelago]` (322 cases) and `[chests]` (23 cases) all pass. Not verified: lint (`scripts/lint.py` produced no output), the manual in-game checklist, and online play.
