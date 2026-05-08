#!/usr/bin/env bash
# stress_test.sh
# Rapidly fires 20 simulated patients into triage.sh to stress the queue.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
TRIAGE="$SCRIPT_DIR/triage.sh"

if [ ! -x "$TRIAGE" ]; then
    echo "ERROR: triage.sh not found or not executable at $TRIAGE" >&2
    exit 1
fi

if [ ! -p "/tmp/admissions_pipe" ]; then
    echo "ERROR: Hospital is not running. Start it with start_hospital.sh first." >&2
    exit 1
fi

# ─── Patient Data: name, age, severity ────────────────────────────────────────
# Covers all priority tiers (1-5) and all bed types (ICU, ISOLATION, GENERAL).
declare -a NAMES=(
    "Alice Morgan"    "Bob Chen"       "Carol Davis"    "David Kim"
    "Eve Patel"       "Frank Reyes"    "Grace Liu"      "Henry Osei"
    "Irene Walsh"     "James Torres"   "Karen Nguyen"   "Leo Bakker"
    "Mia Johansson"   "Nolan Singh"    "Olivia Russo"   "Paul Dubois"
    "Quinn Martinez"  "Rose Tanaka"    "Sam Fisher"     "Tina Volkov"
)
declare -a AGES=(
    45 72 30 58 21 66 39 81 27 54
    62 19 48 35 77 41 29 68 52 44
)
declare -a SEVERITIES=(
    10 9 8 7 6 5 4 3 2 1
     9 8 7 6 5 4 3 2 1 10
)

TOTAL=${#NAMES[@]}
echo "=== Stress Test: sending $TOTAL patients ==="
echo ""

for (( i=0; i<TOTAL; i++ )); do
    NAME="${NAMES[$i]}"
    AGE="${AGES[$i]}"
    SEV="${SEVERITIES[$i]}"

    echo "--- Patient $((i+1))/$TOTAL: $NAME | Age $AGE | Severity $SEV ---"
    "$TRIAGE" "$NAME" "$AGE" "$SEV" || echo "  WARNING: triage.sh failed for patient $((i+1))"

    # Brief delay to avoid flooding the pipe faster than admissions can read.
    # 0.2s gives ~5 patients/sec — stressful but not pipe-breaking.
    sleep 0.2
done

echo ""
echo "=== Stress test complete: $TOTAL patients submitted ==="
echo "    Monitor logs with: tail -f /tmp/hospital.log"
