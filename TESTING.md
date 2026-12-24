# Test Replays

The GeneralsReplays folder contains replays and the required maps that are tested in CI to ensure that the game is retail compatible.

You can also test with these replays locally:
- Copy the replays into a subfolder in your `%USERPROFILE%/Documents/Command and Conquer Generals Zero Hour Data/Replays` folder.
- Copy the maps into `%USERPROFILE%/Documents/Command and Conquer Generals Zero Hour Data/Maps`
- Start the test with this: (copy into a .bat file next to your executable)
```
START /B /W generalszh.exe -jobs 4 -headless -replay subfolder/*.rep > replay_check.log
echo %errorlevel%
PAUSE
```
It will run the game in the background and check that each replay is compatible. You need to use a VC6 build with optimizations and RTS_BUILD_OPTION_DEBUG = OFF, otherwise the game won't be compatible.

# AI Matches

The game can play a skirmish match between computer players without a window, as fast as the machine allows. It records a regular replay, prints the result and exits. Start it like the replay test, because the game prints nothing to a console that it was not redirected to:
```
START /B /W generalszh.exe -aimatch "Tournament Desert" -aiplayer America:Hard -aiplayer China:Hard -aimatchseed 1234 -aimatchreplay aimatch_1234 > aimatch_1234.log
echo %errorlevel%
```

| Option | Meaning |
|---|---|
| `-aimatch <map>` | Map name, or map path as in `Maps\Tournament Desert\Tournament Desert.map`. Implies `-headless`. |
| `-aiplayer <Faction>[:<Difficulty>[:<StartPosition>]]` | Adds a computer player. Pass it 2 or more times. Faction is a player template name with or without the Faction prefix, or Random. Difficulty is Easy, Medium (default) or Hard. Start positions count from 1 and are random by default. |
| `-aimatchseed <number>` | Logic random seed, 0 by default. |
| `-aimatchminutes <number>` | Game time limit in minutes, 60 by default. |
| `-aimatchreplay <filename>` | Also copies the replay to this name in the Replays folder. An existing replay of that name is replaced, so use a different name for every match. |
| `-aimatchsave <frame>` | Saves the game in this logic frame, loads it again and continues. There are 30 frames in a second. The replay ends at that frame. |
| `-aimatchload <filename>` | With `-aimatchsave`, loads this file of the Save folder instead of the one that was just saved. |

All computer players are enemies of each other. The local player is an observer.

The exit code is 0 when the match ended with a winner or a draw, 2 when it reached the time limit, and 1 on errors. The log contains lines such as `AI Match Result: Winner Player 1 FactionAmerica Hard`, `AI Match End Frame`, `AI Match Last CRC` and `AI Match Replay`. `AI Match Score` and `AI Match Built` say what each player has built, destroyed and earned.

The same executable, game data, options and seed give the same match, so two runs must print the same result, end frame and CRC. The recorded replay must also pass the replay test above:
```
START /B /W generalszh.exe -headless -replay aimatch_1234.rep > aimatch_1234_replay.log
echo %errorlevel%
```

# Unit Tests

Unit tests use [Google Test](https://github.com/TheSuperHackers/google-test). They need a C++17 compiler, so they are not available with VC6. Enable them with `RTS_BUILD_OPTION_TESTS` and run them with CTest:
```
cmake --preset win32 -DRTS_BUILD_OPTION_TESTS=ON
cmake --build --preset win32
ctest --preset win32
```
Visual Studio also lists the tests in its Test Explorer. A test executable can be run directly as well, for example with `--gtest_filter=AsciiString.*` or with `--gtest_break_on_failure` to stop in the debugger.

Each game has one test executable, g_googletest for Generals and z_googletest for Zero Hour. It compiles the tests of all layers:

| Sources | Tests |
|---|---|
| Tests/Google/Dependencies | Dependencies code. It must not use Core. |
| Tests/Google/Core | Core game engine and libraries. |

Use C++ define RTS_GENERALS when adding game specific tests to Core.

A test file is named after the file it tests and follows its naming style, for example stringex_test.cpp for stringex.h and AsciiStringTest.cpp for AsciiString.h.

A failed `DEBUG_ASSERTCRASH` fails the running test in builds with debug crashing, which are the debug presets and builds with `RTS_DEBUG_CRASHING=ON`. Release builds compile these asserts out, so a test must not rely on them alone. CI runs the tests in release, profile and debug builds.

A `RELEASE_CRASH` reports its reason as a failure of the running test and then exits the test executable. Expected release crashes can be tested with `EXPECT_EXIT(..., ::testing::ExitedWithCode(1), "")`.

The test executables use the regular user data folder of the game, so a `RELEASE_CRASH` also writes its ReleaseCrashInfo.txt there.

# Benchmarks

Benchmarks use [Google Benchmark](https://github.com/TheSuperHackers/google-benchmark). Enable them with `RTS_BUILD_OPTION_BENCHMARKS`. They are organized like the unit tests under Benchmarks/Google, with the executables g_googlebenchmark and z_googlebenchmark. CI builds them, but does not run them.

Run benchmarks from a Release build. Select benchmarks with `--benchmark_filter=<regex>`, and use `--benchmark_out=<file>.json` to compare the results before and after a change.

The `BM_INIScan` benchmarks compare the production numeric scanners with the original `sscanf` conversion and failure check. Ordinary inputs exercise `from_chars`; overflow and underflow inputs exercise the range fallback. Each iteration parses four fixed tokens, so divide the reported CPU time by four for ns/token. `items_per_second` already counts individual tokens. Range-error `sscanf` results characterize the local CRT and are not portable C behavior. These measurements do not represent game startup time or the frequency of range errors in game data.

For example, from an x86 developer shell:
```
cmake --preset win32 -DRTS_BUILD_OPTION_BENCHMARKS=ON
cmake --build --preset win32 --target z_googlebenchmark g_googlebenchmark
build/win32/Benchmarks/Google/Release/z_googlebenchmark.exe --benchmark_filter=^BM_INIScan --benchmark_min_time=0.2s --benchmark_repetitions=5 --benchmark_enable_random_interleaving=true --benchmark_out=ini-benchmark.json --benchmark_out_format=json
```
Use the median CPU time for each case when comparing repeated runs. The same filter also works with `g_googlebenchmark.exe`. Relative output paths are resolved from the executable's directory; use an absolute `--benchmark_out` path to save elsewhere.
