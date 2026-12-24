#!/bin/sh
# Starts Zero Hour without a window on the stand-in data, lets it run, and asks it to quit.
# Fails when the game stops by itself, crashes, or does not quit normally.
# Usage: boot-test.sh <path to generalszh> [seconds to run]

set -u

game=$1
seconds=${2:-5}
data=$(cd "$(dirname "$0")" && pwd)/Data
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

fail()
{
	echo "FAILED: $1"
	tail -n 40 "$work/output.txt"
	[ -f "$work/DebugLogFileD.txt" ] && tail -n 40 "$work/DebugLogFileD.txt"
	exit 1
}

# The game looks for its data in the folder of the program. Its own home folder keeps it away from the files of the user.
cp "$game" "$work/generalszh" || exit 1
cp -R "$data" "$work/Data" || exit 1
mkdir "$work/home"

HOME="$work/home" XDG_DATA_HOME= "$work/generalszh" -headless > "$work/output.txt" 2>&1 &
pid=$!

sleep "$seconds"
if ! kill -TERM "$pid" 2> /dev/null; then
	wait "$pid"
	fail "The game stopped by itself with exit code $?"
fi

# The game answers the signal in its main loop, so a normal exit also shows that the startup has completed.
( sleep 30; kill -KILL "$pid" ) > /dev/null 2>&1 &
watchdog=$!
wait "$pid"
status=$?
kill "$watchdog" 2> /dev/null

[ "$status" -eq 0 ] || fail "The game quit with exit code $status"
echo "PASSED: The game ran for $seconds seconds and quit normally"
