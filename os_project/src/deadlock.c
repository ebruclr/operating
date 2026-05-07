#include "common/common.h"
#include "deadlock.h"

/*
 * Deadlock Detection – Wait-For Graph (WFG) approach
 * ---------------------------------------------------
 * Every ThreadDesc tracks which Buffer it is currently blocked on
 * (td->is_blocked == 1) and which mutex it is waiting for.
 *
 * We build a directed "thread → buffer" and "buffer → thread" graph
 * each monitoring cycle, then run DFS to find cycles.
 *
 * Because a bounded buffer uses semaphores, we detect the practical
 * deadlock condition:  all threads that WANT to insert are blocked
 * because the buffer is full, AND all threads that WANT to remove are
 * blocked because the buffer is empty – i.e. the system can no longer
 * make progress.
 *
 * Additionally we look for the classic circular-wait:
 *   Thread A waits for Buffer X to have space (full)
 *   Thread B waits for Buffer X to have items  (empty)
 *   Thread B also produces into Buffer Y which Thread A consumes…
 *   forming a cycle.
 */

#define CHECK_INTERVAL_MS 500   /* check every 500 ms */

/* simple cycle detection in blocked-thread graph */
static int visited[MAX_THREADS];
static int in_stack[MAX_THREADS];
/* adjacency: blocked_on[i] = index of thread that holds what thread i needs,
   or -1 if none */
static int blocked_on[MAX_THREADS];

static int dfs(int node, int n) {
    visited[node]  = 1;
    in_stack[node] = 1;
    int next = blocked_on[node];
    if (next >= 0 && next < n) {
        if (!visited[next]) {
            if (dfs(next, n)) return 1;
        } else if (in_stack[next]) {
            return 1; /* cycle found */
        }
    }
    in_stack[node] = 0;
    return 0;
}

static void report_deadlock(void) {
    g_cfg.deadlock_count++;
    g_cfg.deadlock_detected = 1;
    log_event("╔══════════════════════════════════════════╗");
    log_event("║         *** DEADLOCK DETECTED ***        ║");
    log_event("╠══════════════════════════════════════════╣");
    log_event("║  Deadlock #%ld detected at %.2f ms",
              g_cfg.deadlock_count, now_ms());

    /* List blocked threads */
    for (int i = 0; i < g_cfg.thread_count; i++) {
        ThreadDesc *td = &g_cfg.threads[i];
        if (td->is_blocked) {
            const char *buf_name = "unknown";
            if (td->in_buf  && td->role != ROLE_PRODUCER) buf_name = td->in_buf->name;
            if (td->out_buf && td->role != ROLE_CONSUMER) buf_name = td->out_buf->name;
            log_event("║  Thread %s BLOCKED waiting on buffer %s", td->id, buf_name);
        }
    }
    log_event("╚══════════════════════════════════════════╝");
}

/*
 * Check practical deadlock:
 * A buffer is "lively stuck" when every thread that produces into it is
 * blocked (buffer full) AND every thread that consumes from it is blocked
 * (buffer empty).  That means nobody can make progress on that buffer.
 */
static int check_practical_deadlock(void) {
    for (int bi = 0; bi < g_cfg.buffer_count; bi++) {
        Buffer *buf = &g_cfg.buffers[bi];

        int producer_blocked = 0, consumer_blocked = 0;
        int producer_count   = 0, consumer_count   = 0;

        for (int ti = 0; ti < g_cfg.thread_count; ti++) {
            ThreadDesc *td = &g_cfg.threads[ti];

            /* counts threads that interact with this buffer */
            if (td->out_buf == buf) {
                producer_count++;
                if (td->is_blocked) producer_blocked++;
            }
            if (td->in_buf == buf) {
                consumer_count++;
                if (td->is_blocked) consumer_blocked++;
            }
        }

        /* Deadlock: all producers blocked on full buffer AND
                     all consumers blocked on empty buffer */
        if (producer_count > 0 && consumer_count > 0 &&
            producer_blocked == producer_count &&
            consumer_blocked == consumer_count) {
            return 1;
        }
    }
    return 0;
}

/*
 * Build a wait-for graph among threads and detect cycles.
 * Thread A → Thread B  means A is waiting for a resource
 *   that B currently "holds" (i.e., B last inserted into the buffer A wants).
 *
 * For simplicity we model:
 *   If thread A waits to INSERT into buffer X (X is full),
 *   then A waits for any consumer of X to run.
 *   We create edge A → first_consumer_of_X.
 *
 *   If thread A waits to REMOVE from buffer X (X is empty),
 *   then A waits for any producer of X to run.
 *   We create edge A → first_producer_of_X.
 */
static int check_wfg_cycle(void) {
    int n = g_cfg.thread_count;

    memset(blocked_on, -1, sizeof(blocked_on));
    memset(visited,    0,  sizeof(visited));
    memset(in_stack,   0,  sizeof(in_stack));

    for (int i = 0; i < n; i++) {
        ThreadDesc *td = &g_cfg.threads[i];
        if (!td->is_blocked) continue;

        /* producer blocked → waiting for a consumer to free space */
        if (td->out_buf && buffer_count(td->out_buf) >= td->out_buf->capacity) {
            for (int j = 0; j < n; j++) {
                if (j == i) continue;
                if (g_cfg.threads[j].in_buf == td->out_buf) {
                    blocked_on[i] = j;
                    break;
                }
            }
        }
        /* consumer blocked → waiting for a producer to add item */
        else if (td->in_buf && buffer_count(td->in_buf) == 0) {
            for (int j = 0; j < n; j++) {
                if (j == i) continue;
                if (g_cfg.threads[j].out_buf == td->in_buf) {
                    blocked_on[i] = j;
                    break;
                }
            }
        }
    }

    for (int i = 0; i < n; i++)
        if (!visited[i] && dfs(i, n))
            return 1;

    return 0;
}

void *deadlock_monitor(void *arg) {
    (void)arg;
    log_event("[DEADLOCK] Monitor started (interval=%d ms)", CHECK_INTERVAL_MS);

    while (g_running) {
        usleep(CHECK_INTERVAL_MS * 1000);
        if (!g_running) break;

        g_cfg.deadlock_detected = 0;

        int found = check_practical_deadlock() || check_wfg_cycle();

        if (found) {
            report_deadlock();
        }
    }

    log_event("[DEADLOCK] Monitor exiting (total deadlocks detected: %ld)",
              g_cfg.deadlock_count);
    return NULL;
}
