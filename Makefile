# ============================================================================
# Project  : Hospital Patient Triage & Bed Allocator
# Group    : PowerPuff Girls
# Compile  : gcc -Wall -Wextra -pthread
# ============================================================================

CC       := gcc
CFLAGS   := -Wall -Wextra -pthread -g -Isrc
LDFLAGS  := -pthread -lrt

SRC_DIR  := src
BIN_DIR  := bin
SCR_DIR  := scripts

ADMISSIONS_SRC  := $(SRC_DIR)/admissions.c
SIMULATOR_SRC   := $(SRC_DIR)/patient_simulator.c

ADMISSIONS_BIN  := $(BIN_DIR)/admissions
SIMULATOR_BIN   := $(BIN_DIR)/patient_simulator

.PHONY: all clean run test stop

# ─── Default Target (Compiles everything) ───────────────────────────────────
all: $(BIN_DIR) $(ADMISSIONS_BIN) $(SIMULATOR_BIN)

$(BIN_DIR):
	mkdir -p $(BIN_DIR)
	mkdir -p logs

$(ADMISSIONS_BIN): $(ADMISSIONS_SRC) $(SRC_DIR)/bed_allocator.h
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

$(SIMULATOR_BIN): $(SIMULATOR_SRC) $(SRC_DIR)/bed_allocator.h
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

# ─── Run (Starts the hospital system) ───────────────────────────────────────
run: all
	chmod +x $(SCR_DIR)/start_hospital.sh
	$(SCR_DIR)/start_hospital.sh

# ─── Stop (Cleans up the hospital system) ───────────────────────────────────
stop:
	chmod +x $(SCR_DIR)/stop_hospital.sh
	$(SCR_DIR)/stop_hospital.sh

# ─── Test (Fires test patients into triage) ─────────────────────────────────
test:
	@chmod +x $(SCR_DIR)/triage.sh
	@echo "=== Sending 5 test patients ==="
	@$(SCR_DIR)/triage.sh "Blossom" 20 9
	@sleep 0.5
	@$(SCR_DIR)/triage.sh "Bubbles" 20 5
	@sleep 0.5
	@$(SCR_DIR)/triage.sh "Buttercup" 20 7
	@sleep 0.5
	@$(SCR_DIR)/triage.sh "Professor Utonium" 45 2
	@sleep 0.5
	@$(SCR_DIR)/triage.sh "Mojo Jojo" 30 10
	@echo "=== Test patients dispatched ==="

# ─── Clean (Removes binaries and logs) ──────────────────────────────────────
clean: stop
	rm -rf $(BIN_DIR)
	rm -rf logs/*
	@echo "Binaries and logs removed."