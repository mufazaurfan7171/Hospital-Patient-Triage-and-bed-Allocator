#!/bin/bash
# ============================================================================
# Script   : start_hospital.sh
# Group    : PowerPuff Girls
# Members  : Zainab Iftikhar, Areesha Aziz, Mufaza Urfan
# Date     : 2026-05-08
# Purpose  : Initialize IPC resources and launch the admissions process.
# ============================================================================

set -euo pipefail

# ─── Configuration ──────────────────────────────────────────────────────────
BIN_DIR="$(cd "$(dirname "$0")/../bin" && pwd)"
ADMISSIONS_BIN="$BIN_DIR/admissions"
ADMISSIONS_PIPE="/tmp/admissions_pipe"
DISCHARGE_FIFO="/tmp/discharge_fifo"
LOG_FILE="logs/hospital.log"
PID_FILE="/tmp/hospital_admissions.pid"
SHM_KEY="0xB3D0"

# ─── Pre-flight Checks ──────────────────────────────────────────────────────
if [ ! -x "$ADMISSIONS_BIN" ]; then
    echo "ERROR: $ADMISSIONS_BIN not found. Compile using 'make all' first." >&2
    exit 1
fi

if [ -f "$PID_FILE" ]; then
    OLD_PID=$(cat "$PID_FILE")
    if kill -0 "$OLD_PID" 2>/dev/null; then
        echo "ERROR: Hospital already running (PID $OLD_PID). Run stop_hospital.sh first." >&2
        exit 1
    fi
    rm -f "$PID_FILE"
fi

# ─── Startup Banner (Phase 1 Rubric) ────────────────────────────────────────
clear
echo "=========================================================="
echo "         HOSPITAL PATIENT TRIAGE & BED ALLOCATOR          "
echo "=========================================================="
echo " Capacity : 4 ICU | 4 Isolation | 12 General Ward Beds    "
echo " Memory   : 100 Care Units (Simulated Contiguous Block)   "
echo "=========================================================="
echo "[START] Initializing Hospital System..."

# Ensure logs directory exists
mkdir -p logs

# ─── Clean Stale IPC Resources ──────────────────────────────────────────────
# Remove stale shared memory
SHMID=$(ipcs -m 2>/dev/null | awk -v key="$SHM_KEY" '$1 == key {print $2}')
if [ -n "$SHMID" ]; then
    ipcrm -m "$SHMID" 2>/dev/null && echo "[START] Cleared stale shared memory."
fi

# Remove stale named semaphores (Linux specific path)
rm -f /dev/shm/sem.hospital_icu_sem /dev/shm/sem.hospital_iso_sem /dev/shm/sem.hospital_q_items /dev/shm/sem.hospital_q_spaces 2>/dev/null

# ─── Create Named FIFOs ─────────────────────────────────────────────────────
[ -p "$ADMISSIONS_PIPE" ] || mkfifo "$ADMISSIONS_PIPE"
echo "[START] Admissions pipe ready : $ADMISSIONS_PIPE"

[ -p "$DISCHARGE_FIFO" ] || mkfifo "$DISCHARGE_FIFO"
echo "[START] Discharge FIFO ready  : $DISCHARGE_FIFO"

# ─── Launch Admissions Process ──────────────────────────────────────────────
echo "[START] Launching admissions manager in background..."

# You can change --best to --first or --worst here
"$ADMISSIONS_BIN" "$ADMISSIONS_PIPE" --best >> "$LOG_FILE" 2>&1 &
ADMISSIONS_PID=$!
echo "$ADMISSIONS_PID" > "$PID_FILE"

echo "[START] Admissions running (PID=$ADMISSIONS_PID)."
echo "[START] Hospital is OPEN. Ready for triage."
echo "=========================================================="
echo "Monitor real-time logs using: tail -f logs/hospital.log"