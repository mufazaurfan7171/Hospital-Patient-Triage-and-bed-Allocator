/*
 * ============================================================================
 * Project  : Hospital Patient Triage & Bed Allocator
 * File     : patient_simulator.c
 * Group    : PowerPuff Girls
 * Members  : Zainab Iftikhar, Areesha Aziz, Mufaza Urfan
 * Date     : 2026-05-08
 * Purpose  : Simulates patient treatment duration and signals discharge.
 * Compile  : gcc -Wall -Wextra -pthread
 * ============================================================================
 */

#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <time.h>

#include "bed_allocator.h"

int main(int argc, char *argv[])
{
    if (argc != 6) {
        fprintf(stderr,
                "Usage: patient_simulator <id> <name> <severity>"
                " <bed_type> <partition_id>\n");
        return 1;
    }

    int   patient_id   = atoi(argv[1]);
    char *name         = argv[2];
    int   severity     = atoi(argv[3]);
    char *bed_type     = argv[4];
    int   partition_id = atoi(argv[5]);

    /* Seed RNG with patient_id for repeatable-per-patient variance. */
    srand((unsigned int)(patient_id ^ (unsigned int)time(NULL)));

    /* Stay duration based on bed type. */
    int stay_min, stay_max;
    if (strcmp(bed_type, "ICU") == 0) {
        stay_min = 5;  stay_max = 15;
    } else if (strcmp(bed_type, "ISOLATION") == 0) {
        stay_min = 3;  stay_max = 10;
    } else {
        stay_min = 2;  stay_max = 8;
    }
    int stay_seconds = stay_min + rand() % (stay_max - stay_min + 1);

    printf("[PATIENT %d] %s admitted — %s ward, partition %d, severity %d, stay %ds\n",
           patient_id, name, bed_type, partition_id, severity, stay_seconds);
    fflush(stdout);

    sleep((unsigned int)stay_seconds);

    /* Write discharge signal to the named FIFO. */
    int fd = open(DISCHARGE_FIFO, O_WRONLY);
    if (fd < 0) {
        perror("patient_simulator: open discharge fifo");
        return 1;
    }

    char msg[32];
    int  msg_len = snprintf(msg, sizeof(msg), "%d\n", patient_id);
    if (write(fd, msg, (size_t)msg_len) < 0)
        perror("patient_simulator: write discharge fifo");
    close(fd);

    printf("[PATIENT %d] %s discharged from %s after %ds\n",
           patient_id, name, bed_type, stay_seconds);
    fflush(stdout);

    return 0;
}