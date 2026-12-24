#!/bin/sh
# Lets two computer players fight on the stand-in map without a window, until one of them wins. Then plays two replays:
# the one of this match, and Replays/StandInMatch.rep, which was recorded on another system. A replay holds check sums of
# the whole match, so both only pass when this program calculates exactly the same as the one that recorded them.
# Usage: match-test.sh <path to generalszh>
# RECORD can name a file for a copy of the replay of this match.
# On Windows, run it in Git Bash. The game keeps its replays in the Documents folder of the user there.

set -u

game=$1
source=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

fail()
{
	echo "FAILED: $1"
	tail -n 40 "$work/output.txt"
	exit 1
}

# The game looks for its data in the folder of the program. Its own home folder keeps it away from the files of the user.
cp "$game" "$work" || exit 1
cp -R "$source/Data" "$source/Maps" "$source/Window" "$work" || exit 1
mkdir "$work/home"

# Runs the game with the given options and stops it when it hangs.
run()
{
	HOME="$work/home" XDG_DATA_HOME= "$work/$(basename "$game")" "$@" > "$work/output.txt" 2>&1 &
	pid=$!
	( sleep 100; kill -KILL "$pid" ) > /dev/null 2>&1 &
	watchdog=$!
	wait "$pid"
	status=$?
	kill "$watchdog" 2> /dev/null
	return "$status"
}

run -aimatch StandInMap -aiplayer StandInRed:Easy:1 -aiplayer StandInBlue:Easy:2 \
	-aimatchseed 5 -aimatchminutes 5 -aimatchreplay ThisMatch || fail "The match ended with exit code $?"
grep "^AI Match" "$work/output.txt"
grep -q "^AI Match Result: Winner" "$work/output.txt" || fail "Nobody has won the match"

replay=$(sed -n 's/^AI Match Replay: //p' "$work/output.txt" | tr '\\' '/')
[ -f "$replay" ] || fail "There is no replay at $replay"
if [ -n "${RECORD:-}" ]; then
	cp "$replay" "$RECORD" || exit 1
fi
cp "$source/Replays/StandInMatch.rep" "$(dirname "$replay")" || exit 1

for name in ThisMatch StandInMatch; do
	run -headless -replay "$name.rep" || fail "The replay $name went out of sync or did not play, exit code $?"
	grep -q "Game Time: " "$work/output.txt" || fail "The replay $name did not play"
	echo "The replay $name matches: $(grep "Game Time: " "$work/output.txt" | tail -n 1)"
done

echo "PASSED: The match was won and both replays gave the same match"
