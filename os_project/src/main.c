#include "common/common.h"
#include "buffer.h"
#include "config_parser.h"
#include "deadlock.h"
#include "stats.h"

/* forward declarations from producer.c / consumer.c */
void *producer_func(void *arg);
void *consumer_func(void *arg);

static void signal_handler(int sig) {
    (void)sig;
    g_running = 0;
}

int main(int argc, char *argv[]) {
    const char *config_file = "configs/default.conf";
    if (argc > 1) config_file = argv[1];

    /* zero-init global state */
    memset(&g_cfg, 0, sizeof(g_cfg));
    g_cfg.runtime_sec = 20;   /* default */

    gettimeofday(&g_start_time, NULL);

    /* parse configuration */
    if (parse_config(config_file) != 0) return 1;
    print_config();

    /* install signal handler */
    signal(SIGINT,  signal_handler);
    signal(SIGTERM, signal_handler);

    /* start deadlock monitor */
    pthread_create(&g_cfg.deadlock_thread, NULL, deadlock_monitor, NULL);

    /* launch threads */
    for (int i = 0; i < g_cfg.thread_count; i++) {
        ThreadDesc *td = &g_cfg.threads[i];
        void *(*fn)(void *) = (td->role == ROLE_PRODUCER)
                              ? producer_func : consumer_func;
        if (pthread_create(&td->thread, NULL, fn, td) != 0) {
            fprintf(stderr, "ERROR: failed to create thread %s\n", td->id);
            return 1;
        }
    }

    log_event("[MAIN] All threads started. Running for %d second(s)…",
              g_cfg.runtime_sec);

    /* sleep for runtime then signal stop */
    sleep(g_cfg.runtime_sec);
    g_running = 0;

    log_event("[MAIN] Runtime elapsed – stopping threads…");

    /* join threads */
    for (int i = 0; i < g_cfg.thread_count; i++)
        pthread_join(g_cfg.threads[i].thread, NULL);

    pthread_join(g_cfg.deadlock_thread, NULL);

    /* print performance report */
    double elapsed_ms = now_ms();
    print_stats(elapsed_ms);

    /* cleanup */
    for (int i = 0; i < g_cfg.buffer_count; i++)
        buffer_destroy(&g_cfg.buffers[i]);

    return 0;
}
