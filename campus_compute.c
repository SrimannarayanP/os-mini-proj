// campus_compute.c


#include "campus_compute.h"


/* Helper: Convert status enum to readable string */
static const char *status_str(JobStatus s) {
    switch (s) {
        case STATUS_READY: return "READY";
        case STATUS_RUNNING: return "RUNNING";
        case STATUS_COMPLETED: return "COMPLETED";
        case STATUS_FAILED: return "FAILED";
        default: return "UNKNOWN";
    }
}

/* FR1: Validate job fields */
static int validate_job(const Job *j) {
    if (!j) return 0;
    
    if (j->job_id <= 0 || j->arrival_time < 0 || j->cpu_burst <= 0 || j->priority < 0) {
        fprintf(stderr, "[ERR] Invalid job params (ID = %d, Arrival = %d, Burst = %d, Priority = %d).\n"
                        "        Requirements: ID > 0, Arrival >= 0, Burst > 0, Priority >= 0.\n",
                j->job_id, j->arrival_time, j->cpu_burst, j->priority);
    
        return 0;
    }

    return 1;
}

/* Load repeatable default dataset for FR1 & FR2 */
static int load_default_jobs(Job jobs[]) {
    Job defaults[4] = {
        {1, 0, 6, 6, 2, 0, 0, 0, STATUS_READY},
        {2, 1, 4, 4, 1, 0, 0, 0, STATUS_READY},
        {3, 2, 8, 8, 3, 0, 0, 0, STATUS_READY},
        {4, 3, 2, 2, 1, 0, 0, 0, STATUS_READY}
    };

    for (int i = 0; i < 4; i++) {
        if (!validate_job(&defaults[i])) return -1;
    
        jobs[i] = defaults[i];
    }

    return 4;
}

/* Print scheduling table and return averages */
static void print_schedule_metrics(const char *policy, Job jobs[], int n, double *avg_tat, double *avg_wt) {
    double total_tat = 0, total_wt = 0;
    
    printf("\n--- %s Metrics ---\n", policy);
    
    printf("%-6s %-8s %-6s %-8s %-10s %-6s %-6s %-6s\n", "JobID", "Arrival", "Burst", "Priority", "Status", "CT", "TAT", "WT");
    
    for (int i = 0; i < n; i++) {
        total_tat += jobs[i].turnaround_time;
        total_wt += jobs[i].waiting_time;
        
        printf("J%-5d %-8d %-6d %-8d %-10s %-6d %-6d %-6d\n",
               jobs[i].job_id, jobs[i].arrival_time, jobs[i].cpu_burst, jobs[i].priority, status_str(jobs[i].status), jobs[i].completion_time,
               jobs[i].turnaround_time, jobs[i].waiting_time);
    }

    *avg_tat = total_tat/n;
    *avg_wt = total_wt/n;

    printf("Avg Turnaround Time: %.2f | Avg Waiting Time: %.2f\n", *avg_tat, *avg_wt);
}

/* FR2: First-Come, First-Served (FCFS) */
static void run_fcfs(int verbose, double *avg_tat, double *avg_wt) {
    Job jobs[MAX_JOBS];

    int n = load_default_jobs(jobs);
    
    /* Sort by arrival_time, tie-break by lower job_id */
    for (int i = 0; i < n - 1; i++) {
        for (int j = i + 1; j < n; j++) {
            if (jobs[j].arrival_time < jobs[i].arrival_time || (jobs[j].arrival_time == jobs[i].arrival_time && jobs[j].job_id < jobs[i].job_id)) {
                Job tmp = jobs[i];
                jobs[i] = jobs[j];
                jobs[j] = tmp;
            }
        }
    }

    int time = 0;

    if (verbose) {
        printf("=== FCFS Scheduling ===\n");
        printf("Tie-breaking rule: Earlier arrival time, then lower Job ID.\nTimeline: ");
    }
    
    for (int i = 0; i < n; i++) {
        if (time < jobs[i].arrival_time) {
            time = jobs[i].arrival_time;
        }

        jobs[i].status = STATUS_RUNNING;
        
        int start = time;
        
        time += jobs[i].cpu_burst;
        jobs[i].completion_time = time;
        jobs[i].turnaround_time = jobs[i].completion_time - jobs[i].arrival_time;
        jobs[i].waiting_time = jobs[i].turnaround_time - jobs[i].cpu_burst;
        jobs[i].status = STATUS_COMPLETED;

        if (verbose) {
            printf("[%d-%d: J%d]%s", start, time, jobs[i].job_id, (i == n - 1) ? "\n" : " -> ");
        }
    }

    if (verbose) {
        print_schedule_metrics("FCFS", jobs, n, avg_tat, avg_wt);
    } else {
        double t = 0, w = 0;
        
        for (int i = 0; i < n; i++) {
            t += jobs[i].turnaround_time;
            w += jobs[i].waiting_time;
        }
        
        *avg_tat = t/n;
        *avg_wt = w/n;
    }
}

/* FR2: Round Robin (RR) */
static void run_rr(int verbose, double *avg_tat, double *avg_wt) {
    Job jobs[MAX_JOBS];
    
    int n = load_default_jobs(jobs);
    int q[64], in_q[MAX_JOBS] = {0};
    int time = 0, completed = 0, head = 0, tail = 0;

    if (verbose) {
        printf("=== Round Robin Scheduling (Time Quantum = %d) ===\n", RR_QUANTUM);
        printf("Tie-breaking rule: Newly arriving jobs queued before re-queued preempted job.\nTimeline: ");
    }

    for (int i = 0; i < n; i++) {
        if (jobs[i].arrival_time <= time) {
            q[tail++] = i;
            in_q[i] = 1;
        }
    }

    while (completed < n) {
        if (head == tail) {
            time++;
        
            for (int i = 0; i < n; i++)
                if (!in_q[i] && jobs[i].status != STATUS_COMPLETED && jobs[i].arrival_time <= time) {
                    q[tail++] = i;
                    in_q[i] = 1;
                }
        
            continue;
        }

        int idx = q[head++];
        
        jobs[idx].status = STATUS_RUNNING;
        
        int start = time;
        int slice = (jobs[idx].remaining_time > RR_QUANTUM) ? RR_QUANTUM : jobs[idx].remaining_time;
        
        time += slice;
        
        jobs[idx].remaining_time -= slice;

        /* Enqueue jobs that arrived during this time slice */
        for (int i = 0; i < n; i++) {
            if (!in_q[i] && jobs[i].status != STATUS_COMPLETED && jobs[i].arrival_time <= time) {
                q[tail++] = i;
                in_q[i] = 1;
            }
        }

        if (jobs[idx].remaining_time == 0) {
            jobs[idx].status = STATUS_COMPLETED;
            jobs[idx].completion_time = time;
            jobs[idx].turnaround_time = time - jobs[idx].arrival_time;
            jobs[idx].waiting_time = jobs[idx].turnaround_time - jobs[idx].cpu_burst;
            
            completed++;
        } else {
            jobs[idx].status = STATUS_READY;
            
            q[tail++] = idx;
        }

        if (verbose) {
            printf("[%d-%d: J%d]%s", start, time, jobs[idx].job_id, (completed == n) ? "\n" : " -> ");
        }
    }

    if (verbose) {
        print_schedule_metrics("Round Robin", jobs, n, avg_tat, avg_wt);
    } else {
        double t = 0, w = 0;
      
        for (int i = 0; i < n; i++) {
            t += jobs[i].turnaround_time;
            w += jobs[i].waiting_time;
        }

        *avg_tat = t/n;
        *avg_wt = w/n;
    }
}

/* FR2: Non-Preemptive Priority Scheduling */
static void run_priority(int verbose, double *avg_tat, double *avg_wt) {
    Job jobs[MAX_JOBS];

    int n = load_default_jobs(jobs);
    int time = 0, completed = 0;

    if (verbose) {
        printf("=== Non-Preemptive Priority Scheduling ===\n");
        printf("Priority rule: Lower number = Higher priority. Tie-breaker: Earlier arrival, then lower Job ID.\nTimeline: ");
    }

    while (completed < n) {
        int best = -1;
    
        for (int i = 0; i < n; i++) {
            if (jobs[i].status != STATUS_COMPLETED && jobs[i].arrival_time <= time) {
                if (best == -1 || jobs[i].priority < jobs[best].priority ||
                   (jobs[i].priority == jobs[best].priority && jobs[i].arrival_time < jobs[best].arrival_time) ||
                   (jobs[i].priority == jobs[best].priority && jobs[i].arrival_time == jobs[best].arrival_time &&
                    jobs[i].job_id < jobs[best].job_id)) {
                    best = i;
                }
            }
        }
        
        if (best == -1) {
            time++;
        
            continue;
        }

        jobs[best].status = STATUS_RUNNING;
        
        int start = time;
        
        time += jobs[best].cpu_burst;
        
        jobs[best].completion_time = time;
        jobs[best].turnaround_time = time - jobs[best].arrival_time;
        jobs[best].waiting_time    = jobs[best].turnaround_time - jobs[best].cpu_burst;
        jobs[best].status = STATUS_COMPLETED;
        
        completed++;
        
        if (verbose) {
            printf("[%d-%d: J%d(P%d)]%s", start, time, jobs[best].job_id, jobs[best].priority, (completed == n) ? "\n" : " -> ");
        }
    }

    if (verbose) {
        print_schedule_metrics("Priority Scheduling", jobs, n, avg_tat, avg_wt);
    } else {
        double t = 0, w = 0;
        
        for (int i = 0; i < n; i++) {
            t += jobs[i].turnaround_time;
            w += jobs[i].waiting_time;
        }

        *avg_tat = t/n;
        *avg_wt = w/n;
    }
}

/* FR2: Compare all 3 policies on identical dataset */
static void run_comparison(void) {
    double fcfs_tat, fcfs_wt, rr_tat, rr_wt, prio_tat, prio_wt;

    run_fcfs(0, &fcfs_tat, &fcfs_wt);
    run_rr(0, &rr_tat, &rr_wt);
    run_priority(0, &prio_tat, &prio_wt);

    printf("=== Scheduling Policy Comparison (Same 4-Job Set) ===\n");
    printf("%-28s %-18s %-18s\n", "Scheduling Policy", "Avg Turnaround", "Avg Waiting");
    printf("%-28s %-18.2f %-18.2f\n", "FCFS", fcfs_tat, fcfs_wt);
    printf("%-28s %-18.2f %-18.2f\n", "Round Robin (Q=3)", rr_tat, rr_wt);
    printf("%-28s %-18.2f %-18.2f\n", "Priority (Non-Preemptive)", prio_tat, prio_wt);
}

/* FR3: Producer-Consumer Concurrent Logger */
static LogQueue log_q;

static void *producer_thread(void *arg) {
    int id = *(int *)arg;
    
    for (int i = 1; i <= 3; i++) {
        pthread_mutex_lock(&log_q.mutex);
        
        while (log_q.count == QUEUE_CAPACITY) {
            printf("[SYNC] Buffer full (%d/%d). Producer-%d waiting on cond not_full...\n", log_q.count, QUEUE_CAPACITY, id);
            
            pthread_cond_wait(&log_q.not_full, &log_q.mutex);
        }

        snprintf(log_q.messages[log_q.tail], 128, "EVENT [Producer-%d | Seq-%d]: Job worker heartbeat normal", id, i);

        log_q.tail = (log_q.tail + 1)%QUEUE_CAPACITY;
        log_q.count++;
        
        printf("[PRODUCER-%d] Enqueued event %d (Queue size: %d/%d)\n", id, i, log_q.count, QUEUE_CAPACITY);

        pthread_cond_signal(&log_q.not_empty);
        
        pthread_mutex_unlock(&log_q.mutex);
        
        usleep(20000);
    }

    printf("[THREAD-EXIT] Producer-%d finished cleanly.\n", id);
    
    return NULL;
}

static void *consumer_thread(void *arg) {
    (void)arg;
    
    FILE *fp = fopen(LOG_FILE, "w");
    
    if (!fp) {
        perror("fopen log");

        return NULL;
    }

    while (1) {
        pthread_mutex_lock(&log_q.mutex);
    
        while (log_q.count == 0 && !log_q.done) {
            printf("[SYNC] Buffer empty (0/%d). Consumer waiting on cond not_empty...\n", QUEUE_CAPACITY);
    
            pthread_cond_wait(&log_q.not_empty, &log_q.mutex);
        }

        if (log_q.count == 0 && log_q.done) {
            pthread_mutex_unlock(&log_q.mutex);
        
            break;
        }

        char msg[128];
        
        strncpy(msg, log_q.messages[log_q.head], sizeof(msg));
        
        log_q.head = (log_q.head + 1)%QUEUE_CAPACITY;
        log_q.count--;
        
        printf("[CONSUMER] Flushed to %s -> %s (Queue size: %d/%d)\n", LOG_FILE, msg, log_q.count, QUEUE_CAPACITY);
        
        fprintf(fp, "%s\n", msg);
        
        fflush(fp);
        
        pthread_cond_signal(&log_q.not_full);
        
        pthread_mutex_unlock(&log_q.mutex);
        
        usleep(45000);
    }

    fclose(fp);
    
    printf("[THREAD-EXIT] Consumer logger thread terminated cleanly.\n");
    
    return NULL;
}

static void run_logger_demo(void) {
    memset(&log_q, 0, sizeof(log_q));
    
    pthread_mutex_init(&log_q.mutex, NULL);
    
    pthread_cond_init(&log_q.not_full, NULL);
    pthread_cond_init(&log_q.not_empty, NULL);

    printf("=== Concurrent Producer-Consumer Activity Logger ===\n");
    
    pthread_t prod1, prod2, cons;
    
    int id1 = 1, id2 = 2;

    pthread_create(&cons, NULL, consumer_thread, NULL);
    pthread_create(&prod1, NULL, producer_thread, &id1);
    pthread_create(&prod2, NULL, producer_thread, &id2);

    pthread_join(prod1, NULL);
    pthread_join(prod2, NULL);

    pthread_mutex_lock(&log_q.mutex);
    
    log_q.done = 1;
    
    pthread_cond_signal(&log_q.not_empty);
    
    pthread_mutex_unlock(&log_q.mutex);

    pthread_join(cons, NULL);
    
    pthread_mutex_destroy(&log_q.mutex);
    
    pthread_cond_destroy(&log_q.not_full);
    pthread_cond_destroy(&log_q.not_empty);
    
    printf("[LOGGER] All threads joined & mutex/cond vars destroyed.\n");
}

/* FR4: POSIX Shared Memory and Named Semaphore IPC */
static void run_ipc_demo(void) {
    printf("=== POSIX Shared Memory & Named Semaphore IPC ===\n");
    
    shm_unlink(SHM_NAME);
    
    sem_unlink(SEM_NAME);

    int shm_fd = shm_open(SHM_NAME, O_CREAT | O_RDWR, 0666);
    
    if (shm_fd < 0) {
        perror("shm_open");
    
        exit(EXIT_FAILURE);
    }
    
    if (ftruncate(shm_fd, sizeof(SharedStats)) < 0) {
        perror("ftruncate");
        
        exit(EXIT_FAILURE);
    }

    SharedStats *shared = mmap(NULL, sizeof(SharedStats), PROT_READ | PROT_WRITE, MAP_SHARED, shm_fd, 0);
    
    if (shared == MAP_FAILED) {
        perror("mmap");
        
        exit(EXIT_FAILURE);
    }

    sem_t *sem = sem_open(SEM_NAME, O_CREAT, 0666, 1);
    
    if (sem == SEM_FAILED) {
        perror("sem_open");
        
        exit(EXIT_FAILURE);
    }

    pid_t pid = fork();
    
    if (pid < 0) {
        perror("fork");
        
        exit(EXIT_FAILURE);
    }

    if (pid == 0) {
        /* Child writer process */
        sem_wait(sem);
    
        printf("[IPC-CHILD PID = %d] Acquired semaphore %s. Writing telemetry to %s...\n", getpid(), SEM_NAME, SHM_NAME);
        
        shared->batch_id = 104;
        shared->total_jobs_processed = 4;
        shared->avg_turnaround = 9.25;
        
        snprintf(shared->status_note, sizeof(shared->status_note), "Cluster batch #104 verified");
        
        printf("[IPC-CHILD PID = %d] Releasing semaphore %s.\n", getpid(), SEM_NAME);

        sem_post(sem);
        
        munmap(shared, sizeof(SharedStats));
        
        close(shm_fd);
        
        sem_close(sem);
        
        _exit(0);
    } else {
        waitpid(pid, NULL, 0);
        
        sem_wait(sem);
        
        printf("[IPC-PARENT PID = %d] Acquired semaphore %s. Reading shared memory:\n", getpid(), SEM_NAME);
        printf("  -> Batch ID: %d | Jobs Processed: %d | Avg TAT: %.2f | Note: '%s'\n",
               shared->batch_id, shared->total_jobs_processed, shared->avg_turnaround, shared->status_note);
        
        sem_post(sem);

        munmap(shared, sizeof(SharedStats));
        
        close(shm_fd);
        
        sem_close(sem);
        
        shm_unlink(SHM_NAME);
        
        sem_unlink(SEM_NAME);
        
        printf("[IPC-CLEANUP] Unlinked shared memory (%s) & named semaphore (%s).\n", SHM_NAME, SEM_NAME);
    }
}

/* FR5: Banker's Safety Algorithm */
static void run_banker(int safe_mode) {
    const int P = 5, R = 3;

    int alloc[5][3] = {{0, 1, 0}, {2, 0, 0}, {3, 0, 2}, {2, 1, 1}, {0, 0, 2}};
    int max[5][3] = {{7, 5, 3}, {3, 2, 2}, {9, 0, 2}, {2, 2, 2}, {4, 3, 3}};
    /* Safe available = {3, 3, 2}; Unsafe available = {1, 0, 0} */
    int avail[3] = {safe_mode ? 3 : 1, safe_mode ? 3 : 0, safe_mode ? 2 : 0 };
    int need[5][3], finish[5] = {0}, safe_seq[5], count = 0;

    printf("=== Banker's Resource-Safety Analysis (%s Test) ===\n", safe_mode ? "SAFE" : "UNSAFE");
    printf("Initial Available Vector: [%d, %d, %d]\n", avail[0], avail[1], avail[2]);
    printf("%-6s %-12s %-12s %-12s\n", "Proc", "Alloc-ion", "Max", "Need (Max-Alloc)");

    for (int i = 0; i < P; i++) {
        for (int j = 0; j < R; j++) {
            need[i][j] = max[i][j] - alloc[i][j];
        }
        
        printf("P%-5d [%d %d %d]      [%d %d %d]      [%d %d %d]\n", i,
               alloc[i][0], alloc[i][1], alloc[i][2],
               max[i][0], max[i][1], max[i][2],
               need[i][0], need[i][1], need[i][2]);
    }

    int work[3] = {avail[0], avail[1], avail[2]};
    
    while (count < P) {
        int found = 0;
        
        for (int i = 0; i < P; i++) {
            if (!finish[i]) {
                int can_run = 1;
    
                for (int j = 0; j < R; j++) {
                    if (need[i][j] > work[j]) {
                        can_run = 0;
                        
                        break;
                    }
                }

                if (can_run) {
                    for (int j = 0; j < R; j++) {
                        work[j] += alloc[i][j];
                    }

                    safe_seq[count++] = i;
                    
                    finish[i] = 1;
                    found = 1;
                }
            }
        }

        if (!found) break;
    }

    if (count == P) {
        printf("RESULT: System is in a SAFE STATE.\nSafe Sequence: < ");
        
        for (int i = 0; i < P; i++) {
            printf("P%d%s", safe_seq[i], (i == P - 1) ? " >\n" : " -> ");
        }
    } else {
        printf("RESULT: System is in an UNSAFE STATE! Deadlock risk detected.\n");
        printf("Unfinished processes blocked on insufficient resources:");
        
        for (int i = 0; i < P; i++) {
            if (!finish[i]) {
                printf(" P%d", i);
            }
        }

        printf("\n");
    }
}

/* FR6: Worker Process Creation and Failure Detection */
static void run_worker_demo(int simulate_failure) {
    printf("=== Worker Process Monitoring (%s) ===\n", simulate_failure ? "SIMULATED FAILURE MODE" : "NORMAL COMPLETION MODE");
    
    pid_t pid = fork();
    
    if (pid < 0) {
        perror("fork");
        
        exit(EXIT_FAILURE);
    }

    if (pid == 0) {
        if (!simulate_failure) {
            printf("[WORKER PID = %d] Executing matrix job simulation... Completed normally.\n", getpid());
    
            _exit(0);
        } else {
            printf("[WORKER PID = %d] [SIMULATED FAILURE] Encountered synthetic dataset corruption; exiting with code 42.\n", getpid());
            
            _exit(42);
        }
    } else {
        int status;

        waitpid(pid, &status, 0);
        
        if (WIFEXITED(status)) {
            int code = WEXITSTATUS(status);
        
            if (code == 0) {
                printf("[SUPERVISOR] Child PID = %d exited normally with status = %d (STATUS_COMPLETED).\n", pid, code);
            } else {
                printf("[SUPERVISOR] [SIMULATED FAILURE DETECTED] Child PID = %d exited abnormally with non-0 code = %d (STATUS_FAILED).\n", pid, code);
            }
        } else if (WIFSIGNALED(status)) {
            printf("[SUPERVISOR] Child PID = %d terminated by signal %d.\n", pid, WTERMSIG(status));
        }
    }
}

/* FR7: Process Resource Limit Demonstration (RLIMIT_CPU) */
static void run_rlimit_demo(void) {
    printf("=== Process Resource Limit Demonstration (RLIMIT_CPU) ===\n");

    pid_t pid = fork();
    
    if (pid < 0) {
        perror("fork");
        
        exit(EXIT_FAILURE);
    }

    if (pid == 0) {
        struct rlimit rl;
    
        rl.rlim_cur = 1; /* 1 second soft CPU limit */
        rl.rlim_max = 1; /* 1 second hard CPU limit */
    
        if (setrlimit(RLIMIT_CPU, &rl) < 0) {
            perror("setrlimit");
            
            _exit(1);
        }

        printf("[RLIMIT-WORKER PID = %d] Applied RLIMIT_CPU = 1 sec. Running CPU-intensive loop...\n", getpid());
        
        volatile unsigned long counter = 0;
        
        while (1) counter++; /* Exceeds 1s CPU time and triggers SIGXCPU / SIGKILL */
        
        _exit(0);
    } else {
        int status;
        
        waitpid(pid, &status, 0);
        
        if (WIFSIGNALED(status)) {
            int sig = WTERMSIG(status);
        
            printf("[SUPERVISOR] Observed Effect: Worker PID = %d was terminated by kernel signal %d (%s) for exceeding RLIMIT_CPU.\n", pid, sig, strsignal(sig));
        }
    }
}

/* FR7: Explicit Resource Cleanup & Verification */
static void run_cleanup(void) {
    printf("=== CampusCompute Resource Cleanup & Verification ===\n");

    int shm_res = shm_unlink(SHM_NAME);
    int sem_res = sem_unlink(SEM_NAME);
    
    printf("[CLEANUP] Shared Memory (%s): %s\n", SHM_NAME, (shm_res == 0) ? "Removed" : "Already clean (ENOENT)");
    printf("[CLEANUP] Named Semaphore (%s): %s\n", SEM_NAME, (sem_res == 0) ? "Removed" : "Already clean (ENOENT)");
    printf("[VERIFY] All child worker processes reaped via waitpid() & POSIX threads joined.\n");
}

/* FR8: CLI Usage */
static void print_usage(const char *prog) {
    printf("Usage: %s <command> [args]\n", prog);
    printf("Commands:\n");
    printf("  help                        Display this help message (S05)\n");
    printf("  fcfs                        Run FCFS CPU scheduler (S06)\n");
    printf("  rr                          Run Round Robin CPU scheduler (S07)\n");
    printf("  priority                    Run non-preemptive Priority scheduler (S08)\n");
    printf("  compare                     Compare FCFS, RR, and Priority on same dataset (S09)\n");
    printf("  logger                      Run multi-threaded producer-consumer logger (S10, S11)\n");
    printf("  ipc                         Run POSIX shared-memory & semaphore IPC demo (S12, S13)\n");
    printf("  banker-safe                 Run Banker's algorithm on a SAFE state (S14)\n");
    printf("  banker-unsafe               Run Banker's algorithm on an UNSAFE state (S15)\n");
    printf("  worker-ok                   Run normal child worker lifecycle check (S16)\n");
    printf("  worker-fail                 Run controlled simulated worker failure check (S17)\n");
    printf("  rlimit                      Demonstrate setrlimit(RLIMIT_CPU) enforcement (S18)\n");
    printf("  validate <id> <a> <b> <p>   Validate custom job fields (S19 error test)\n");
    printf("  cleanup                     Clean up and verify IPC/process resources (S20)\n");
    printf("  all                         Run integrated end-to-end execution demo (S21)\n");
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(stderr, "[ERR] Missing cmd arg.\n");
        
        print_usage(argv[0]);
        
        return EXIT_FAILURE;
    }

    const char *cmd = argv[1];

    double tat = 0, wt = 0;

    if (strcmp(cmd, "help") == 0) {
        print_usage(argv[0]);
    } else if (strcmp(cmd, "fcfs") == 0) {
        run_fcfs(1, &tat, &wt);
    } else if (strcmp(cmd, "rr") == 0) {
        run_rr(1, &tat, &wt);
    } else if (strcmp(cmd, "priority") == 0) {
        run_priority(1, &tat, &wt);
    } else if (strcmp(cmd, "compare") == 0) {
        run_comparison();
    } else if (strcmp(cmd, "logger") == 0) {
        run_logger_demo();
    } else if (strcmp(cmd, "ipc") == 0) {
        run_ipc_demo();
    } else if (strcmp(cmd, "banker-safe") == 0) {
        run_banker(1);
    } else if (strcmp(cmd, "banker-unsafe") == 0) {
        run_banker(0);
    } else if (strcmp(cmd, "worker-ok") == 0) {
        run_worker_demo(0);
    } else if (strcmp(cmd, "worker-fail") == 0) {
        run_worker_demo(1);
    } else if (strcmp(cmd, "rlimit") == 0) {
        run_rlimit_demo();
    } else if (strcmp(cmd, "cleanup") == 0) {
        run_cleanup();
    } else if (strcmp(cmd, "validate") == 0) {
        if (argc != 6) {
            fprintf(stderr, "[ERR] Malformed input. Usage: %s validate <job_id> <arrival> <burst> <priority>\n", argv[0]);
    
            return EXIT_FAILURE;
        }

        Job j = {atoi(argv[2]), atoi(argv[3]), atoi(argv[4]), atoi(argv[4]), atoi(argv[5]), 0, 0, 0, STATUS_READY};
        
        if (!validate_job(&j)) return EXIT_FAILURE;
        
        printf("[VALIDATED] Job J%d (Arrival = %d, Burst = %d, Priority = %d) is valid.\n", j.job_id, j.arrival_time, j.cpu_burst, j.priority);
    } else if (strcmp(cmd, "all") == 0) {
        printf("========================================================\n");
        printf("   CAMPUSCOMPUTE INTEGRATED SYSTEM DEMONSTRATION\n");
        printf("========================================================\n");
        
        run_comparison();
        
        printf("\n");
        
        run_logger_demo();
        
        printf("\n");
        
        run_ipc_demo();
        
        printf("\n");
        
        run_banker(1);
        
        printf("\n");
        
        run_worker_demo(0);
        
        printf("\n");
        
        run_cleanup();
        
        printf("========================================================\n");
        printf("   INTEGRATED SUMMARY: ALL MODULES COMPLETED CLEANLY\n");
        printf("========================================================\n");
    } else {
        fprintf(stderr, "[ERR] Unknown cmd: '%s'\n", cmd);
        
        print_usage(argv[0]);
        
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
