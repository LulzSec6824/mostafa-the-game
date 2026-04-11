# Controls

This file documents the current keyboard bindings implemented in the Linux SDL3 port.

## Gameplay Controls

These controls are active while in `GAME_STATE_PLAYING` and while the player is alive.

- Left Arrow: Move left
- Right Arrow: Move right
- Up Arrow: Move up (lane/depth)
- Down Arrow: Move down (lane/depth)
- Space: Attack (press)
- Left Ctrl or Right Ctrl: Jump

Notes:

- Releasing movement keys returns the player to idle.
- Attack is gated by a simple release-to-rearm behavior (`Space` must be released before the next attack input is accepted).

## Global / State Controls

- Enter: Context action
- Keypad Enter: Same behavior as Enter
- Esc: Quit game

Enter behavior by state:

- Menu: Start a new game
- Playing: Pause game
- Paused: Resume game
- Cutscene: Skip cutscene and begin boss intro
- Game Over: Start a new game
- Win: Start a new game

## Source of Truth

Input mapping lives in:

- `src/game.h` (`VK_*` scancode aliases)
- `src/game.c` (`game_check_input`, `game_input`, `game_handle_event`)
