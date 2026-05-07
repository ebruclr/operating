#include "common.h"

AppConfig       g_cfg;
volatile int    g_running = 1;
struct timeval  g_start_time;

static pthread_mutex_t log_mutex = PTHREAD_MUTEX_INITIALIZER;

/* milliseconds since program start */
double now_ms(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    double elapsed = (tv.tv_sec  - g_start_time.tv_sec ) * 1000.0
                   + (tv.tv_usec - g_start_time.tv_usec) / 1000.0;
    return elapsed;
}

void log_event(const char *fmt, ...) {
    pthread_mutex_lock(&log_mutex);
    va_list ap;
    printf("[%8.2f ms] ", now_ms());
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    printf("\n");
    fflush(stdout);
    pthread_mutex_unlock(&log_mutex);
}

Buffer *find_buffer(const char *name) {
    for (int i = 0; i < g_cfg.buffer_count; i++)
        if (strcmp(g_cfg.buffers[i].name, name) == 0)
            return &g_cfg.buffers[i];
    return NULL;
}

ThreadDesc *find_thread(const char *id) {
    for (int i = 0; i < g_cfg.thread_count; i++)
        if (strcmp(g_cfg.threads[i].id, id) == 0)
            return &g_cfg.threads[i];
    return NULL;
}
