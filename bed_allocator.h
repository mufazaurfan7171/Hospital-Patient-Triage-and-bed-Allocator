/*
 * ============================================================================
 * Project  : Hospital Patient Triage & Bed Allocator
 * File     : bed_allocator.h
 * Group    : PowerPuff Girls
 * Members  : Zainab Iftikhar, Areesha Aziz, Mufaza Urfan
 * Date     : 2026-05-08
 * Purpose  : Shared structs, constants, and function prototypes.
 * Compile  : gcc -Wall -Wextra -pthread
 * ============================================================================
 */

#ifndef BED_ALLOCATOR_H
#define BED_ALLOCATOR_H

#include <pthread.h>
#include <semaphore.h>
#include <time.h>

/* ─── Bed, Queue & Paging Sizing ─────────────────────────────────── */
#define MAX_BEDS          20
#define MAX_CARE_UNITS    100   /* total addressable units in the bitmap */
#define PAGE_SIZE         2     /* For paging simulation internal fragmentation */
#define MAX_QUEUE_SIZE    32
#define DISCHARGE_FIFO    "/tmp/discharge_fifo"
#define SHM_KEY           0xB3D0

/* ─── Semaphore Names (For capacities and Producer-Consumer) ─────── */
#define SEM_ICU_NAME      "/hospital_icu_sem"
#define SEM_ISO_NAME      "/hospital_iso_sem"
#define SEM_Q_ITEMS       "/hospital_q_items"
#define SEM_Q_SPACES      "/hospital_q_spaces"

#define ICU_MAX           4
#define ISO_MAX           4

/* ─── Core Structs (Mandated by Rubric) ──────────────────────────── */
typedef struct {
    int    patient_id;
    char   name[64];
    int    age;
    int    severity;
    int    priority;
    int    care_units;      
    time_t arrival_time;
} PatientRecord;

typedef struct {
    int  partition_id;
    int  start_unit;
    int  size;
    int  is_free;
    int  patient_id;
    char bed_type[16];      /* "ICU", "ISOLATION", "GENERAL" */
} BedPartition;

/* ─── Shared Memory Layout ───────────────────────────────────────── */
typedef struct {
    pthread_mutex_t     lock;                    
    pthread_mutexattr_t lock_attr;
    int                 bitmap[MAX_CARE_UNITS];  
    BedPartition        partitions[MAX_BEDS];
    int                 partition_count;
    int                 total_units;
} HospitalShm;

/* ─── Priority Queue Entry ───────────────────────────────────────── */
typedef struct {
    PatientRecord record;
} PQEntry;

#endif /* BED_ALLOCATOR_H */