#!/bin/bash
# ============================================================================
# Script   : triage.sh
# Group    : PowerPuff Girls
# Members  : Zainab Iftikhar, Areesha Aziz, Mufaza Urfan
# Date     : 2026-05-08
# Purpose  : Compute triage priority and pipe patient data to admissions.
# Usage    : ./scripts/triage.sh <name> <age> <severity 1-10>
# ============================================================================

set -euo pipefail

usage() {
    echo "Usage: $0 <name> <age> <severity 1-10>" >&2
    exit 1
}

# Ensure exactly 3 arguments are passed
[ "$#" -ne 3 ] && usage

NAME="$1"
AGE="$2"
SEVERITY="$3"
PIPE_PATH="/tmp/admissions_pipe"

# ─── Validation (Phase 1 Rubric) ────────────────────────────────────────────
if [ -z "$NAME" ] || [ "${#NAME}" -gt 63 ]; then
    echo "ERROR: Name must be 1-63 characters." >&2
    exit 1
fi
if ! echo "$NAME" | grep -qE '^[A-Za-z ]+$'; then
    echo "ERROR: Name must contain only letters and spaces." >&2
    exit 1
fi
if ! echo "$AGE" | grep -qE '^[0-9]+$'; then
    echo "ERROR: Age must be a positive integer." >&2
    exit 1
fi
if ! echo "$SEVERITY" | grep -qE '^([1-9]|10)$'; then
    echo "ERROR: Severity must be an integer between 1 and 10." >&2
    exit 1
fi

if [ ! -p "$PIPE_PATH" ]; then
    echo "ERROR: Admissions pipeline not found. Run start_hospital.sh first." >&2
    exit 1
fi

# ─── Priority Mapping (Phase 1 Rubric) ──────────────────────────────────────
if   [ "$SEVERITY" -ge 9 ]; then PRIORITY=1
elif [ "$SEVERITY" -ge 7 ]; then PRIORITY=2
elif [ "$SEVERITY" -ge 5 ]; then PRIORITY=3
elif [ "$SEVERITY" -ge 3 ]; then PRIORITY=4
else                              PRIORITY=5
fi

# Calculate memory units based on severity (1-5 units)
CARE_UNITS=$(( (SEVERITY + 1) / 2 ))
PATIENT_ID=$(date +%s%N | tail -c 8)
ARRIVAL=$(date +%s)

# Format: patient_id|name|age|severity|priority|care_units|arrival_time
RECORD="${PATIENT_ID}|${NAME}|${AGE}|${SEVERITY}|${PRIORITY}|${CARE_UNITS}|${ARRIVAL}"

echo "[TRIAGE] Dispatching Patient: $NAME | Sev: $SEVERITY | Pri: $PRIORITY | Units: $CARE_UNITS" >&2

# Pipe directly to the admissions manager
echo "$RECORD" > "$PIPE_PATH"