# OS Course Project – Multithreaded Producer-Consumer System

Sakarya University · Software Engineering · 2025-2026 Spring

## Build

```bash
make
```

Requires: `gcc`, `pthread`, POSIX semaphores (Linux / macOS / GitHub Codespace).

## Run

```bash
./sim configs/default.conf
```

Or use the Make shortcuts for each experiment:

| Command      | Experiment               |
|-------------|--------------------------|
| `make exp1` | Low load                 |
| `make exp2` | High load                |
| `make exp3` | Deadlock induction       |
| `make exp4` | Bottleneck               |
| `make exp5` | Circular dependency      |

## Configuration Syntax

```
A[22]      # buffer A with capacity 22
B[12]      # buffer B with capacity 12
t:20       # runtime in seconds

P1>A       # producer P1 writes to buffer A
A>C1       # consumer C1 reads from buffer A
B>C3>A     # prosumer C3 reads B and writes A

P1:2       # P1 interval = 2 ms
C1:2       # C1 interval = 2 ms
```

## Project Structure

```
├── Makefile
├── README.md
├── configs/
│   ├── default.conf
│   ├── exp1_low_load.conf
│   ├── exp2_high_load.conf
│   ├── exp3_deadlock.conf
│   ├── exp4_bottleneck.conf
│   └── exp5_circular.conf
├── src/
│   ├── main.c            # entry point, thread launcher
│   ├── producer.c        # producer thread logic
│   ├── consumer.c        # consumer / prosumer thread logic
│   ├── buffer.c/.h       # bounded buffer (mutex + semaphores)
│   ├── deadlock.c/.h     # deadlock monitor (WFG + practical check)
│   ├── config_parser.c/.h
│   ├── stats.c/.h        # performance report
│   └── common/
│       ├── common.h      # shared types & globals
│       └── utils.c       # logging, helpers
└── docs/
    └── REPORT.pdf
```

## Synchronization Design

- Each `Buffer` uses **one mutex** (critical section for data access) and **two POSIX semaphores** (`empty_slots`, `filled_slots`) for producer/consumer coordination.
- Producers call `sem_timedwait(&empty_slots)` → block if full.
- Consumers call `sem_timedwait(&filled_slots)` → block if empty.
- Timed waits (1 s) allow threads to check `g_running` and exit cleanly.

## Deadlock Detection

Two complementary checks run every 500 ms in a dedicated monitor thread:

1. **Practical deadlock**: All producers of a buffer are blocked (buffer full) AND all consumers of the same buffer are blocked (buffer empty) simultaneously.
2. **Wait-For Graph cycle**: Build a directed graph of "thread waits for thread" edges and run DFS to detect cycles.

Both methods report to stdout with a clear `*** DEADLOCK DETECTED ***` banner.
