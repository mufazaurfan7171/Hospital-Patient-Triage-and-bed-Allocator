#!/bin/bash
# ============================================================================
# Script   : stop_hospital.sh
# Group    : PowerPuff Girls
# Members  : Zainab Iftikhar, Areesha Aziz, Mufaza Urfan
# Date     : 2026-05-08
# Purpose  : Gracefully shuts down the hospital and cleans all IPC resources.
# ============================================================================

set -uo pipefail

# ─── Configuration ──────────────────────────────────────────────────────────
ADMISSIONS_PIPE="/tmp/admissions_pipe"
DISCHARGE_FIFO="/tmp/discharge_fifo"
PID_FILE="/tmp/hospital_admissions.pid"
LOG_FILE="logs/hospital.log"
SHM_KEY="0xB3D0"

echo "[STOP] Initiating Hospital System Shutdown..."

# ─── 1. Kill Processes ──────────────────────────────────────────────────────
if [ -f "$PID_FILE" ]; then
    ADMISSIONS_PID=$(cat "$PID_FILE")
    if kill -0 "$ADMISSIONS_PID" 2>/dev/null; then
        kill -SIGTERM "$ADMISSIONS_PID" 2>/dev/null
        sleep 1
        kill -0 "$ADMISSIONS_PID" 2>/dev/null && kill -SIGKILL "$ADMISSIONS_PID" 2>/dev/null
        echo "[STOP] Admissions manager (PID=$ADMISSIONS_PID) terminated."
    fi
    rm -f "$PID_FILE"
else
    pkill -SIGTERM -x admissions 2>/dev/null || true
fi

pkill -SIGTERM -x patient_simulator 2>/dev/null && echo "[STOP] Lingering patient simulators terminated." || true

# ─── 2. Clean FIFOs & System V Shared Memory ────────────────────────────────
rm -f "$ADMISSIONS_PIPE"
rm -f "$DISCHARGE_FIFO"

SHMID=$(ipcs -m 2>/dev/null | awk -v key="$SHM_KEY" '$1 == key {print $2}')
if [ -n "$SHMID" ]; then
    ipcrm -m "$SHMID" && echo "[STOP] Shared memory segment successfully removed."
fi

# ─── 3. Clean POSIX Semaphores ──────────────────────────────────────────────
rm -f /dev/shm/sem.hospital_icu_sem 
rm -f /dev/shm/sem.hospital_iso_sem 
rm -f /dev/shm/sem.hospital_q_items 
rm -f /dev/shm/sem.hospital_q_spaces
echo "[STOP] POSIX Semaphores unlinked."

# ─── 4. Print Final Ward Summary (Phase 1 & Phase 2C Rubric) ────────────────
echo ""
echo "=========================================================="
echo "                 FINAL WARD SUMMARY                       "
echo "=========================================================="
if [ -f "logs/schedule_log.txt" ]; then
    awk '{
        for(i=1; i<=NF; i++) {
            if ($i == "Time:") { sum += $(i+1); count++ }
        }
    } END {
        if (count > 0) {
            avg_wait = sum / count;
            # Approx Turnaround = Wait Time + Average Treatment Time (7.5s)
            avg_turnaround = avg_wait + 7.5; 
            printf " Total Patients Served   : %d\n", count;
            printf " Average Waiting Time    : %.2f sec\n", avg_wait;
            printf " Average Turnaround Time : %.2f sec\n", avg_turnaround;
        } else {
            print " No patients served this session."
        }
    }' logs/schedule_log.txt
else
    echo " No scheduling logs found."
fi

# ─── 5. Archive Logs ────────────────────────────────────────────────────────
if [ -f "$LOG_FILE" ]; then
    ARCHIVE="logs/hospital_archive_$(date +%Y%m%d_%H%M%S).log"
    mv "$LOG_FILE" "$ARCHIVE"
fi

echo "=========================================================="
echo " HOSPITAL CLOSED. All IPC resources cleanly released.     "
echo "=========================================================="