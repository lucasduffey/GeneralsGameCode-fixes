# Stand-in data

The smallest set of data files with which Zero Hour starts. We wrote these files for this project, so the
engine can be tested without a copy of the game. Nothing here comes from the original game.

The engine stops during startup when one of these files is missing. Most of them only have to exist.
The menu layouts in `Window` are only used when the game opens a window.
The only sound is the click of a button, and the only movie is a logo that `make-movie.py` has written. There are two
sides, and a map for them that `make-map.py` has written. Each side has a command center, a power plant, a mint that
earns money, a factory, a dozer, tanks, riflemen and helicopters. They have no pictures or models, so a match only works
without a window.

`boot-test.sh` starts the game with this data, lets it run for a few seconds, and asks it to quit:

```sh
Tests/StandInData/boot-test.sh build/native/GeneralsMD/generalszh
Tests/StandInData/boot-test.sh --window build/native/GeneralsMD/generalszh
```

With `--window`, the variable `SCREENSHOT` can name a PNG file for a picture of the screen. `check-menu.py` checks
that such a picture, converted to BMP, shows the main menu.

`match-test.sh` lets two computer players build, earn money, train units and fight on the map until one of them wins,
and then plays two replays:

```sh
Tests/StandInData/match-test.sh build/native/GeneralsMD/generalszh
```

One is the replay of that match. The other, `Replays/StandInMatch.rep`, was recorded on Linux with an x64 processor.
A replay holds check sums of the whole match, so the test fails on a system that calculates anything differently.

Then it saves the game in the middle of the match, loads it and lets the match end. It does the same with
`Saves/StandInMatch.sav`, which was saved on Linux, and both must end the same. After loading, the match goes on a little
differently than without, on every system, because the game does not restore everything exactly.

The test also runs on Windows, in Git Bash. The program must be built with `-DRTS_BUILD_OPTION_RETAIL_COMPATIBLE_GAME=OFF`,
because the default there calculates like the original game. The replays and saves then stay in the folder of the user.

A change of the game logic, the units or the map can make the recorded replay and save useless. When such a change is intended,
record it again:

- After a change of the map, let a debug build write `Maps/MapCache.ini` again: copy `Data`, `Maps` and `Window` next to
  the program and start it with `-headless -buildmapcache`.
- Run `match-test.sh` with `RECORD=Tests/StandInData/Replays/StandInMatch.rep` and
  `RECORD_SAVE=Tests/StandInData/Saves/StandInMatch.sav`.
