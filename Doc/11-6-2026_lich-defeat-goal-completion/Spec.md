# Spec: Report Archipelago Goal Completion When the Lich Is Defeated

Source intent: `intent.md` (same folder). Builds on `Doc/11-3-2026_mirror-shard-randomizer-locations/` and `Doc/11-4-2026_send-location-checks-on-visit/`, which added the mirror-shard locations and the `notify*` send path (`notifyShardEarned`, `notifyLevelBeaten`, `notifyCrystalTypeComplete`) wired into `BossSequence::fallen`.

## 1. Overview

In Archipelago, a seed's win is modeled as an **event location** ("Lich defeated") holding the event item **"Victory"**. Event locations have no real location id and are never sent with a `LocationChecks` packet; reaching the win is reported with a `StatusUpdate` carrying `ClientStatus.CLIENT_GOAL`. The client already wraps this as `ArchipelagoClient::completeStory()`, which calls `AP_StoryComplete()` (verified in `external/APCpp/Archipelago.cpp`: `StatusUpdate` with `status = 30` / `CLIENT_GOAL`).

Today the game recognizes every boss defeat in `BossSequence::fallen` and already fires `notifyShardEarned(order)` there, but it never reports goal completion. So beating the randomizer leaves the slot marked incomplete in the multiworld.

This effort adds one thing: when the **Lich** (the town realm's boss, `bossType` 41) is defeated in Archipelago mode while connected, the client reports goal completion via `completeStory()`. The report is introduced through a new, boss-keyed client entry point shaped so other required bosses can be added later from slot data, but this story hard-codes the Lich only.

The user is a player beating a seed in Archipelago mode. There is no second consumer: nothing is exported and no table changes.

## 2. Goals

- G1. Report goal completion (`completeStory()` / `CLIENT_GOAL`) to the server when the Lich (`bossType` 41) is defeated.
- G2. Fire the report from the existing boss-defeat site (`BossSequence::fallen`), once per defeat event, alongside the existing `notifyShardEarned` call.
- G3. Introduce a boss-keyed client entry point (analogous to the `notify*` family) that today selects only the Lich, but is shaped so future required bosses can be chosen from slot data without changing the `fallen` call site.
- G4. Gate the report so it only fires in Archipelago mode while connected; leave vanilla behavior and the local victory sequence unchanged.

## 3. Non-Goals

- Making the required/goal bosses configurable from slot data. The entry point allows it later; this story hard-codes the Lich.
- Reporting completion for any other boss (Dragon, Chimera, Genie, Spider, Yeti, Wraith, Fiend, the Temple's Altar boss, or the tower's final bosses Skorne/Garm).
- Changing the mirror-shard, beat-level, or crystal-type location checks, their ids, or any location table or export.
- Introducing a new location id or sending a `LocationChecks` packet for this event.
- Receiving or applying items from the server, or any scouting/swap/placement change.
- Any new UI, on-screen message, sound, or feedback for goal completion.
- Persisting or de-duplicating the goal report across sessions beyond what `completeStory()` / the server already tolerate.

## 4. Users and Personas

| User | Relationship to this feature |
|-|-|
| Player in Archipelago mode | Defeats the Lich and has their slot's goal reported complete to the multiworld. Sees no local change beyond vanilla. |
| Developer of the future slot-data goal story | Relies on the new entry point being boss-keyed and on the `fallen` call site passing the defeated boss, so only the client's boss-selection logic needs to change later. |

## 5. User Experience

This story adds no player-visible in-game behavior; it only talks to the server.

| Situation | Result |
|-|-|
| Archipelago mode off | Defeating the Lich plays exactly as vanilla. Nothing is reported. |
| Archipelago mode on, not connected | Defeating the Lich plays as vanilla locally. No report is sent (`completeStory()`'s not-connected guard logs a warning and returns). |
| Archipelago mode on, connected, Lich defeated | The slot's goal is reported complete (`CLIENT_GOAL`). The multiworld reflects the completed goal per the room's settings. The local victory sequence, shard grant, wizard visit, and tower return are unchanged. |
| Archipelago mode on, connected, any other boss defeated | No goal report. (That boss's existing mirror-shard notification is unaffected.) |

## 6. Functional Requirements

- FR-001. When the Lich (`bossType` 41) is defeated in `BossSequence::fallen`, the client reports goal completion via `completeStory()`.
- FR-002. The report fires only for `bossType` 41. Every other `bossType` reaching `fallen` reports nothing.
- FR-003. The report is routed through a new static client entry point (the "notify boss defeated" entry point) shaped like the existing `notify*` family: it takes the defeated boss's identity, decides internally whether that boss completes the goal, and only then calls `completeStory()`.
- FR-004. The entry point reports nothing unless Archipelago mode is selected (`m_archipelagoModeSelected`) and there is an active client instance, matching the first guards of `notifyShardEarned`/`notifyLevelBeaten`.
- FR-005. The entry point gates the report on connection using `isConnected()` (true for both `Connected` and `Authenticated`), the same predicate `completeStory()` uses, and reports only by calling `completeStory()`; it does not send `CLIENT_GOAL` by any other path. The entry point's own `isConnected()` check exists so the once-per-session guard is set only on a connected attempt (FR-011); `completeStory()`'s internal `isConnected()` guard remains unchanged as a second line of defense.
- FR-006. The mechanism is `completeStory()` / `AP_StoryComplete` / `CLIENT_GOAL`. No new location id is defined and no `LocationChecks` packet is sent for this event.
- FR-007. Reporting completion does not alter the local outcome of defeating the Lich: the shard grant, `BossVictory` sequence, wizard visit, and return to the tower run exactly as they do today.
- FR-008. The entry point fires from the same `fallen` path that already calls `notifyShardEarned(order)`, so any party member landing the finishing blow triggers it, once per boss-defeat event (guarded by the existing `m_victory.state().running()/finished()` early return in `fallen`).
- FR-009. The entry point returns a value that is "reported" only when it actually invoked `completeStory()` on a connected client this call, and "no report" in every other case (not a goal boss, mode off, no active client, not connected, or the once-per-session guard already set). This mirrors the `std::optional` return shape of the `notify*` family and lets the call site and tests distinguish an actual report from a no-op.
- FR-010. The goal is reported at most once per session. A once-per-session guard on the client records that the goal was reported and suppresses any later report, so re-entering `fallen` for the Lich (e.g. a checkpoint rewind and replay) sends no second `CLIENT_GOAL`. Re-entry never crashes or errors.
- FR-011. The once-per-session guard is set only after a report is actually attempted against a connected client (i.e. after `completeStory()` is invoked while `isConnected()` is true), not merely because the entry point recognized the goal boss. A Lich defeat while the client is not connected does not consume the one allowed report, so a later defeat once connected can still report. (See FR-005 for the connection guard.)
- FR-012. The once-per-session guard resets on every (re)connection, following the same lifecycle as the existing one-shot flags (`m_scoutsRequested`, `m_sessionBound`, reset in `onItemClear`), so a reconnect can report the goal again.

## 7. Product Behavior

- The Lich is the town realm's boss. Its boss level is `LEVELG5`, tower order 1, `bossType` 41 (consistent with `LegendItems.cpp` row `{41, 7, ...}` and the mirror-shard spec row "1 | Town - Mirror Shard | LEVELG5 | Lich").
- `BossSequence::fallen` reads `const LevelInfo* level = r.world.level();` and already uses `level->bossType` (e.g. the `level->bossType < 42` branches for the boss key effect and sound). The new entry point is called with `level->bossType`.
- The report is additive next to the existing line:
  ```cpp
  archipelago::ArchipelagoClient::notifyShardEarned(order);
  archipelago::ArchipelagoClient::notifyBossDefeated(level->bossType); // new
  ```
  (Exact name/signature decided in the plan; see section 20 A1.)
- Behavior with the mode off, or connected but not the Lich, is vanilla / no report. With the mode on, connected, and the Lich defeated, the only observable effect is the server-side goal, reported at most once per session.

## 8. Data Model

No new persisted data, location id, item, slot-data key, or table row. The new artifacts are one static member function on `ArchipelagoClient`, one once-per-session guard flag (reset on reconnect), and, internally, the set of goal boss types (initially the single value 41).

| Element | Value |
|-|-|
| Goal boss type(s) | `{41}` (the Lich), hard-coded internally for this story |
| Entry point return | `std::optional`-style "reported" (only when `completeStory()` was invoked on a connected client this call) vs "no report" for every other case (see FR-009) |
| Once-per-session guard | A client flag set after a connected report attempt, reset in `onItemClear` on every (re)connection (see FR-010 to FR-012) |
| Network effect | `AP_StoryComplete()` → `StatusUpdate` `CLIENT_GOAL` (status 30), at most once per session (per connection) |

## 9. Integrations and Dependencies

- **APCpp (external, in-repo vendored):** `AP_StoryComplete()` sends the `StatusUpdate`. Unchanged by this story; only called.
- **`ArchipelagoClient::completeStory()`:** existing method; its `isConnected()` guard and logging are relied on, not modified.
- **`BossSequence::fallen` (`src/game/bosses/BossSequence.cpp`):** the single call site, already the home of `notifyShardEarned`.
- **Prior efforts:** the `notify*` family, the active-instance pattern (`g_instance`), and the mode gate already exist and are reused.

## 10. Technical Architecture

- A new static method on `ArchipelagoClient` (working name `notifyBossDefeated(int32_t bossType)`), defined beside `notifyShardEarned` in `ArchipelagoClient.cpp`, following the same skeleton:
  1. `ArchipelagoClient* const client = g_instance.load();`
  2. Return "no report" when `client == nullptr` or `!client->m_archipelagoModeSelected`.
  3. Return "no report" when `bossType` is not a goal boss (initially: not 41).
  4. Return "no report" when the once-per-session guard is already set (FR-010).
  5. Return "no report" when the client is not connected (`!isConnected()`), without setting the guard (FR-011).
  6. Otherwise call `client->completeStory()`, set the once-per-session guard, and return "reported".
- `completeStory()` is a non-static member; the static entry point calls it on the active `client`. The entry point checks `isConnected()` before setting the guard (step 5) so that a not-connected defeat does not consume the one allowed report; `completeStory()`'s own `isConnected()` guard remains as a second line of defense and is not modified. The connection check is `isConnected()` (true for both `Connected` and `Authenticated`), matching `completeStory()`'s contract rather than the `notify*` family's `connectState() == Ready`; see section 17 for why this difference is accepted.
- The once-per-session guard is a new client flag (working name `m_goalReported`) reset in `onItemClear` on every (re)connection, exactly like `m_scoutsRequested` and `m_sessionBound`. It replaces the location-id dedupe used by the `notify*` family (goal completion has no location id to dedupe).
- The call site in `fallen` passes `level->bossType`. The boss-selection decision lives entirely inside the client, so the future slot-data story changes only step 3 (FR-003).
- No change to headers beyond the new method declaration in `ArchipelagoClient.h` (documented in the `notify*` doc-comment style).

## 11. Technology Recommendations

- **Required:** the existing `ArchipelagoClient`, `completeStory()`, and the `BossSequence::fallen` call site.
- **Preferred:** mirror the `notifyShardEarned` structure (static, `g_instance`, mode gate, `std::optional` return, `setDetectionObserverForTest`-style testability) for consistency and future extension.
- **Recommended alternatives:** none. A location-id send is explicitly wrong for an event/goal (see Overview).

## 12. Security and Privacy

No new data, secrets, permissions, or network endpoints. The only network effect is the existing `CLIENT_GOAL` status update to the already-connected server.

## 13. Performance and Scalability

Negligible: one extra function call and at most one `StatusUpdate` per Lich defeat. No targets set.

## 14. Reliability and Failure Handling

- Not connected: `completeStory()` logs a warning and returns; the entry point does nothing further. No crash.
- No active client / mode off: the entry point returns "no report" before touching the connection.
- Repeated Lich defeat (rewind/replay): a second `CLIENT_GOAL` may be sent; the server treats a repeated goal as idempotent and `AP_StoryComplete` is wrapped in try/catch in `completeStory()`. Acceptable per FR-010.
- `AP_StoryComplete` throwing: already caught and logged inside `completeStory()`; not newly handled here.

## 15. Observability

- `completeStory()` already logs success ("Story marked as complete"), the not-connected warning, and the failure path. This story adds no new required logging. A trace/info log in the entry point when it recognizes the goal boss, or when it suppresses a repeat via the once-per-session guard, is optional and may be added for parity with the `detectLocation` logging (plan decision, not required).

## 16. Configuration and Environment

No new configuration or slot-data key in this story. The future slot-data goal selection (out of scope) would add one; the architecture leaves room for it in step 3 of the entry point.

## 17. Implementation Considerations

- **Guard asymmetry is deliberate.** The `notify*` family uses `connectState() == Ready` and a per-session dedupe set (`CheckedLocations`) keyed by location id. Goal completion has no location id, so it uses `completeStory()`'s `isConnected()` guard plus a single once-per-session boolean (`m_goalReported`, reset on reconnect like `m_scoutsRequested`) instead of the `CheckedLocations` set. The plan must keep this shape: do not route goal completion through `CheckedLocations` or add a synthetic location id, and do not raise the connection gate to `Ready` (see next point).
- **`isConnected()` vs `Ready` (accepted).** `isConnected()` is true for both `Connected` and `Authenticated`, so a report may be attempted while merely `Connected`. The server only honors `CLIENT_GOAL` once authenticated, so a report in the brief `Connected`-but-not-`Authenticated` window may have no server effect. This is accepted (it matches `completeStory()`'s existing contract) and is why the once-per-session guard is set only after a connected attempt (FR-011) rather than before: it avoids the pathological case where the single allowed report is consumed by an attempt the server ignores. In practice `fallen` runs deep in gameplay, long after authentication, so the window is not expected to occur.
- **Boss type source.** Use `level->bossType` from the `LevelInfo` already fetched at the top of `fallen`. Confirm the Lich is 41 across the data (LegendItems row and mirror-shard spec agree). Do not introduce a parallel boss-id source.
- **Testability (decided).** Add a `completeStory` test observer on `ArchipelagoClient` (working name `setGoalObserverForTest`) that, when set, intercepts the report instead of calling `AP_StoryComplete()`, mirroring `setSendObserverForTest`. Tests assert "reported once for 41 while connected", "not reported for other types", "not reported when mode off / no client / not connected", and "not reported a second time within a session; reported again after a simulated reconnect (`ingestItemClearForTest`)" — all without APCpp. The `std::optional` return is also asserted where it distinguishes "reported" from "not a goal boss".
- **No existing test should break.** This adds a new method and one call; it must not change existing `notify*`, shard, or boss-sequence test expectations. If any boss-sequence test would now also trigger a goal report, it must be verified that the test has no active Archipelago client (so the entry point no-ops) — matching how `fallen` already tolerates `notifyShardEarned` in those tests.
- **Process.** One conventional commit on the current branch (`feat/archipelago`). Per the user, this work is not tracked by a Jira ticket; the commit body records `Jira: none` in place of the AGENTS.md-required reference. (The intent and spec were committed this way as `442fa113`.)

## 18. Acceptance Criteria

Each criterion has a test strategy. All are automated unless noted.

| # | Criterion | Strategy | Type |
|-|-|-|-|
| AC-1 | Lich defeat (`bossType` 41) in Archipelago mode, connected, reports goal completion exactly once (goal observer sees one report). | Unit test with `setGoalObserverForTest`; mode on, active client, connected. | Automated |
| AC-2 | Defeating any non-Lich boss type reports nothing. | Unit test: call the entry point for a sampling of other `bossType` values; observer sees no report. | Automated |
| AC-3 | With Archipelago mode off, the entry point reports nothing. | Unit test: mode off, `bossType` 41; observer empty; returns "no report". | Automated |
| AC-4 | With no active client, the entry point reports nothing and does not crash. | Unit test: no `markActive()`; returns "no report". | Automated |
| AC-5 | When not connected, the Lich defeat does not report and does not set the once-per-session guard, so a later defeat once connected still reports. | Unit test: not connected → observer empty; then connected → one report (FR-011). | Automated |
| AC-6 | The entry point returns a value distinguishing "reported" from "not a goal boss". | Unit test on the return for 41 vs a non-goal type. | Automated |
| AC-7 | `BossSequence::fallen` calls the entry point with the defeated boss's `bossType`, once per defeat, next to `notifyShardEarned`. | Unit/integration test or code inspection of the call site; boss-sequence tests still pass. | Automated |
| AC-8 | The local Lich defeat outcome (shard grant, victory sequence, wizard, tower return) is unchanged. | Run existing boss-sequence / shard / victory tests unchanged; they still pass. | Automated |
| AC-9 | A second Lich defeat within the same session sends no second report; re-entry does not crash. | Unit test: call the entry point twice while connected; observer sees exactly one report. | Automated |
| AC-10 | After a simulated reconnect, the goal can be reported again. | Unit test: report once, `ingestItemClearForTest()`, report again; observer sees two reports total. | Automated |
| AC-11 | No new location id or `LocationChecks` send is introduced for this event. | Code inspection + location-check tests unchanged (no new id in the table). | Automated |

Edge cases covered: mode off, no active client, not connected (guard not consumed), non-goal boss types, a repeated defeat within a session (suppressed), and a reconnect (re-armed).

## 19. Requirements Traceability

| Requirement | Origin |
|-|-|
| FR-001, FR-002, G1, G2 | Intent: report completion only for the Lich, at the boss-defeat site. |
| FR-003, FR-009, G3 | Intent: boss-keyed seam for a future slot-data goal; `std::optional` return matches the `notify*` family. |
| FR-004, FR-005, FR-006 | Intent + codebase: reuse mode gate and `completeStory()`; no new location id. |
| FR-007, FR-008 | Intent: local gameplay and party-member-agnostic trigger unchanged; `fallen`'s single-fire guard. |
| FR-010, FR-011, FR-012 | Ambiguity review: report at most once per session via a guard set only after a connected attempt and reset on reconnect (user choice 3b). |
| Section 10, 17 guard asymmetry | Codebase: `completeStory()` guards on `isConnected()`; `notify*` on `Ready`+`CheckedLocations`. Goal uses `isConnected()` + a once-per-session boolean (user choices 2a, 3b). |

## 20. Decisions and Assumptions

### Confirmed decisions

- D1. Goal = Lich only (`bossType` 41) for this story; other bosses never report.
- D2. Mechanism = `completeStory()` / `AP_StoryComplete` / `CLIENT_GOAL`; no new location id (user choice 3b).
- D3. Call site = `BossSequence::fallen`, beside `notifyShardEarned` (user choice 2a, confirmed by tracing `fallen`).
- D4. Slot-data-driven goal bosses are out of scope but the entry point is shaped to allow it (user's future note).
- D5. The entry point uses `completeStory()`'s `isConnected()` guard (not `Ready`), accepting that a report in the pre-authentication window may have no server effect (user choice 2a).
- D6. The goal is reported at most once per session, via a once-per-session boolean guard set only after a connected report attempt and reset on every reconnect in `onItemClear` (user choice 3b).
- D7. The goal report is made observable in tests by a dedicated `completeStory` observer (`setGoalObserverForTest`), mirroring `setSendObserverForTest` (user choice 1a).

### Assumptions (low impact)

- A1. The entry point is named `notifyBossDefeated(int32_t bossType)` returning `std::optional<...>` ("reported" vs none), the guard flag is `m_goalReported`, and the observer is `setGoalObserverForTest`. If the plan prefers different names, only the names change; the structure, guards, and call site stay.
- A2. The Lich's `bossType` is 41 everywhere it is read. Confirmed from `LegendItems.cpp` and the mirror-shard spec; to be re-confirmed against the generated level data during implementation.
- A3. The simulated-reconnect test seam reuses the existing `ingestItemClearForTest()` to reset the guard, as the scout/session one-shot flags already rely on `onItemClear`.

## 21. Open Questions

There are no open questions. All findings from the ambiguity review were resolved (test seam, connection-state semantics, and once-per-session reporting); the only deferred item is the future slot-data goal selection, recorded as D4 and explicitly out of scope, which does not block implementation.
