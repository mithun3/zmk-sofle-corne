# Eyelash Sofle keymap guide

The Sofle has a QWERTY base with a number row and 64 positions on each of its four layers. This guide describes the checked-in [Sofle keymap](../config/eyelash_sofle.keymap). Use the [layout drawing](../keymap-drawer/eyelash_sofle.svg) to locate keys. Saved [ZMK Studio changes](../README.md#zmk-studio) can override the checked-in map.

## Start here

Hold **LOWER** for navigation and editing, or **RAISE** for symbols and the number pad. Both keys are under the left thumb: the left thumb keys are **LOWER, Command, Option, RAISE, Space** from outside to inside. Hold **both** layer keys for **ADJUST**, which is mostly for hardware controls. Release the layer keys to get back to normal typing. If you're unsure which layer is active, check the left display.

The names in the tables are the keys you would press on BASE. **LOWER + C** means hold LOWER and press the key that normally types `C`. Modifier names are shown for macOS, and the symbol examples assume a US keyboard input source.

## BASE: normal typing

- The usual letters, numbers, and punctuation are available without holding a layer. There are two Space keys, a main Enter, a right-thumb Enter, Backspace, and a separate forward Delete.
- The left side has Control, Command, and Option. The right thumb area has Command and a regular Shift. Use the key left of `A` as left Shift, or double-tap it for **Caps Word**: type `MAX_SIZE` in capitals without holding Shift. It stops automatically at a space.
- The joystick directions send arrow keys. Press the center for Enter.
- Turn the knob for volume and press it to mute or unmute audio output.

## LOWER: navigation and editing

| While holding LOWER | What it does |
| --- | --- |
| `I` / `J` / `K` / `L` | Up / Left / Down / Right |
| `Y` / `H` | Page Up / Page Down |
| `U` / `O` | Home / End |
| `S` / `D` / `F` | Option / Command / Shift. Hold them together with the arrow keys as needed. |
| `Z` / `X` / `C` / `V` | Undo / Cut / Copy / Paste (`Command` plus the letter) |
| `1` through `0` on the number row | F1 through F10 |
| `N` / `M` / Comma | Previous track / Play-Pause / Next track |
| `B` | Insert |
| Period / Slash | F11 / F12 |
| `Q` / `A` | Backtick / Tilde |
| `P` / Backslash | Minus / Equals |
| Semicolon / Apostrophe | Left / right square bracket |
| `W` / `E` / `R` | Left / middle / right mouse button |
| `T` / `G` | Mouse buttons 4 / 5; often Back / Forward, depending on the app |

Try **LOWER + C** and **LOWER + V** in a scratch document. In a Mac editor that supports word selection, hold **LOWER + S + F** and tap **J** to select a word to the left.

## Handy shortcuts that already work

These need no extra keys. They combine the LOWER modifiers (`S` Option, `D` Command, `F` Shift) with keys that LOWER passes through, such as Backspace, Tab, and the bottom-left Control. Results are standard macOS shortcuts. Some apps change them.

| Hold | macOS result |
| --- | --- |
| LOWER + F, tap `Z` | Redo |
| LOWER + S, tap Backspace | Delete the word to the left |
| LOWER + S, tap `J` / `L` | Jump to the previous / next word |
| LOWER + D, tap `J` / `L` | Jump to the start / end of the line |
| LOWER + S + F, tap `J` / `L` | Select by word |
| LOWER + D + F, tap `J` / `L` | Select to the start / end of the line |
| LOWER + D + F, tap `I` / `K` | Select to the start / end of the document |
| LOWER + Control, tap `J` / `L` | Previous / next desktop (Space) |
| LOWER + Control, tap `I` | Mission Control |
| LOWER + D, tap `Q` | Next window of the same app (Command + backtick) |
| LOWER + D, tap Semicolon / Apostrophe | Back / forward (Command + `[` / `]`), for example in Finder |
| LOWER + D + F, tap Semicolon / Apostrophe | Previous / next tab in many browsers and editors |
| Control, tap Tab (add Shift to go back) | Next / previous browser tab |
| Command, tap Tab | Switch apps |
| Control + Command, tap `Q` | Lock the screen |

Control is the bottom-left key. Command is the left thumb key next to LOWER.

## RAISE: symbols and numbers

The number pad uses `7`/`8`/`9` for keypad 7/8/9, `U`/`I`/`O` for 4/5/6, `J`/`K`/`L` for 1/2/3, and `M` for 0. The main Enter becomes keypad Enter. Slash types a **regular period**, not a keypad decimal, and the normal Period key still works. Other hosts may interpret the keypad digits differently when Num Lock is off.

| While holding RAISE | What it does |
| --- | --- |
| `1` / `2` / `3` / `4` / `5` | `_` / `(` / `)` / `{` / `}` |
| `Q` / `W` / `E` / `R` / `T` | Backtick / `<` / `>` / Double quote / Apostrophe |
| `A` / `S` / `D` / `F` / `G` | `!` / `-` / `+` / `=` / `#` |
| `Z` / `X` / `C` / `V` | Caret / Slash / Backslash / Asterisk |
| `P` / Backslash | Plus / Pipe |
| Semicolon / Apostrophe | Minus / Closing curly brace |
| `6` / `0` | Slash / Asterisk (divide and multiply next to the number pad) |

## ADJUST: Bluetooth, lighting, and maintenance

Hold LOWER and RAISE together, then press:

| Key | What it does |
| --- | --- |
| `1` through `5` | Select one of five Bluetooth host profiles without clearing it |
| `A` / `S` | Choose USB / Bluetooth for typing output |
| `E` / `R` | Turn RGB underglow off / on |
| `T` / `D` | Next / previous underglow effect |
| `F` | Increase underglow animation speed |
| `G` / `B` | Increase / decrease underglow brightness |
| `I` / `O` / `P` / Backslash | `{` / `}` / `%` / `+` |
| `K` / `L` / Semicolon / Apostrophe | `[` / `]` / `?` / `}` |

These keys are for maintenance, not daily typing:

| Key | What it does |
| --- | --- |
| `Q` | Clear the pairing for the **selected** Bluetooth profile. Use only if you intend to pair it again. |
| `W` | Deliberately does nothing. There is no clear-all pairing shortcut. |
| `Z` / `C` | Restart the left half / put the left half into bootloader mode |
| `V` | Bound to software power-off, but the [checked-in settings](../config/eyelash_sofle.conf) don't explicitly enable it. Don't rely on this as a power switch. |

## What stays the same on the upper layers

- On LOWER, RAISE, and ADJUST, the **joystick moves the mouse pointer** and pressing the center **left-clicks**. Turning the knob **scrolls vertically** on LOWER and ADJUST, and changes **screen brightness** on RAISE. Pressing it still mutes audio. External monitors may not respond to it.
- Pointer movement ramps up over 500 ms. Scroll acceleration ramps up over 100 ms with no startup delay. The keymap also scales both pointer movement and scrolling by 2.
- Keys marked `&trans` in the keymap pass the press down to the next active layer. For example, Space and Backspace keep working while you hold a layer key. When both are held, the keyboard checks **ADJUST, then RAISE, then LOWER, then BASE**. That's why **ADJUST + M** still sends keypad zero, but **ADJUST + W** sends nothing: `W` is explicitly disabled, not transparent.
