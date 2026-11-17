# CampusCompute: Intelligent Job Scheduling and Resource Management
**Course:** Operating Systems (UE25CS242A) — Level 3 Mini-Project

## 1. Project Overview
CampusCompute is a POSIX-compliant command-line prototype written in C for Linux/Ubuntu (and WSL Ubuntu). It simulates a shared university computing cluster that manages competing CPU-intensive jobs, concurrent activity logging, inter-process telemetry exchange, deadlock avoidance, worker fault isolation, and kernel-enforced resource limits.

---

## 2. Project File Structure & Architecture

```text
os-mini-proj/
├── campus_compute.h    # Data structures, constants, POSIX headers, and IPC definitions
├── campus_compute.c    # Core implementation of FR1–FR8 and CLI command dispatcher
├── Makefile            # Build rules, compiler flags (-Wall -Wextra -pthread -lrt), and clean target
└── README.md           # Setup guide, architectural breakdown, and execution manual
```

### What Each File Does

* **`campus_compute.h`**:
  * Defines POSIX feature test macros (`_DEFAULT_SOURCE`, `_POSIX_C_SOURCE 200809L`) and includes required Linux system headers (`<pthread.h>`, `<semaphore.h>`, `<sys/mman.h>`, `<sys/wait.h>`, `<sys/resource.h>`).
  * **`Job` struct & `JobStatus` enum (FR1)**: Tracks `job_id`, `arrival_time`, `cpu_burst`, `remaining_time`, `priority`, `completion_time`, `turnaround_time`, `waiting_time`, and execution lifecycle state (`READY`, `RUNNING`, `COMPLETED`, `FAILED`).
  * **`LogQueue` struct (FR3)**: Bounded circular buffer (`QUEUE_CAPACITY = 4`) synchronized with a `pthread_mutex_t` lock and two condition variables (`not_full`, `not_empty`).
  * **`SharedStats` struct (FR4)**: Payload structure mapped into POSIX shared memory (`/cc_shm_v1`) protected by a POSIX named semaphore (`/cc_sem_v1`).

* **`campus_compute.c`**:
  * **Job Validation & Lifecycle (`validate_job`, `load_default_jobs` — FR1)**: Validates all job parameters (`ID > 0`, `Arrival >= 0`, `Burst > 0`, `Priority >= 0`) and initializes repeatable test jobs.
  * **CPU Scheduling Engine (`run_fcfs`, `run_rr`, `run_priority`, `run_comparison` — FR2)**: Implements First-Come First-Served (FCFS), Round Robin ($Q = 3$), and Non-Preemptive Priority Scheduling. Outputs execution timelines, tie-breaking rules, per-job metrics (`CT`, `TAT`, `WT`), and cross-policy averages.
  * **Concurrent Activity Logger (`producer_thread`, `consumer_thread`, `run_logger_demo` — FR3)**: Spawns two producer threads and one consumer thread. Producers enqueue job heartbeat events; the consumer flushes them to `campus_compute.log` and exits cleanly once `done` is signaled.
  * **Shared-Memory IPC (`run_ipc_demo` — FR4)**: Creates a POSIX shared memory object via `shm_open` and `mmap`, coordinates parent/child access using `sem_open`/`sem_wait`/`sem_post`, and unlinks both IPC objects upon completion.
  * **Banker's Safety Algorithm (`run_banker` — FR5)**: Computes `Need = Maximum - Allocation` across 5 processes and 3 resource types. Evaluates both a safe state (producing a valid safe sequence) and an unsafe state (identifying deadlock risk and blocked processes).
  * **Worker Supervision (`run_worker_demo` — FR6)**: Uses `fork()` and `waitpid()` (`WIFEXITED`, `WEXITSTATUS`, `WIFSIGNALED`) to distinguish normal worker completion (`exit(0)`) from a controlled simulated failure (`exit(42)`).
  * **Resource Limits & Cleanup (`run_rlimit_demo`, `run_cleanup` — FR7)**: Applies a 1-second hard/soft CPU limit via `setrlimit(RLIMIT_CPU)` in a child process to demonstrate kernel termination (`SIGKILL`/`SIGXCPU`), and verifies removal of all created IPC objects.
  * **CLI Dispatcher (`main`, `print_usage` — FR8)**: Parses command-line arguments to allow independent testing of every subsystem and reports helpful usage messages on invalid commands or malformed inputs.

* **`Makefile`**:
  * Automates compilation with strict warnings (`-Wall -Wextra -O2`) and links POSIX threads and real-time extensions (`-pthread -lrt`).
  * Provides `make` (build executable) and `make clean` (remove binary and log files).

---

## 3. Prerequisites & Environment Setup (WSL / Ubuntu)

### Step 1: Open in WSL Ubuntu
If using Windows with VS Code:
1. Open the WSL Ubuntu terminal or press `Ctrl + Shift + P` in VS Code and select **WSL: Reopen Folder in WSL**.
2. Ensure files use Unix line endings (`LF`). If transferring files from Windows, run:
   ```bash
   sed -i 's/\r$//' Makefile campus_compute.c campus_compute.h
   ```

### Step 2: Install Build Tools
Ensure `gcc`, `make`, and `zip` are installed in Ubuntu:
```bash
sudo apt update
sudo apt install -y build-essential zip unzip
```

### Step 3: Configure Terminal Prompt with SRN (Mandatory for Screenshots)
Every terminal screenshot must display your full SRN in the shell prompt. Run this in your terminal before starting:
```bash
export SRN='YOUR_FULL_SRN'
export PS1='[$SRN] \w\$ '
```
*(Replace `YOUR_FULL_SRN` with your actual SRN, e.g., `PES1UG25CSXXX`.)*

---

## 4. Build Instructions

Compile the project cleanly from source:
```bash
make clean && make
```

---

## 5. CLI Usage & Independently Testable Commands

Run `./campus_compute <command> [args]`:

| Command | Requirement | Description |
| :--- | :--- | :--- |
| `./campus_compute help` | FR8 | Displays CLI usage and available commands |
| `./campus_compute fcfs` | FR1, FR2 | Runs First-Come, First-Served scheduling and prints timeline & metrics |
| `./campus_compute rr` | FR1, FR2 | Runs Round Robin scheduling ($Q = 3$) and prints timeline & metrics |
| `./campus_compute priority` | FR1, FR2 | Runs non-preemptive Priority scheduling and prints timeline & metrics |
| `./campus_compute compare` | FR2 | Compares average TAT and WT across FCFS, RR, and Priority on the same dataset |
| `./campus_compute logger` | FR3 | Runs the multi-threaded producer-consumer bounded queue logger (`campus_compute.log`) |
| `./campus_compute ipc` | FR4 | Demonstrates inter-process communication using POSIX shared memory and named semaphores |
| `./campus_compute banker-safe` | FR5 | Evaluates a safe resource state using Banker's algorithm and outputs the safe sequence |
| `./campus_compute banker-unsafe` | FR5 | Evaluates an unsafe resource state and identifies blocked processes |
| `./campus_compute worker-ok` | FR6 | Forks a child worker that completes normally (`exit(0)`) and collects status via `waitpid()` |
| `./campus_compute worker-fail` | FR6 | Forks a child worker that triggers a controlled failure (`exit(42)`) detected by supervisor |
| `./campus_compute rlimit` | FR7 | Applies `setrlimit(RLIMIT_CPU)` (1s) to a child worker and reports kernel signal termination |
| `./campus_compute validate <id> <a> <b> <p>` | FR1, FR8 | Validates custom job inputs (`job_id`, `arrival`, `burst`, `priority`) |
| `./campus_compute cleanup` | FR7 | Unlinks POSIX shared memory and named semaphores and verifies process/thread cleanup |
| `./campus_compute all` | FR1–FR8 | Runs the integrated end-to-end execution demo across all modules |

---

## 6. Step-by-Step Screenshot Checklist (`S01`–`S24`)

Run these commands in order to capture all required evidence:

```bash
# S01 – Environment and SRN prompt
export SRN='YOUR_FULL_SRN'; export PS1='[$SRN] \w\$ '
uname -a && pwd

# S02 – Compiler and build tools
gcc --version | head -n 1 && make --version | head -n 2

# S03 – Project files
ls -la

# S04 – Clean build
make clean && make

# S05 – CLI help/usage
./campus_compute help

# S06 – FCFS scheduling
./campus_compute fcfs

# S07 – Round Robin scheduling
./campus_compute rr

# S08 – Priority scheduling
./campus_compute priority

# S09 – Scheduling comparison
./campus_compute compare

# S10 – Producer-consumer logger
./campus_compute logger

# S11 – Thread synchronization and termination
./campus_compute logger | grep -E "SYNC|THREAD-EXIT|LOGGER"

# S12 – Shared-memory IPC
./campus_compute ipc

# S13 – Semaphore coordination and cleanup
./campus_compute ipc | grep -E "semaphore|CLEANUP"

# S14 – Banker's safe state
./campus_compute banker-safe

# S15 – Banker's unsafe state
./campus_compute banker-unsafe

# S16 – Normal worker process
./campus_compute worker-ok

# S17 – Simulated worker failure
./campus_compute worker-fail

# S18 – Resource-limit demonstration
./campus_compute rlimit

# S19 – Invalid input/command
./campus_compute invalid-cmd; ./campus_compute validate -1 0 -5 1

# S20 – Cleanup verification
./campus_compute cleanup && ls -l /dev/shm

# S21 – Integrated execution
./campus_compute all

# S22 – Generated logs
ls -lh campus_compute.log && cat campus_compute.log

# S23 – Final source and build files
ls -la campus_compute.c campus_compute.h Makefile README.md campus_compute

# S24 – Submission ZIP
zip -r ${SRN}.zip campus_compute.c campus_compute.h Makefile README.md && unzip -l ${SRN}.zip && unzip -t${SRN}.zip
```

---

## 7. Cleanup Instructions
To remove all generated binaries, log files, and any lingering POSIX shared memory or semaphore objects:
```bash
./campus_compute cleanup && make clean
```
