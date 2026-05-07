#include "common/common.h"
#include "buffer.h"
#include "config_parser.h"
#include <ctype.h>

/* ── helpers ──────────────────────────────────────────────── */
static char *trim(char *s) {
    while (isspace((unsigned char)*s)) s++;
    char *e = s + strlen(s) - 1;
    while (e > s && isspace((unsigned char)*e)) *e-- = '\0';
    return s;
}

static int is_comment(const char *line) {
    const char *p = line;
    while (isspace((unsigned char)*p)) p++;
    return *p == '#' || *p == '/' || *p == '\0';
}

/* ── ensure buffer exists (create if needed) ──────────────── */
static Buffer *ensure_buffer(const char *name) {
    Buffer *b = find_buffer(name);
    if (b) return b;
    if (g_cfg.buffer_count >= MAX_BUFFERS) {
        fprintf(stderr, "ERROR: too many buffers\n"); exit(1);
    }
    b = &g_cfg.buffers[g_cfg.buffer_count++];
    buffer_init(b, name, 8);   /* default size; overridden by A[N] syntax */
    return b;
}

/* ── ensure thread exists ─────────────────────────────────── */
static ThreadDesc *ensure_thread(const char *id) {
    ThreadDesc *td = find_thread(id);
    if (td) return td;
    if (g_cfg.thread_count >= MAX_THREADS) {
        fprintf(stderr, "ERROR: too many threads\n"); exit(1);
    }
    td = &g_cfg.threads[g_cfg.thread_count++];
    memset(td, 0, sizeof(*td));
    strncpy(td->id, id, MAX_NAME_LEN - 1);
    td->interval_ms = 10;
    td->role        = ROLE_PRODUCER;
    td->active      = 1;
    return td;
}

/*
 * Parse one config line.
 *
 * Supported syntax:
 *   A[22]          → buffer A with capacity 22
 *   t:20           → runtime seconds
 *   P1>A           → P1 is a producer into buffer A
 *   A>C1           → C1 is a consumer of buffer A
 *   B>C3>A         → C3 is a prosumer (consumes B, produces A)
 *   P1:2           → P1's interval is 2 ms
 *   // ...         → comment
 */
static void parse_line(char *line) {
    char *p = trim(line);

    /* strip inline comment */
    char *comment = strstr(p, "//");
    if (comment) *comment = '\0';
    p = trim(p);
    if (!*p) return;

    /* Buffer size:  A[22] */
    {
        char bname[MAX_NAME_LEN];
        int  size;
        if (sscanf(p, "%31[A-Za-z0-9][%d]", bname, &size) == 2) {
            Buffer *b = ensure_buffer(bname);
            /* re-initialise with correct size */
            free(b->data);
            b->data = NULL;
            sem_destroy(&b->empty_slots);
            sem_destroy(&b->filled_slots);
            pthread_mutex_destroy(&b->mutex);
            buffer_init(b, bname, size);
            return;
        }
    }

    /* Runtime:  t:20 */
    {
        int rt;
        if (sscanf(p, "t:%d", &rt) == 1) {
            g_cfg.runtime_sec = rt;
            return;
        }
    }

    /* Interval:  P1:2  or  C1:3 */
    {
        char tid[MAX_NAME_LEN];
        int  ms;
        if (sscanf(p, "%31[A-Za-z0-9]:%d", tid, &ms) == 2 &&
            (tid[0] == 'P' || tid[0] == 'C')) {
            ThreadDesc *td = ensure_thread(tid);
            td->interval_ms = ms;
            return;
        }
    }

    /* Connection:  P1>A  |  A>C1  |  B>C3>A */
    if (strchr(p, '>')) {
        char tokens[4][MAX_NAME_LEN];
        int  n = 0;
        char *copy = strdup(p);
        char *tok  = strtok(copy, ">");
        while (tok && n < 4) {
            strncpy(tokens[n++], trim(tok), MAX_NAME_LEN - 1);
            tok = strtok(NULL, ">");
        }
        free(copy);

        if (n == 2) {
            /* P1>A  → producer P1 writes to buffer A */
            if (tokens[0][0] == 'P') {
                ThreadDesc *td = ensure_thread(tokens[0]);
                td->role    = ROLE_PRODUCER;
                td->out_buf = ensure_buffer(tokens[1]);
            }
            /* A>C1  → consumer C1 reads from buffer A */
            else {
                Buffer     *buf = ensure_buffer(tokens[0]);
                ThreadDesc *td  = ensure_thread(tokens[1]);
                td->role   = ROLE_CONSUMER;
                td->in_buf = buf;
            }
        } else if (n == 3) {
            /* B>C3>A  → prosumer C3 reads B writes A */
            Buffer     *in  = ensure_buffer(tokens[0]);
            ThreadDesc *td  = ensure_thread(tokens[1]);
            Buffer     *out = ensure_buffer(tokens[2]);
            td->role    = ROLE_PROSUMER;
            td->in_buf  = in;
            td->out_buf = out;
        }
        return;
    }
}

int parse_config(const char *filename) {
    FILE *f = fopen(filename, "r");
    if (!f) {
        fprintf(stderr, "ERROR: cannot open config file '%s'\n", filename);
        return -1;
    }

    char line[256];
    while (fgets(line, sizeof(line), f)) {
        line[strcspn(line, "\n")] = '\0';
        if (!is_comment(line))
            parse_line(line);
    }
    fclose(f);
    return 0;
}

void print_config(void) {
    printf("\n=== Configuration ===\n");
    printf("Runtime: %d seconds\n", g_cfg.runtime_sec);

    printf("\nBuffers (%d):\n", g_cfg.buffer_count);
    for (int i = 0; i < g_cfg.buffer_count; i++)
        printf("  %s[%d]\n", g_cfg.buffers[i].name, g_cfg.buffers[i].capacity);

    printf("\nThreads (%d):\n", g_cfg.thread_count);
    for (int i = 0; i < g_cfg.thread_count; i++) {
        ThreadDesc *td = &g_cfg.threads[i];
        const char *role = td->role == ROLE_PRODUCER ? "PRODUCER"
                         : td->role == ROLE_CONSUMER ? "CONSUMER" : "PROSUMER";
        printf("  %s  role=%-8s  interval=%dms  in=%-4s  out=%-4s\n",
               td->id, role, td->interval_ms,
               td->in_buf  ? td->in_buf->name  : "-",
               td->out_buf ? td->out_buf->name : "-");
    }
    printf("====================\n\n");
}
