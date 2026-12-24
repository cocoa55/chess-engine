#!/bin/bash
# Is the new version stronger? Plays two versions of the engine against each other.
#
#   ./tools/match.sh                 last commit against the files as they are now
#   ./tools/match.sh abc123          that commit against the files as they are now
#   ./tools/match.sh abc123 def456   two commits
#
# GAMES=2000 plays more games (1000 if you don't say), for a surer answer.
# TC=5+0.05 gives each side 5 seconds a game plus 0.05 a move, once the engine follows a clock.
set -euo pipefail

old=${1:-HEAD}
new=${2:-.}
games=${GAMES:-1000}
tc=${TC:-600+10} # so long that nobody runs out
fastchess=${FASTCHESS:-$HOME/fastchess/fastchess}

cd "$(dirname "$0")/.."
repo=$PWD
work=$(mktemp -d "${TMPDIR:-/tmp}/chess-match.XXXXXX")

if [ ! -x "$fastchess" ]; then
    echo "fastchess, which runs the games, isn't installed. Install it once with:"
    echo "  git clone --depth 1 --branch v1.8.3-alpha https://github.com/Disservin/fastchess ~/fastchess"
    echo "  make -C ~/fastchess -j CXX=clang++"
    exit 1
fi

# build <commit, or . for the files here> <old or new>
build() {
    local source=$repo
    if [ "$1" != . ]; then
        source=$work/$2-source
        mkdir "$source"
        git archive "$1" | tar -x -C "$source"
    fi
    c++ -std=c++20 -O2 "$source/main.cpp" -o "$work/$2"
}

echo "old: $old"
echo "new: $([ "$new" = . ] && echo "the files here" || echo "$new")"
build "$old" old
build "$new" new

cores=$(getconf _NPROCESSORS_ONLN)
cd "$work"
# each opening is played twice, so both versions get both sides of it
"$fastchess" \
    -engine cmd="$work/new" name=new -engine cmd="$work/old" name=old \
    -each tc="$tc" \
    -openings file="$repo/tools/openings.epd" format=epd order=sequential \
    -rounds $((games / 2)) -repeat -recover -concurrency $((cores > 1 ? cores / 2 : 1)) \
    -ratinginterval 0 -pgnout file=games.pgn > log.txt 2>&1 &
match=$!
trap 'kill $match 2>/dev/null || true' EXIT
while kill -0 $match 2>/dev/null; do
    printf '\r%s of %s games' "$(grep -c '^Finished game' log.txt || true)" "$games"
    sleep 1
done
printf '\r                              \r'
wait $match || { tail -5 log.txt; exit 1; }

awk '
    /^Elo:/   { elo = $2; error = $4; sub(/,/, "", error) }
    /^Games:/ { gsub(/,/, ""); played = $2; wins = $4; losses = $6; draws = $8 }
    /^Finished game/ && /illegal|disconnect|stall|on time/ { bad++; if (bad <= 3) print "problem: " $0 }
    END {
        if (!played) { print "no result, see log.txt"; exit 1 }
        printf "new won %d, drew %d, lost %d\n", wins, draws, losses
        if (wins + draws == 0 || losses + draws == 0) { print "one side won every game, too lopsided to measure"; exit }
        if (elo + 0 == 0 && error + 0 == 0) { print "no difference: every opening came out even"; exit }
        printf "rating difference: %+.0f, give or take %.0f\n", elo, error
        if (elo - error > 0)      print "new is stronger"
        else if (elo + error < 0) print "new is weaker"
        else                      print "too close to call"
        if (bad) printf "%d games ended by a crash, illegal move or clock: fix that first\n", bad
    }' log.txt
echo "games: $work/games.pgn"
