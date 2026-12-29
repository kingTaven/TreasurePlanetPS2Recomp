# How the options work

The game's program is translated once, on the player's PC, with every option already in it. An option is a word in the game's
memory: off, the game runs the console's own instructions; on, it runs ours. So no option needs a new build.

- `game/options.pnach` holds our additions: small routines in room the game doesn't use. Every line is ours.
- `game/toggles.txt` lists instructions with a second version and the word that chooses between the two.
- `game/widescreen.txt` is what the F1 menu switches while the game runs.
- The start program (`src/core.cpp`) writes the chosen words to `data/cache/options.txt` before every start.

| Option | Word | What changes |
| --- | --- | --- |
| Level Select | 002C4164 | The start goes to the developers' level menu (it is on every disc, switched off). |
| Every level open | 002C4168 | Three places that compare your beacons with what a level asks for. |
| Skip the logos | 002C416C | The four films of the start are left out of the waiting list. |
| Widescreen | 00382370 | The game's own word for its picture: 0 is 4:3, 1 letterbox, 2 is 16:9. |

## Widescreen

The game has a real 16:9 picture: the third choice on its Display page. It opens the camera a third wider and crops the films. But
everything flat is drawn as for 4:3, so a wide TV stretches the health display, the menus and the letters. We add:

1. Everything flat is drawn three quarters as wide, in the middle (the game's routine for it, 00235B30, is called through ours at 00142418).
2. The models in the display get the same (00235250 is called through ours at 002C4170).
3. The depth in front of the display is cleared for the whole picture, not for 640 steps.
4. The pieces of the display move to the edges, 96 steps on each side.
5. What covers the whole picture stays as wide as the picture: dark layers behind menus, fades, the black bars of the scenes.
6. The turning disc of the loading screen is drawn three quarters as wide as well (in its routine at 001475B8).

With widescreen off all of this does nothing. We compared 80 pictures from the 20 levels with those of the unchanged game: every one was
the same, pixel for pixel.

## Checking a change

`python tools/check_package.py ZIP ENGINE DISC.iso` compares a finished package with the disc. No 64 bytes in a row of the game may be in it.
