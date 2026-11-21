// campus_compute.h


#ifndef CAMPUS_COMPUTE_H

#define CAMPUS_COMPUTE_H
#define _DEFAULT_SOURCE
#define _POSIX_C_SOURCE 200809L


#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <signal.h>
#include <pthread.h>
#include <semaphore.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <sys/resource.h>


#define MAX_JOBS 10
#define QUEUE_CAPACITY 4
#define LOG_FILE "campus_compute.log"
#define SHM_NAME "/cc_shm_v1"
#define SEM_NAME "/cc_sem_v1"
#define RR_QUANTUM 3


typedef enum {
    STATUS_READY = 0,
    STATUS_RUNNING,
    STATUS_COMPLETED,
    STATUS_FAILED
} JobStatus;

/* FR1: Job representation and process lifecycle */
typedef struct {
    /* Lower integer value = higher priority */
    int job_id, arrival_time, cpu_burst, remaining_time, priority, completion_time, turnaround_time, waiting_time;
    JobStatus status;
} Job;

/* FR3: Bounded producer-consumer queue */
typedef struct {
    char messages[QUEUE_CAPACITY][128];
    int count, done, head, tail;
    pthread_mutex_t mutex;
    pthread_cond_t not_empty, not_full;
} LogQueue;

/* FR4: Shared memory payload */
typedef struct {
    int batch_id, total_jobs_processed;
    double avg_turnaround;
    char status_note[64];
} SharedStats;


#endif /* CAMPUS_COMPUTE_H */
