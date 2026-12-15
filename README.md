# Brickade Club

[Browse the free games](https://chrshys.github.io/brickade-club/). Each JSON file in games is the complete rule definition for a pass-and-play game. Open Club on a connected Brick to install games. Once installed, they work offline.

## Contribute

Open an issue with a game title, your proposed rules, an explanation of what makes it fun and confirmation you can share those rules freely. Only submit your own work. Contributions are reviewed before publication. No payments, paid placement or executable uploads.

Use uppercase letters, digits, spaces, periods or dashes in a title up to 20 characters long. Start with a letter or digit. Choose line, drop (gravity) or avoid (making a line loses). Use a square board of 3 to 7 cells per side and a goal of 3 to the board width. Diagonals count.

The catalog pairs a 16-character content ID with each game. A change to the rules creates a new game and leaves existing saves intact.

## Arcade collection

On an original TrimUI Brick running Brickade with native Club support, press the right middle button at Home. Select a game, press A for details and A again to install. Press Start to save and return to Home.

- **Breakwater** — Steer with Left and Right. Collect yellow fuel cans, jump white wakes and press A to boost through rocks. Watch the three hull indicators.
- **Blackout** — Connect every house to the generator. Use the D-pad, A to rotate, B to undo, Y to reset and L/R to revisit unlocked blocks. Match par for a perfect grid.
- **Dead Air** — Keep moving for five minutes. Your robot pulses automatically. Dash with A, dodge red floor warnings and collect green batteries to recharge the dash. Every second battery restores health. Choose an upgrade every 30 seconds.

The MIT license in native applies to the three new C game sources and demo.h. Artwork and the separately developed Brickade platform runtime are outside that grant. The .brick files combine a Linux ARM64 executable with its 960 x 400 BGRA cover. Club checks the entire download against a digest built into the launcher. The builds target this handheld only. There is no executable submission endpoint.

To work on a game in a Brickade SDK checkout, copy its C file as games/ID/game.c and put demo.h alongside it. Use the ID breakwater, blackout or deadair. Run firmware/build-game games/ID with the Brickade cross-toolchain. The platform SDK is a separate prerequisite.
