# Intent: Archipelago Connection Screen

## 1. Goal
A player who chooses Archipelago on the main screen can enter the details of their Archipelago server in the game, instead of the game assuming a fixed server and player. Archipelago mode starts only when the player asks to connect, and the game proceeds only once the connection has succeeded.

## 2. User Tasks & Experience
- **Trigger:** The player selects Archipelago from the main screen's Local / Netplay / Archipelago choice.
- **Feedback:** A connection screen appears, styled and navigated like the existing NetPlay screens. It shows four entries and a Connect action:
  - Address: a host name or domain, such as `localhost` or `lsvelocity.org`
  - Port: such as `38281`
  - Player name: such as `LevonGDL`
  - Password: optional, and may be left blank
  
  The address and port start with sensible local-server values. The password is not shown in readable form as it is typed. While a connection is in progress the player sees that the game is connecting.
- **Action:** The player types into each entry, then selects Connect. Selecting Connect is the moment Archipelago mode is chosen. The player can also back out to the main screen choice without connecting.
- **Completion:** Once the client has connected to the server, the game continues into play as it does today. If the connection cannot be made, is refused, or is cancelled by the player, the player stays on the connection screen with their entries intact and sees a message saying what went wrong, so they can correct an entry and try again.

## 3. Scope Boundaries
### In-Scope
- A connection screen reached after choosing Archipelago on the main screen
- Entry of address, port, player name and optional password
- Starting Archipelago mode and the connection only when Connect is selected
- Proceeding into the game only after the client has connected
- Staying on the connection screen with a clear message when the connection fails, is refused, or is cancelled
- Keeping what the player typed while the game is running, so a retry does not require retyping everything

### Out-of-Scope
- Saving entries between game sessions
- Pasting from the clipboard
- Translated or localized text for the new screen
- Reaching the connection screen from anywhere other than choosing Archipelago on the main screen
- Changes to how Local or Netplay games start
- Changes to Archipelago gameplay, items, or location checks

## 4. Constraints
- **Security:** The password must not be displayed in readable form on screen or written to logs.
- **Privacy:** Entered details are kept only in memory for the running session and are not stored on disk.
- Choosing Local or Netplay must never start Archipelago mode or leave it active.
- Entering a new set of details after a failed attempt must use the new details, not those of the earlier attempt.

## 5. Verification & Acceptance Criteria
- [ ] Choosing Archipelago on the main screen shows the connection screen and does not begin connecting.
- [ ] The screen has entries for address, port, player name and password, and the password may be blank.
- [ ] Selecting Connect with the entered details starts Archipelago mode and the connection to that address and port as that player.
- [ ] The game proceeds into play only after the client has connected.
- [ ] A failed, refused, or cancelled connection leaves the player on the connection screen, with their entries kept and a message describing what went wrong.
- [ ] After a failure, changed entries are used on the next attempt.
- [ ] Missing or unusable entries (empty address, invalid port, empty player name) are reported to the player without attempting to connect.
- [ ] Backing out of the screen returns to the main screen choice without connecting.
- [ ] The password is not readable on screen or in logs.
- [ ] Local and Netplay games behave as before.
