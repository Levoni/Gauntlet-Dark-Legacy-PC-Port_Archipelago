# Spec: Archipelago Connection Screen

Source intent: `intent.md` in this folder. Scope: a single feature inside the existing title flow, so one spec is used.

## 1. Overview
Today, choosing Archipelago on the main screen immediately connects to a hard-coded server (`localhost:38281`) as a hard-coded player. This feature inserts a connection screen between the choice and the connection. The player enters the server address, port, player name and an optional password, then selects Connect. Selecting Connect is what turns Archipelago mode on and starts the connection. The game moves on to play only after the client has connected. A failed, refused or cancelled attempt leaves the player on the screen, with their entries kept and a message saying what went wrong.

## 2. Goals
- G1. The player can point the game at any Archipelago server and slot without rebuilding or editing files.
- G2. Archipelago mode begins only on an explicit Connect, never merely by browsing the menu.
- G3. The game proceeds only once connected.
- G4. A failed attempt is recoverable in place: entries are kept, the reason is shown, and the player can correct and retry.
- G5. The screen feels like the existing NetPlay screens (look, row navigation, pointer and keyboard/controller use).

## 3. Non-Goals
- Saving entries between game sessions, including the password.
- Clipboard paste.
- Translated or localized text for the screen (English only, like the NetPlay screens).
- Opening the screen from anywhere other than choosing Archipelago on the main screen.
- Any change to how Local or NetPlay games start.
- Any change to Archipelago gameplay, items, or location checks.
- Distinguishing, in messages, wrong password from wrong player name (the client library does not expose that distinction; see section 9).

## 4. Users and Personas
- **Archipelago player:** has a server address, port, slot (player) name and possibly a password from whoever hosts the multiworld. Uses keyboard, controller or mouse. Wants to join quickly and to recover from typos without starting over.
- No other personas. No permissions model applies.

## 5. User Experience

### 5.1 Journey: connect successfully
1. **Start:** The main screen is showing Local / NetPlay / Archipelago.
2. **Action:** The player selects Archipelago.
3. **Response:** The connection screen appears. No connection is attempted. Address shows `localhost`, port shows `38281`, player name is empty, password is empty. The first row is highlighted.
4. **Action:** The player selects a field row, types, and confirms it. Repeats as needed.
5. **Action:** The player selects Connect.
6. **Response:** Archipelago mode is turned on and the connection starts. The player sees that the game is connecting to `address:port`.
7. **Result:** When the client has connected and received its slot information, the game continues into play as it does today.

### 5.2 Journey: failure and retry
- **Start:** A connection attempt is in progress.
- **Trigger:** The server refuses the connection, the client could not be started, or the player cancels while connecting.
- **Response:** Archipelago mode is turned off, the attempt is stopped, and the player is on the connection screen with all four entries as they typed them and a message describing the cause.
- **Result:** The player edits an entry and selects Connect again. The new entries are used.

### 5.3 Journey: back out
From the connection screen (when not typing in a field), Back or Escape returns to the main screen choice without connecting and without leaving Archipelago mode on. Reopening the screen in the same running game shows the previous entries.

### 5.4 Field editing
- Selecting a field row starts editing it; confirm, Back or Escape, or moving to another row ends editing and keeps the text typed so far.
- While editing, typed characters are added to the end of the field and Backspace removes the last character.
- A caret mark shows which field is being edited.
- The password field shows one masked character per typed character.

### 5.5 Messages
| Situation | Message intent |
|-|-|
| Screen first shown | Prompt to select a field to edit it |
| Editing | Prompt that Enter finishes typing |
| Empty address | Ask for the server address |
| Address containing : or a scheme | Enter only the host name; put the port in the Port field |
| Address with spaces | Say addresses cannot contain spaces |
| Port empty, not a number, 0, or above 65535 | Say the port must be 1 to 65535 |
| Empty player name | Ask for the player name |
| Client could not be started | "Could not start the connection. Check the address and port." |
| Server refused | "The server refused the connection. Check the player name and password." |
| Player cancelled | "Connection cancelled." |
| Connecting | Loading screen reads "Connecting to <address>, port <port>..."; Back cancels. The title font has no :, - or _, so those show as ? on the loading screen only, and addresses over 24 characters are cut |

## 6. Functional Requirements
- FR-001. Choosing Archipelago on the main screen opens the connection screen and does not start Archipelago mode or any network activity.
- FR-002. The screen provides four entries: address, port, player name, password, plus Connect and Back actions.
- FR-003. On first open in a running game, address is `localhost` and port is `38281`; player name and password are empty.
- FR-004. Address accepts visible characters without spaces, up to 128 characters.
- FR-005. Port accepts digits only, up to 5 characters.
- FR-006. Player name accepts visible characters and spaces, up to 16 characters (the longest slot name Archipelago allows).
- FR-007. Password accepts visible characters and spaces, up to 64 characters, and may be empty.
- FR-008. Address, port and player name are trimmed of surrounding spaces when Connect is selected.
- FR-009. Connect with an empty address, an address containing spaces or : (a port or scheme belongs in the Port field), a port outside 1 to 65535, or an empty player name shows the matching message and does not start Archipelago mode or connect.
- FR-010. Connect with valid entries turns Archipelago mode on and starts a connection to `address:port` with the player name and password entered.
- FR-011. If a client from an earlier attempt exists, it is stopped and replaced before a new attempt, so the new entries take effect.
- FR-012. While connecting, the game does not proceed to play. It proceeds only when the connection is established and slot information has arrived.
- FR-013. While connecting, Back (or a secondary pointer click) cancels the attempt.
- FR-014. On refusal, a failure to start, or a cancel, Archipelago mode is turned off, the attempt is stopped so it cannot keep retrying in the background, and the connection screen is shown with the entries intact and a cause message.
- FR-015. Back on the connection screen (not editing) returns to the main screen choice without connecting.
- FR-016. Choosing Local or NetPlay never turns Archipelago mode on and clears it if it was on.
- FR-017. Entries are kept in memory while the game runs and discarded when it exits. They are never written to disk.
- FR-018. The password is never logged. Address and player name may be logged.
- FR-019. Text keys (letters, digits, space, Backspace) type or erase only while a field is being edited. Otherwise they keep their normal menu meaning. Escape never quits the game while the screen is open.
- FR-020. The screen supports keyboard, controller and mouse navigation like the NetPlay screens: up/down and wheel move the highlight; confirm or click activates a row; a hover moves the highlight.

## 7. Product Behavior

### 7.1 States
| State | Entered by | Leaves by |
|-|-|-|
| Main screen choice | Existing flow | Archipelago selected |
| Form, navigating | Archipelago selected; failure return; edit ended | Field activated (editing), Connect, Back |
| Form, editing | Field activated | Confirm, Back/Escape, row change, click elsewhere |
| Connecting | Valid Connect | Connected (play), refusal, start failure, cancel |
| In play | Connected | Existing flow |

### 7.2 Rules
- Validation runs only when Connect is selected, not per keystroke.
- A validation failure keeps the screen in the navigating state with the message shown.
- Cause mapping after a failed connection: client could not be started or initialized maps to the start-failure message; server refusal maps to the refusal message; player cancel maps to the cancelled message.
- Retrying is unlimited.
- Idle timeout of the title screen must not fire while the screen is open.

## 8. Data Model
| Entity | Attributes | Owner and lifecycle | Sensitivity |
|-|-|-|-|
| Connection entries | address, port, player name, password | Title screen; in memory for the running process only; reset on exit | Password is sensitive; others are low |
| Connection attempt | derived server address, outcome, cause message | Session client; lives from Connect until success or failure | Contains no password beyond what the client library needs |

## 9. Integrations and Dependencies
| Dependency | Purpose | Direction | Constraints and failure behavior |
|-|-|-|-|
| Archipelago client wrapper (existing) | Holds server address, slot name, password, and exposes connection progress (idle, connecting, ready, refused) | Game to client | Must be fully stopped before being given new details. A refused or unstartable state maps to a failure message. Wrong player name and wrong password both appear as "refused", so the refusal message names both. |
| Archipelago server | The multiworld host | Client to server | An unreachable server does not report an error; the client stays in the connecting state. The player cancels (see recommendation R1). |
| Menu input layer (existing) | Delivers keys, typed text, controller and pointer input | Input to screen | Needs a text-entry mode in which text keys do not steer menus. |
| NetPlay screen (existing) | Visual and interaction reference | None | Reference only; not modified. |

## 10. Technical Architecture
- **New component:** a connection form menu, self-contained, with no networking. It owns the four entries, row selection, edit mode, validation, and drawing. It reports only "Connect with these validated values" or "Back".
- **Title screen:** owns the form. It opens the form when Archipelago is chosen, starts Archipelago mode and the client on Connect, holds the loading state until the client is ready, and on failure stops the client and reopens the form with the entries and a cause message. It keeps the last entries in memory.
- **Application driver:** feeds the title screen input in text-entry mode while a field is being edited, and does not treat Escape as quit while the form is open.
- **Menu input layer:** the shared-menu read gains a typing option so text and erase reach the screen and text keys stop steering.
- **Client wrapper:** unchanged in interface. The title screen stops the existing session client when it is initialized and before creating a new attempt, and also on failure.
- Drawing follows the NetPlay screen: dim backdrop, panel, title, row highlight, status line, on the same virtual 512 by 384 canvas, using system-font text.

## 11. Technology Recommendations
- **Required:** the project's existing C++ stack, test framework and build system. Nothing new is introduced.
- **Preferred:** reuse the NetPlay screen's drawing helpers and row layout conventions.
- **Recommended alternatives:** none.

## 12. Security and Privacy
- Password masked on screen (FR-007, section 5.4) and absent from logs (FR-018), including failure logs.
- Entries are held only in memory (FR-017). No file or save-data writes.
- Input is validated for length and character class before use (FR-004 to FR-009). Values are passed as discrete arguments, not interpolated into commands.
- No transport security configuration is added. Address schemes such as `wss://` typed into the address are passed through as the user typed them. (Assumption A4.)

## 13. Performance and Scalability
Not significant. Text for the form is redrawn only when something changes. No numeric targets are set.

## 14. Reliability and Failure Handling
| Failure | Behavior |
|-|-|
| Invalid entries | Message; no connection attempt |
| Client cannot be initialized or started | Mode turned off; form shown with the start-failure message |
| Server refuses | Attempt stopped; form shown with the refusal message |
| Server unreachable | Remains in connecting until cancelled; cancel returns to the form (R1) |
| Connection drops after play begins | Out of scope; existing behavior unchanged |
| Retry after any failure | Previous client fully stopped first; new entries used |

## 15. Observability
- Log at info level: starting a connection (address, port, player name; never password), and the outcome.
- Log at warning level: refusal, start failure, cancel.
- No metrics or alerts.

## 16. Configuration and Environment
No new settings or flags. The default address and port are fixed values in the product. The game name sent to the server stays as it is today.

## 17. Implementation Considerations
- **Three existing title-screen tests asserted the old failure behavior** (return to the Local / Netplay menu after a refused, never-started or cancelled connection). The developer confirmed the break (D8). They now expect the connection form, the entries kept, and the matching message. The change is flagged in the commit message.
- The earlier draft included clipboard paste in the application driver. It must be removed.
- Build wiring: the new component and its tests need to be added to the game library and test targets.
- Hold time: waiting for slot information currently has no time limit.

## 18. Acceptance Criteria
Each criterion has a test strategy.

| # | Criterion | Strategy | Type |
|-|-|-|-|
| AC1 | Choosing Archipelago shows the form and starts no connection and does not select the mode | Scene test with a fake client state | Automated |
| AC2 | Form shows address, port, player name, password, Connect, Back; defaults `localhost`, `38281`, empty, empty | Form unit test | Automated |
| AC3 | Typing and Backspace edit the selected field; each field enforces its character class and length | Form unit test | Automated |
| AC4 | Password is masked on screen | Form draw test plus manual check | Both |
| AC5 | Empty address, spaced address, port 0, 65536, 123456, `12a`, empty port, empty name each show a message and do not connect; ports 1 and 65535 pass | Form unit test | Automated |
| AC6 | Connect with valid entries returns trimmed values and the scene starts the mode and connection to `address:port` | Form unit test plus scene test | Automated |
| AC7 | The game does not proceed while connecting; proceeds once ready | Existing hold tests (unchanged) | Automated |
| AC8 | Refusal, start failure, or cancel returns to the form with entries intact, a cause message, mode off, and the attempt stopped | Scene tests (replace the three old tests, see section 17) | Automated |
| AC9 | After a failure, changed entries are used on the next attempt | Scene test that checks the stopped client and new values | Automated |
| AC10 | Back from the form returns to the main screen choice, no connection, mode off | Scene test | Automated |
| AC11 | Reopening the form in the same run shows previous entries | Form unit test | Automated |
| AC12 | Password never appears in logs | Review of log statements plus a code search | Manual |
| AC13 | Letters typed in a field do not move the menu; Escape in the form does not quit | Input test for typing mode plus manual run | Both |
| AC14 | Local and NetPlay start as before and never leave the mode on | Existing tests | Automated |
| AC15 | Manual end to end: connect to a real server with correct and incorrect details | Manual run | Manual |

## 19. Requirements Traceability
| Requirement | Origin |
|-|-|
| FR-001, FR-010, FR-012 | Intent: mode chosen on Connect, proceed on connect |
| FR-014, AC8 | Confirmed decision: stay on the form on failure |
| FR-017 | Confirmed decision: no persistence |
| FR-018 | Intent constraint: password not in logs |
| FR-011, AC9 | Intent constraint: new details used after failure |
| FR-016 | Intent constraint: Local/NetPlay never start the mode |
| FR-006 | Archipelago slot name limit (agent recommendation) |
| FR-019, FR-020 | Intent: behave like the NetPlay screens (agent recommendation for details) |

## 20. Decisions and Assumptions
### Confirmed decisions
- D1. No saving of entries between sessions.
- D2. A failed attempt stays on the connection screen with a cause message.
- D3. No Jira ticket; commit to the `archipelago` branch.
- D4. Out of scope: clipboard paste, translated text, reaching the screen from anywhere other than choosing Archipelago.
- D5. No automatic connect timeout. The player cancels with Back; an unreachable server stays on the connecting screen until then.
- D6. The connecting message is shown on the loading screen.
- D7. The form opens with the address row highlighted.
- D8. The developer replied "I UNDERSTAND — this is a breaking change." so the three title-screen tests in section 17 were replaced.

### Recommendations
- None outstanding. R1 to R3 from the first draft were confirmed (D5 to D7).

### Assumptions
- A1. Entry limits in FR-004 to FR-007 are acceptable. If a longer address or password is needed, the limits are raised.
- A2. English-only text is acceptable (D4).
- A3. Mouse use matches the NetPlay screens: hover highlights, click activates.
- A4. Schemes (`ws://`, `wss://`) and ports typed into the address are rejected with a message telling the player to enter only the host name and use the Port field. If IPv6 literals or schemes are needed later, this rule changes.
- A5. The existing "Connecting" state is held indefinitely, so no new time limit exists unless R1 is changed.

## 21. Open Questions
No known open questions.
