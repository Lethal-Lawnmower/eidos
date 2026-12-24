# Speech on an iPhone

A test, not in any release. eidos speaks through VoiceOver and is played with
gestures, held upright or sideways. Whoever runs no VoiceOver has eidos as ever, but
for the picture, which now turns upright too.

## How it is made

| Part | Where |
|---|---|
| Prism's library for iOS, unchanged, in the app's `Frameworks` | `ios/fetch_prism.py`, `ios/build.py --prism` |
| Loading it; no thread of its own, since VoiceOver takes its lines on the main one | `host/speech.c` (`HOST_PRISM_HERE`) |
| VoiceOver runs? The game's view as one element that takes touches itself; the ticks of a step and a bump | `host/ios_view.m` |
| The gestures | `engine/access/touch.c` |
| A test build on GitHub's Macs, and a start on the simulator | `.github/workflows/ios-speech.yml`, `ios/simulator_speech.sh` |

## Playing

1. Start VoiceOver, then eidos.
2. On "Game screen" turn the rotor to Direct Touch. iOS keeps that for the app.
3. Double tap "Choose ROM file" and pick your own ROM in Files.

A gesture works anywhere on the screen; the number of fingers says what it is for.

| Gesture | On the map | Elsewhere |
|---|---|---|
| Swipe | one step | the D-pad |
| Tap | directions to the chosen thing, or a walk there (Settings > Accessibility > Tap on the map); again stops | your money, in the X menu and shops |
| Double tap | A | A |
| Two-finger double tap | B | B |
| Two-finger swipe left, right | the thing before, the next thing | L, R |
| Two-finger swipe up, down | the kind of thing | X, Y; in a battle your side's HP, the foe's |
| Three-finger swipe down, up | the next line, the line before | the same |
| Three-finger swipe left, right | where you are | the section before, the next section |
| Three-finger tap | Y, the registered item | SELECT |
| Three-finger double tap | X, the menu | START |
| Four-finger tap | what the gestures do here | the same |

A gamepad works as on a computer.

## Tried

2026-12-24, on Linux with made-up fingers (`finger` steps, `EIDOS_TOUCH_DEVICE=1`): the title,
the list, directions, single steps, the menu and a battle. On an iPhone
15 Pro Max (a player's report, the build before the upright layouts): it starts, a ROM is
picked, the game was played upright up to the catching tutorial, and a save is there after
the app was closed. Which voice spoke is not known.

The upright layouts ([one-screen-ui.md](one-screen-ui.md)) were looked at on Linux only, at
that phone's size. With speech on a single tap is a gesture and presses no button on the
screen; the large buttons are for who plays without speech.
