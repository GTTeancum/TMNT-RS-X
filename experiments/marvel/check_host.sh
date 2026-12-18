#!/bin/sh
# Build and validate only the standalone Marvel recovery code.
# Usage: sh check_host.sh [private PC game .7z]
set -eu
umask 077
if [ "$#" -gt 1 ]; then
    printf '%s\n' 'Usage: sh check_host.sh [private PC game .7z]' >&2
    exit 2
fi
archive=${1-}
case "$archive" in
    ''|/*) ;;
    *) archive="$(pwd)/$archive" ;;
esac
src=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
trap 'exit 1' HUP INT TERM
cd "$src"

build_test() {
    "${CC:-cc}" -std=c99 -Wall -Wextra -Werror -pedantic "-D$2" "$1.c" -lm -o "$work/$1"
    "$work/$1"
}

build_shared() {
    "${CC:-cc}" -std=c99 -Wall -Wextra -Werror -pedantic -shared -fPIC "$1.c" -lm -o "$work/lib$1.so"
}

expect_failure() {
    expected=$1; shift
    status=0
    "$@" > "$work/negative.log" 2>&1 || status=$?
    if [ "$status" -ne 1 ] || ! grep -Fq "$expected" "$work/negative.log"; then
        printf 'Negative test did not fail as expected (exit %s).\n' "$status" >&2
        cat "$work/negative.log" >&2
        exit 1
    fi
}

build_test wave_rules MARVEL_WAVE_RULES_TEST
build_test wave_clock MARVEL_WAVE_CLOCK_TEST
build_test story_result MARVEL_STORY_RESULT_TEST
build_test combat_overlap MARVEL_COMBAT_OVERLAP_TEST
build_test animation_step MARVEL_ANIMATION_STEP_TEST
build_test single_hit MARVEL_SINGLE_HIT_TEST
build_test team_swap MARVEL_TEAM_SWAP_TEST
build_test ground_walk MARVEL_GROUND_WALK_TEST
build_test enemy_combat_gate MARVEL_ENEMY_COMBAT_GATE_TEST
build_test enemy_range MARVEL_ENEMY_RANGE_TEST
build_test enemy_seek MARVEL_ENEMY_SEEK_TEST
build_test enemy_dropin MARVEL_ENEMY_DROPIN_TEST
build_test first_bug_sequence MARVEL_FIRST_BUG_SEQUENCE_TEST

if [ -z "$archive" ]; then
    printf '%s\n' 'Synthetic checks passed. Owned-data checks not requested.'
    exit 0
fi

build_shared wave_rules
build_shared combat_overlap
build_shared animation_step
build_shared single_hit
build_shared team_swap
build_shared ground_walk
build_shared first_encounter_core
build_shared controlled_enemy_attack
build_shared enemy_combat_gate
build_shared enemy_seek
build_shared enemy_dropin
build_shared first_bug_sequence
python3 replay_new_york.py "$archive" "$work/libwave_rules.so"
expect_failure 'FAIL:' python3 replay_new_york.py "$work/missing.7z" "$work/libwave_rules.so"
expect_failure 'C returned' python3 replay_new_york.py "$archive" "$work/libwave_rules.so" --inject-mismatch

python3 recover_combat.py "$archive" > "$work/combat.json"
run_combat() {
    python3 replay_combat_overlap.py "$1" "$work/libcombat_overlap.so" \
        "$work/libanimation_step.so" "$work/libsingle_hit.so"
}
run_combat "$work/combat.json"
expect_failure 'FAIL:' run_combat "$work/missing.json"
python3 - "$work/combat.json" "$work/altered.json" <<'PY'
import json
import sys
with open(sys.argv[1], encoding="utf-8") as f:
    data = json.load(f)
frames = data["spider"]["animations"]["Attack1"]["frames"]
for frame in frames:
    frame["attack_boxes"] = []
with open(sys.argv[2], "w", encoding="utf-8") as f:
    json.dump(data, f)
PY
expect_failure 'fixture shape did not match' run_combat "$work/altered.json"
python3 replay_ground_swap.py "$archive" "$work/libteam_swap.so"
expect_failure 'FAIL:' python3 replay_ground_swap.py "$work/missing.7z" "$work/libteam_swap.so"
expect_failure 'in-window' python3 replay_ground_swap.py "$archive" "$work/libteam_swap.so" --inject-mismatch
python3 first_encounter_trace.py "$archive" "$work/combat.json" "$work" > "$work/encounter.json"
expect_failure 'FAIL:' python3 first_encounter_trace.py "$archive" "$work/missing.json" "$work"
expect_failure 'single authored strike box' python3 first_encounter_trace.py "$archive" "$work/altered.json" "$work"
printf '%s\n' 'Combined hit/duplicate-suppression/swap trace passed.'
python3 replay_ground_walk.py "$archive" "$work/combat.json" "$work/libground_walk.so"
python3 replay_native_encounter.py "$archive" "$work/combat.json" "$work/libfirst_encounter_core.so" --walk
expect_failure 'FAIL:' python3 replay_native_encounter.py "$archive" "$work/missing.json" "$work/libfirst_encounter_core.so"
expect_failure 'expected one neutral hit' python3 replay_native_encounter.py "$archive" "$work/combat.json" "$work/libfirst_encounter_core.so" --walk --inject-mismatch
python3 replay_enemy_attack.py "$work/combat.json" "$work/libanimation_step.so" "$work/libcombat_overlap.so"
python3 replay_controlled_enemy.py "$work/combat.json" "$work/libcontrolled_enemy_attack.so"
expect_failure 'expected one 10-damage' python3 replay_controlled_enemy.py "$work/combat.json" "$work/libcontrolled_enemy_attack.so" --inject-mismatch
run_enemy_approach() {
    a=$1; shift
    python3 replay_controlled_enemy.py "$work/combat.json" "$work/libcontrolled_enemy_attack.so" \
        --archive "$a" --seek-library "$work/libenemy_seek.so" "$@"
}
run_enemy_approach "$archive"
expect_failure 'FAIL:' run_enemy_approach "$work/missing.7z"
expect_failure 'expected one 10-damage' run_enemy_approach "$archive" --inject-mismatch
run_bug_dropin() {
    python3 replay_bug_dropin.py "$1" "$work/libenemy_dropin.so" "$work/libanimation_step.so" ${2+"$2"}
}
run_bug_dropin "$archive"
expect_failure 'FAIL:' run_bug_dropin "$work/missing.7z"
expect_failure 'expected authored Land end' run_bug_dropin "$archive" --inject-mismatch
python3 replay_hurt_clock.py "$archive" "$work/libenemy_combat_gate.so"
expect_failure 'authored reference' python3 replay_hurt_clock.py "$archive" "$work/libenemy_combat_gate.so" --inject-mismatch
run_bug_sequence() {
    sequence_archive=$1; shift
    python3 replay_bug_sequence.py "$sequence_archive" "$work/combat.json" \
        "$work/libfirst_bug_sequence.so" "$@"
}
run_bug_sequence "$archive"
expect_failure 'FAIL:' run_bug_sequence "$work/missing.7z"
expect_failure 'native sequence outcome' run_bug_sequence "$archive" --inject-mismatch
printf '%s\n' 'Owned-data checks and negative controls passed.'
