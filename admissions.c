/*
 * ============================================================================
 * Project  : Hospital Patient Triage & Bed Allocator
 * File     : admissions.c
 * Group    : PowerPuff Girls
 * Members  : Zainab Iftikhar, Areesha Aziz, Mufaza Urfan
 * Date     : 2026-05-08
 * Purpose  : Central admissions manager. Spawns patient processes,
 * manages IPC, threads, scheduling, and memory allocation.
 * Compile  : gcc -Wall -Wextra -pthread -o bin/admissions src/admissions.c
 * ============================================================================
 */

#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <signal.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/wait.h>
#include <pthread.h>
#include <semaphore.h>
#include <time.h>

#include "bed_allocator.h"

/* ─── Global State & IPC Resources ───────────────────────────────────────── */
static HospitalShm  *g_shm      = NULL;
static int           g_shmid    = -1;
static sem_t        *g_sem_icu  = SEM_FAILED;
static sem_t        *g_sem_iso  = SEM_FAILED;
static sem_t        *g_q_items  = SEM_FAILED;
static sem_t        *g_q_spaces = SEM_FAILED;
static volatile sig_atomic_t g_running = 1;

/* Phase 4.1: Memory Allocation Strategy */
typedef enum { BEST_FIT, FIRST_FIT, WORST_FIT } Strategy;
static Strategy g_strategy = BEST_FIT;

/* Phase 2C: CPU Scheduling Strategy */
typedef enum { PRIORITY_SCHED, FCFS_SCHED } SchedAlgo;
static SchedAlgo g_sched_algo = PRIORITY_SCHED;

/* Priority Queue for Waiting Patients */
static PatientRecord g_queue[MAX_QUEUE_SIZE];
static int           g_q_count = 0;
static pthread_mutex_t g_q_lock = PTHREAD_MUTEX_INITIALIZER;

/* Phase 3: Synchronization */
static pthread_mutex_t g_sched_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t  g_bed_freed  = PTHREAD_COND_INITIALIZER;

/* Discharge Queue (Pipe to Nurses) */
static int g_discharge_queue[MAX_BEDS];
static int g_dq_count = 0;
static pthread_mutex_t g_dq_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t  g_dq_cond = PTHREAD_COND_INITIALIZER;

/* ─── Signal Handlers ────────────────────────────────────────────────────── */
void sigchld_handler(int signum) {
    (void)signum;
    while (waitpid(-1, NULL, WNOHANG) > 0);
}

void sigterm_handler(int signum) {
    (void)signum;
    g_running = 0;
}

/* ─── Logging Helpers ────────────────────────────────────────────────────── */
void log_scheduling(const char* name, int priority, double wait_time) {
    FILE *f = fopen("logs/schedule_log.txt", "a");
    if (f) {
        fprintf(f, "[SCHED] Algo: %s | Patient: %-15s | Priority: %d | Wait Time: %.2f sec\n", 
                (g_sched_algo == FCFS_SCHED) ? "FCFS" : "PRIORITY", name, priority, wait_time);
        fclose(f);
    }
}

void log_memory() {
    int free_u = 0, largest = 0;
    for(int i = 0; i < g_shm->partition_count; i++) {
        if(g_shm->partitions[i].is_free) {
            free_u += g_shm->partitions[i].size;
            if(g_shm->partitions[i].size > largest) largest = g_shm->partitions[i].size;
        }
    }
    
    float frag = (free_u > 0) ? (1.0f - ((float)largest / free_u)) * 100.0f : 0.0f;
    FILE *f = fopen("logs/memory_log.txt", "a");
    if(f) {
        fprintf(f, "[%ld] Free Units: %d | Largest Block: %d | External Frag: %.2f%%\n", 
                time(NULL), free_u, largest, frag);
        fclose(f);
    }
}

/* Phase 4.2 Visual Map Requirement */
void print_ward_map(const char* label) {
    printf("[WARD MAP] %s: ", label);
    for (int i = 0; i < g_shm->partition_count; i++) {
        printf("[%d units: %s] ", g_shm->partitions[i].size, 
               g_shm->partitions[i].is_free ? "FREE" : g_shm->partitions[i].bed_type);
    }
    printf("\n");
}

/* ─── Memory Management (Phase 4) ────────────────────────────────────────── */
void coalesce_free_beds() {
    int merged = 0;
    for (int i = 0; i < g_shm->partition_count - 1; i++) {
        if (g_shm->partitions[i].is_free && g_shm->partitions[i+1].is_free) {
            if (!merged) {
                print_ward_map("Before Coalescing");
                merged = 1;
            }
            g_shm->partitions[i].size += g_shm->partitions[i+1].size;
            for (int j = i + 1; j < g_shm->partition_count - 1; j++) {
                g_shm->partitions[j] = g_shm->partitions[j+1];
            }
            g_shm->partition_count--;
            i--; 
        }
    }
    if (merged) {
        print_ward_map("After Coalescing");
    }
}

int allocate_bed(int units, const char* type, int p_id) {
    int target = -1;
    for (int i = 0; i < g_shm->partition_count; i++) {
        BedPartition *p = &g_shm->partitions[i];
        if (p->is_free && p->size >= units) {
            if (g_strategy == FIRST_FIT) { target = i; break; }
            if (target == -1 || 
               (g_strategy == BEST_FIT && p->size < g_shm->partitions[target].size) ||
               (g_strategy == WORST_FIT && p->size > g_shm->partitions[target].size)) {
                target = i;
            }
        }
    }

    if (target != -1) {
        BedPartition *chosen = &g_shm->partitions[target];
        int leftover = chosen->size - units;
        
        chosen->is_free = 0; 
        chosen->size = units; 
        chosen->patient_id = p_id;
        strncpy(chosen->bed_type, type, 15);
        
        int int_frag = (units % PAGE_SIZE == 0) ? 0 : (PAGE_SIZE - (units % PAGE_SIZE));
        if (int_frag > 0) printf("[PAGING] Patient %d caused %d units of internal fragmentation.\n", p_id, int_frag);

        if (leftover > 0 && g_shm->partition_count < MAX_BEDS) {
            for (int i = g_shm->partition_count; i > target + 1; i--) {
                g_shm->partitions[i] = g_shm->partitions[i-1];
            }
            BedPartition *rem = &g_shm->partitions[target+1];
            rem->start_unit = chosen->start_unit + units; 
            rem->size = leftover; 
            rem->is_free = 1;
            g_shm->partition_count++;
        }
    }
    return target;
}

/* ─── Thread 1: Receptionist (Producer) ──────────────────────────────────── */
void* receptionist_thread(void* arg) {
    const char* pipe_path = (const char*)arg;
    int fd = open(pipe_path, O_RDWR);
    if (fd < 0) return NULL;

    FILE* stream = fdopen(fd, "r");
    char buf[256];

    while (g_running && fgets(buf, sizeof(buf), stream)) {
        PatientRecord rec;
        if (sscanf(buf, "%d|%63[^|]|%d|%d|%d|%d|%ld", 
            &rec.patient_id, rec.name, &rec.age, &rec.severity, 
            &rec.priority, &rec.care_units, &rec.arrival_time) == 7) {
            
            sem_wait(g_q_spaces);
            pthread_mutex_lock(&g_q_lock);
            
            if (g_sched_algo == PRIORITY_SCHED) {
                int i = g_q_count - 1;
                while (i >= 0 && g_queue[i].priority > rec.priority) {
                    g_queue[i+1] = g_queue[i];
                    i--;
                }
                g_queue[i+1] = rec;
            } else {
                g_queue[g_q_count] = rec;
            }
            g_q_count++;
            
            pthread_mutex_unlock(&g_q_lock);
            sem_post(g_q_items);
        }
    }
    fclose(stream);
    return NULL;
}

/* ─── Thread 2: Scheduler (Consumer) ─────────────────────────────────────── */
void* scheduler_thread(void* arg) {
    (void)arg;
    while (g_running) {
        sem_wait(g_q_items);
        
        pthread_mutex_lock(&g_q_lock);
        PatientRecord rec = g_queue[0];
        for (int i = 0; i < g_q_count - 1; i++) g_queue[i] = g_queue[i+1];
        g_q_count--;
        pthread_mutex_unlock(&g_q_lock);
        sem_post(g_q_spaces);

        const char* btype = "GENERAL";
        if (rec.severity >= 8) btype = "ICU";
        else if (rec.severity >= 5) btype = "ISOLATION";

        if (strcmp(btype, "ICU") == 0) sem_wait(g_sem_icu);
        else if (strcmp(btype, "ISOLATION") == 0) sem_wait(g_sem_iso);

        pthread_mutex_lock(&g_sched_lock);
        int p_id = -1;
        while (g_running) {
            pthread_mutex_lock(&g_shm->lock);
            p_id = allocate_bed(rec.care_units, btype, rec.patient_id);
            log_memory();
            pthread_mutex_unlock(&g_shm->lock);

            if (p_id != -1) break; 
            pthread_cond_wait(&g_bed_freed, &g_sched_lock);
        }
        pthread_mutex_unlock(&g_sched_lock);

        double wait_time = difftime(time(NULL), rec.arrival_time);
        log_scheduling(rec.name, rec.priority, wait_time);

        pid_t pid = fork();
        if (pid == 0) {
            char s_id[16], s_sev[16], s_part[16];
            sprintf(s_id, "%d", rec.patient_id);
            sprintf(s_sev, "%d", rec.severity);
            sprintf(s_part, "%d", p_id);
            execl("./bin/patient_simulator", "patient_simulator", 
                  s_id, rec.name, s_sev, btype, s_part, (char *)NULL);
            perror("execv failed");
            exit(1);
        }
    }
    return NULL;
}

/* ─── Thread 3: Nurse Pool (Discharge & Coalesce) ────────────────────────── */
void* nurse_thread(void* arg) {
    (void)arg;
    while (g_running) {
        pthread_mutex_lock(&g_dq_lock);
        while (g_dq_count == 0 && g_running) {
            pthread_cond_wait(&g_dq_cond, &g_dq_lock);
        }
        if (!g_running) { pthread_mutex_unlock(&g_dq_lock); break; }
        
        int discharged_id = g_discharge_queue[0];
        for (int i = 0; i < g_dq_count - 1; i++) g_discharge_queue[i] = g_discharge_queue[i+1];
        g_dq_count--;
        pthread_mutex_unlock(&g_dq_lock);

        pthread_mutex_lock(&g_shm->lock);
        for (int i = 0; i < g_shm->partition_count; i++) {
            if (!g_shm->partitions[i].is_free && g_shm->partitions[i].patient_id == discharged_id) {
                g_shm->partitions[i].is_free = 1;
                
                if (strcmp(g_shm->partitions[i].bed_type, "ICU") == 0) sem_post(g_sem_icu);
                else if (strcmp(g_shm->partitions[i].bed_type, "ISOLATION") == 0) sem_post(g_sem_iso);
                
                coalesce_free_beds();
                log_memory();
                break;
            }
        }
        pthread_mutex_unlock(&g_shm->lock);
        pthread_cond_broadcast(&g_bed_freed);
    }
    return NULL;
}

/* ─── Main Process ───────────────────────────────────────────────────────── */
int main(int argc, char** argv) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <admissions_pipe> [--best|--first|--worst] [--priority|--fcfs]\n", argv[0]);
        return 1;
    }

    for (int i = 2; i < argc; i++) {
        if (strcmp(argv[i], "--first") == 0) g_strategy = FIRST_FIT;
        else if (strcmp(argv[i], "--worst") == 0) g_strategy = WORST_FIT;
        else if (strcmp(argv[i], "--fcfs") == 0) g_sched_algo = FCFS_SCHED;
    }

    struct sigaction sa;
    sa.sa_handler = sigchld_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART | SA_NOCLDSTOP;
    sigaction(SIGCHLD, &sa, NULL);

    signal(SIGTERM, sigterm_handler);
    signal(SIGINT, sigterm_handler);

    g_shmid = shmget(SHM_KEY, sizeof(HospitalShm), IPC_CREAT | 0666);
    g_shm = shmat(g_shmid, NULL, 0);
    
    pthread_mutexattr_init(&g_shm->lock_attr);
    pthread_mutexattr_setpshared(&g_shm->lock_attr, PTHREAD_PROCESS_SHARED);
    pthread_mutex_init(&g_shm->lock, &g_shm->lock_attr);
    
    g_shm->partition_count = 1; 
    g_shm->partitions[0].start_unit = 0;
    g_shm->partitions[0].size = MAX_CARE_UNITS; 
    g_shm->partitions[0].is_free = 1;

    g_sem_icu  = sem_open(SEM_ICU_NAME, O_CREAT, 0666, ICU_MAX);
    g_sem_iso  = sem_open(SEM_ISO_NAME, O_CREAT, 0666, ISO_MAX);
    g_q_items  = sem_open(SEM_Q_ITEMS, O_CREAT, 0666, 0);
    g_q_spaces = sem_open(SEM_Q_SPACES, O_CREAT, 0666, MAX_QUEUE_SIZE);

    printf("[SYSTEM] Admissions Manager Active.\n");
    printf("         Memory Strategy: %s\n", (g_strategy==FIRST_FIT)?"FIRST":(g_strategy==WORST_FIT)?"WORST":"BEST");
    printf("         Scheduling Algo: %s\n", (g_sched_algo==FCFS_SCHED)?"FCFS":"PRIORITY");

    pthread_t thread_rec, thread_sched, thread_nurse[3];
    pthread_create(&thread_rec, NULL, receptionist_thread, argv[1]);
    pthread_create(&thread_sched, NULL, scheduler_thread, NULL);
    for (int i=0; i<3; i++) pthread_create(&thread_nurse[i], NULL, nurse_thread, NULL);

    int fd_disc = open(DISCHARGE_FIFO, O_RDONLY | O_NONBLOCK);
    char buf[64];
    while (g_running) {
        if (fd_disc >= 0) {
            int n = read(fd_disc, buf, sizeof(buf)-1);
            if (n > 0) {
                buf[n] = '\0';
                int p_id;
                if (sscanf(buf, "%d", &p_id) == 1) {
                    pthread_mutex_lock(&g_dq_lock);
                    g_discharge_queue[g_dq_count++] = p_id;
                    pthread_cond_signal(&g_dq_cond);
                    pthread_mutex_unlock(&g_dq_lock);
                }
            }
        }
        usleep(100000); 
    }

    if (fd_disc >= 0) close(fd_disc);
    return 0;
}