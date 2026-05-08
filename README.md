# Hospital Patient Triage & Bed Allocator

## Overview

Hospital Patient Triage & Bed Allocator is a Linux-based Operating Systems project developed in C. The system simulates a hospital emergency room where patients are admitted, prioritized, assigned beds, treated, and discharged concurrently.

The project demonstrates practical implementation of core Operating Systems concepts including process management, inter-process communication, CPU scheduling, synchronization, threading, and memory management.

---

## Features

* Patient triage and priority assignment
* Process creation using `fork()` and `execv()`
* Inter-Process Communication using Pipes, FIFO, and Shared Memory
* Priority-based scheduling
* POSIX multithreading
* Synchronization using Mutexes, Condition Variables, and Semaphores
* Best-Fit, First-Fit, and Worst-Fit memory allocation
* Fragmentation and paging simulation
* Logging and scheduling reports

---

## Technologies Used

* C Programming
* Linux / POSIX APIs
* GCC Compiler
* pthread library
* Shared Memory
* Named FIFO
* Semaphores

---

## Project Structure

```bash
src/        -> Source files
scripts/    -> Shell scripts
logs/       -> Scheduling and memory logs
Makefile    -> Build system
README.md   -> Documentation
```

---

## Build Instructions

Compile the project using:

```bash
make all
```

Clean compiled files:

```bash
make clean
```

Run the project:

```bash
make run
```

Run tests:

```bash
make test
```

---

## How to Run

Start the hospital system:

```bash
./start_hospital.sh
```

Run patient triage:

```bash
./triage.sh <name> <age> <severity>
```

Example:

```bash
./triage.sh Ali 22 9
```

Stop the system:

```bash
./stop_hospital.sh
```

---

## OS Concepts Demonstrated

* Process Management
* Inter-Process Communication (IPC)
* CPU Scheduling
* POSIX Threads
* Synchronization
* Semaphores
* Shared Memory
* Memory Allocation Strategies
* Fragmentation Handling
* Paging Simulation

---

## Personal Contribution

* Implemented scheduling and patient queue handling
* Worked on synchronization using mutexes and semaphores
* Assisted in memory allocation and fragmentation reporting
* Tested concurrency and debugging race conditions

---

## Authors

* Mufaza Urfan
* Areesha Aziz
* Zainab Iftikhar
  
