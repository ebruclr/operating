#include "common.h"

/* ── Buffer lifecycle ─────────────────────────────────────── */

int buffer_init(Buffer *b, const char *name, int capacity) {
    strncpy(b->name, name, MAX_NAME_LEN - 1);
    b->data = (int *)malloc(sizeof(int) * capacity);
    if (!b->data) return -1;
    b->capacity = capacity;
    b->head = b->tail = b->count = 0;
    b->total_inserted = b->total_removed = 0;
    b->total_wait_insert_ms = b->total_wait_remove_ms = 0.0;

    pthread_mutex_init(&b->mutex, NULL);
    sem_init(&b->empty_slots,  0, capacity);
    sem_init(&b->filled_slots, 0, 0);
    return 0;
}

void buffer_destroy(Buffer *b) {
    free(b->data);
    pthread_mutex_destroy(&b->mutex);
    sem_destroy(&b->empty_slots);
    sem_destroy(&b->filled_slots);
}

/* ── Insert (producer side) ───────────────────────────────── */

int buffer_insert(Buffer *b, int value, ThreadDesc *td) {
    double t0 = now_ms();

    /* wait for a free slot – this is where a producer blocks */
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    ts.tv_sec += 1;                        /* 1-second timed wait */

    if (sem_timedwait(&b->empty_slots, &ts) != 0)
        return -1;                         /* timeout → caller will retry */

    double block_ms = now_ms() - t0;
    if (td) {
        td->total_block_time_ms += block_ms;
        td->is_blocked = 0;
    }

    pthread_mutex_lock(&b->mutex);
    log_event("[LOCK]   Thread %s acquired mutex on buffer %s",
              td ? td->id : "?", b->name);

    b->data[b->tail] = value;
    b->tail = (b->tail + 1) % b->capacity;
    b->count++;
    b->total_inserted++;
    b->total_wait_insert_ms += block_ms;

    log_event("[INSERT] Thread %s -> Buffer %s | value=%d | fill=%d/%d | wait=%.2f ms",
              td ? td->id : "?", b->name, value, b->count, b->capacity, block_ms);

    log_event("[UNLOCK] Thread %s released mutex on buffer %s",
              td ? td->id : "?", b->name);
    pthread_mutex_unlock(&b->mutex);

    sem_post(&b->filled_slots);
    return 0;
}

/* ── Remove (consumer side) ───────────────────────────────── */

int buffer_remove(Buffer *b, int *out_value, ThreadDesc *td) {
    double t0 = now_ms();

    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    ts.tv_sec += 1;

    if (sem_timedwait(&b->filled_slots, &ts) != 0)
        return -1;

    double block_ms = now_ms() - t0;
    if (td) {
        td->total_block_time_ms += block_ms;
        td->is_blocked = 0;
    }

    pthread_mutex_lock(&b->mutex);
    log_event("[LOCK]   Thread %s acquired mutex on buffer %s",
              td ? td->id : "?", b->name);

    *out_value = b->data[b->head];
    b->head = (b->head + 1) % b->capacity;
    b->count--;
    b->total_removed++;
    b->total_wait_remove_ms += block_ms;

    log_event("[REMOVE] Thread %s <- Buffer %s | value=%d | fill=%d/%d | wait=%.2f ms",
              td ? td->id : "?", b->name, *out_value, b->count, b->capacity, block_ms);

    log_event("[UNLOCK] Thread %s released mutex on buffer %s",
              td ? td->id : "?", b->name);
    pthread_mutex_unlock(&b->mutex);

    sem_post(&b->empty_slots);
    return 0;
}

/* ── Snapshot (non-blocking) ──────────────────────────────── */

int buffer_count(Buffer *b) {
    pthread_mutex_lock(&b->mutex);
    int c = b->count;
    pthread_mutex_unlock(&b->mutex);
    return c;
}
