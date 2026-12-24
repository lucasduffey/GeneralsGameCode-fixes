# Stand-in data

The smallest set of data files with which Zero Hour starts. We wrote these files for this project, so the
engine can be tested without a copy of the game. Nothing here comes from the original game.

The engine stops during startup when one of these files is missing. Most of them only have to exist.
The menu layouts in `Window` are only used when the game opens a window.
The only sound is the click of a button, and the only movie is a logo that `make-movie.py` has written. There are no units, maps or pictures, so this data cannot start a match.

`boot-test.sh` starts the game with this data, lets it run for a few seconds, and asks it to quit:

```sh
Tests/StandInData/boot-test.sh build/native/GeneralsMD/generalszh
Tests/StandInData/boot-test.sh --window build/native/GeneralsMD/generalszh
```

With `--window`, the variable `SCREENSHOT` can name a PNG file for a picture of the screen. `check-menu.py` checks
that such a picture, converted to BMP, shows the main menu.
