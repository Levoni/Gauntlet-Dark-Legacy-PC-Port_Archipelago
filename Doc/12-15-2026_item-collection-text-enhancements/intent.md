# Intent: Item Collection Text Enhancements

Source: Plane work item GAUNTLETDA-3

## 1. Goal
When an item is collected, the on-screen message should say who sent which item to whom, and should show the item's importance at a glance. Today the message shows only the item name, which gives too little information and looks clunky. The updated message should be informative and take up less of the screen.

## 2. User Tasks & Experience
- **Trigger:** The local player collects an item for any player, or the local player receives an item. Items found by a non-local player for a non-local player do not trigger a message.
- **Feedback:** A message in the form "{sender's name} sent {item name} to {receiver's name}". The Gauntlet player is the local player, and is named as the sender or receiver whenever they hold that role. When the local player collects their own item, the Gauntlet player is both sender and receiver.
- **Item priority coloring:** The item name is colored by its priority. Every item has exactly one of these four priorities:
  - Filler: light blue
  - Useful: dark blue
  - Progression: purple
  - Trap: red
- **Layout:** The message area is 1/4 of the screen width, and the text size is smaller than it is today. Text wraps within that width when needed. Every message has the same height, regardless of how much text it contains.
- **Completion:** The player can read who sent what to whom, and can tell the item's priority from its color.

## 3. Scope Boundaries
### In-Scope
- Message wording: "{sender} sent {item} to {receiver}".
- Color of the item name by priority.
- Width of the message area, text size, text wrapping and uniform message height.
- Showing the message only for items the local player collects or receives.

### Out-of-Scope
- Changes to when items are collected or how they are granted.
- Messages for items found by a non-local player for a non-local player.
- Changes to the priority classification of items.
- Any text other than the item collection message.

## 4. Constraints
- Every item always has one of the four priorities, so no fallback color is needed.
- The Filler, Useful, Progression and Trap colors are as specified above.

## 5. Verification & Acceptance Criteria
- [ ] The message reads "{sender} sent {item} to {receiver}".
- [ ] When the local player collects their own item, the Gauntlet player appears as both sender and receiver.
- [ ] The item name is light blue for Filler, dark blue for Useful, purple for Progression and red for Trap.
- [ ] The message area is 1/4 of the screen width and its text is smaller than before.
- [ ] Long messages wrap within the message area, and all messages have the same height.
- [ ] No message appears when a non-local player finds an item for a non-local player.
- [ ] A message appears when the local player collects an item for another player, and when the local player receives an item.
