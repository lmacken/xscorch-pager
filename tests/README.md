# The tests

`tests/run` answers one question without a Pager: does xscorch still work? It takes about a
minute, longer when everything has to be built first.

    tests/setup             # once: the compiler and a container (podman or docker)
    tests/run               # everything
    tests/run aim sound     # some of it
    NEW_GOLDEN=1 tests/run golden   # how the battles go now is right from now on

It ends with status 0 when all is well, 1 when something is not, and 2 when the tests could
not run at all, for want of the compiler or the container. That is not a pass.

`tests/run` goes into the container by itself. With `--here` it uses this machine's own
`gcc`, `make`, `python3`, `shellcheck` and `qemu-mipsel`.

## On GitHub

`.github/workflows/tests.yml` runs all of it for every push to `main` and for pull requests.
Of a failed run it keeps the logs and the pictures.

## How a run works

The game is built with a second backend, `engine/pager/pager_headless.c`, in place of the
Pager's hardware. It has no panel, buttons or buzzer, and a clock of its own, so a run is
the same run every time, however slow the emulator is. What comes out of a run is a hash of
every so many pictures, where the game was then, and pictures at places that a test names.

There are three builds of that: for this machine, the same with the address and undefined
behaviour sanitizers, and for the Pager's processor, which runs in qemu. Only that last one is
compared with `golden`: another machine's `sin` and `cos` round otherwise, and a shell lands
a dot further.

## What is tested

| | |
|---|---|
| `battles` | computers fight 32 battles; the number of players, walls, turns, arms, money, explosions and who plays differ. Before every shot, painting the whole field anew must not change it: nothing old was left behind. With the sanitizers |
| `golden` | eight battles in the program for the Pager go as they always did, picture for picture |
| `buttons` | buttons lead through every page of the menus and change something on each, and that is still so after a restart; two people go shopping, pass the Pager, raise a shield, drive and fire. With the sanitizers |
| `aim` | the barrel in the picture points to the angle that the game reckons with, and so does the aiming line, or there is none if it is switched off; a shot at oneself hurts and shakes the Pager |
| `monkeys` | random buttons, twelve monkeys with three games each. With the sanitizers |
| `settings` | forty damaged settings files: wrong bytes, missing lines, impossible values. With the sanitizers |
| `extremes` | every setting is pushed as high, and as low, as the menu lets it, is still so after a restart, and battles can be fought with it |
| `bugs` | seven bugs that were found once: firing with "no weapon", a whistle without end, settings lost with Quit, tanks inside each other, and more |
| `sound` | there are effects, they do not clip, and with the volume at 0 there is nothing |
| `payload` | `payload.sh` with stand-ins for the Pager's commands and services: whatever it stops, it starts again, and nothing else, also when the game crashes, when it is told to stop, or when the Pager refuses its screen |
| `package` | the zip that `tools/package` makes has the program for the Pager, the data and the licences in it, and nothing else |
| `device` | that very program, in the emulator, with files for its panel, buttons and motor: it draws, buttons lead to a battle, and it stops when it is told to |
| `scripts`, `docs` | shellcheck on the shell scripts; what the two READMEs link to is there, and `engine/UPSTREAM` lists every file that was changed |

`check.py` has the parts that look at pictures, sound and settings.

What only a Pager can tell: how fast it is, how it sounds, and how the buttons feel.
