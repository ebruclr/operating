#ifndef COMMON_H
#define COMMON_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <semaphore.h>
#include <unistd.h>
#include <time.h>
#include <stdarg.h>
#include <signal.h>
#include <sys/time.h>

/* ─── Limits ─────────────────────────────────────────────── */
#define MAX_BUFFERS      16
#define MAX_THREADS      64
#define MAX_NAME_LEN     32
#define MAX_CONNECTIONS  64

/* ─── Thread roles ───────────────────────────────────────── */
typedef enum { ROLE_PRODUCER, ROLE_CONSUMER, ROLE_PROSUMER } ThreadRole;

/* ─── Bounded buffer ─────────────────────────────────────── */
typedef struct {
    char     name[MAX_NAME_LEN];
    int     *data;
    int      capacity;
    int      head, tail, count;
    pthread_mutex_t mutex;
    sem_t    empty_slots;
    sem_t    filled_slots;

    /* stats */
    long     total_inserted;
    long     total_removed;
    double   total_wait_insert_ms;
    double   total_wait_remove_ms;
} Buffer;

/* ─── Thread descriptor ──────────────────────────────────── */
typedef struct {
    char      id[MAX_NAME_LEN];
    ThreadRole role;
    Buffer   *in_buf;          /* consumed from (NULL for pure producer) */
    Buffer   *out_buf;         /* produced to  (NULL for pure consumer)  */
    int       interval_ms;     /* produce/consume interval               */
    pthread_t thread;
    int       active;

    /* deadlock detection */
    pthread_mutex_t *waiting_for;   /* mutex currently blocked on       */
    int              is_blocked;

    /* stats */
    long   items_produced;
    long   items_consumed;
    double total_block_time_ms;
} ThreadDesc;

/* ─── Global config ──────────────────────────────────────── */
typedef struct {
    Buffer     buffers[MAX_BUFFERS];
    int        buffer_count;

    ThreadDesc threads[MAX_THREADS];
    int        thread_count;

    int        runtime_sec;

    /* deadlock monitoring */
    pthread_t  deadlock_thread;
    int        deadlock_detected;
    long       deadlock_count;
} AppConfig;

extern AppConfig g_cfg;
extern volatile int g_running;
extern struct timeval g_start_time;

/* ─── Helpers ────────────────────────────────────────────── */
double now_ms(void);
void   log_event(const char *fmt, ...);
Buffer *find_buffer(const char *name);
ThreadDesc *find_thread(const char *id);

#endif /* COMMON_H */
