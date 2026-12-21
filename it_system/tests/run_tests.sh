#!/usr/bin/env bash
# Runs the Phase 2 regression suite: unit tests + end-to-end output diffs.
set -u
cd "$(dirname "$0")/.."

BIN=./it_support
OUTDIR=$(mktemp -d)
fail=0

# --- Phase 1.2 unit tests -------------------------------------------------
unit_log="$OUTDIR/unit.log"
$BIN -t > "$unit_log" 2>&1
if grep -q "\[FAIL\]" "$unit_log"; then
    echo "[FAIL] unit tests"
    grep "\[FAIL\]" "$unit_log"
    fail=1
else
    n=$(grep -c "\[PASS\]" "$unit_log")
    echo "[PASS] unit tests ($n checks)"
fi

# --- End-to-end cases -----------------------------------------------------
run_case() {
    name=$1; input=$2; expected=$3
    console="$OUTDIR/$name.console"
    result="$OUTDIR/$name.result"
    $BIN -s "$input" "$result" > "$console" 2>&1
    if ! grep -q "Silent Mode, Simulation Starts..." "$console" ||
       ! grep -q "Simulation ends, Output file created." "$console"; then
        echo "[FAIL] $name (silent-mode console messages)"
        fail=1
        return
    fi
    if diff -u "$expected" "$result" > "$OUTDIR/$name.diff"; then
        echo "[PASS] $name"
    else
        echo "[FAIL] $name"
        cat "$OUTDIR/$name.diff"
        fail=1
    fi
}

run_case sample                tests/sample_input.txt                tests/expected_sample.txt
run_case cancel_in_service     tests/cancel_in_service.txt          tests/expected_cancel_in_service.txt
run_case cancel_same_minute    tests/cancel_waiting_same_minute.txt tests/expected_cancel_waiting_same_minute.txt
run_case ur_fallback_st        tests/ur_fallback_st.txt             tests/expected_ur_fallback_st.txt
run_case zero_requests         tests/zero_requests.txt              tests/expected_zero_requests.txt
run_case completion_vs_cancel  tests/completion_vs_cancel.txt       tests/expected_completion_vs_cancel.txt
run_case mixed_scheduling      tests/mixed_scheduling.txt           tests/expected_mixed_scheduling.txt
run_case ignored_cancels       tests/ignored_cancels.txt            tests/expected_ignored_cancels.txt

# --- Interactive mode must produce the identical output file --------------
iresult="$OUTDIR/interactive.result"
printf '1\ntests/sample_input.txt\n\n\n\n\n\n' | $BIN > "$OUTDIR/interactive.console" 2>&1
if [ -f output.txt ] && diff -q tests/expected_sample.txt output.txt > /dev/null; then
    echo "[PASS] interactive mode matches sample output"
else
    echo "[FAIL] interactive mode output differs"
    fail=1
fi

echo ""
if [ "$fail" -eq 0 ]; then
    echo "All tests passed."
else
    echo "SOME TESTS FAILED."
fi
exit $fail
