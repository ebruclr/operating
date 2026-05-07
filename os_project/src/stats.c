#include "common/common.h"
#include "stats.h"

void print_stats(double elapsed_ms) {
    printf("\n");
    printf("╔══════════════════════════════════════════════════════════════╗\n");
    printf("║                  PERFORMANCE REPORT                         ║\n");
    printf("╠══════════════════════════════════════════════════════════════╣\n");
    printf("║  Runtime: %.2f ms (%.2f s)\n", elapsed_ms, elapsed_ms / 1000.0);
    printf("╠═ Buffers ═════════════════════════════════════════════════════╣\n");

    for (int i = 0; i < g_cfg.buffer_count; i++) {
        Buffer *b = &g_cfg.buffers[i];
        double thr_in  = b->total_inserted / (elapsed_ms / 1000.0);
        double thr_out = b->total_removed  / (elapsed_ms / 1000.0);
        double avg_w_in  = b->total_inserted > 0
                           ? b->total_wait_insert_ms / b->total_inserted : 0;
        double avg_w_out = b->total_removed  > 0
                           ? b->total_wait_remove_ms / b->total_removed  : 0;

        printf("║  Buffer %-4s  cap=%-4d  inserts=%-6ld  removes=%-6ld\n",
               b->name, b->capacity, b->total_inserted, b->total_removed);
        printf("║    throughput: in=%.1f/s  out=%.1f/s\n", thr_in, thr_out);
        printf("║    avg wait:   insert=%.2f ms  remove=%.2f ms\n",
               avg_w_in, avg_w_out);
    }

    printf("╠═ Threads ═════════════════════════════════════════════════════╣\n");

    long total_produced = 0, total_consumed = 0;
    for (int i = 0; i < g_cfg.thread_count; i++) {
        ThreadDesc *td = &g_cfg.threads[i];
        const char *role = td->role == ROLE_PRODUCER ? "PROD"
                         : td->role == ROLE_CONSUMER ? "CONS" : "PROS";
        printf("║  %s [%s]  produced=%-6ld  consumed=%-6ld  block=%.2f ms\n",
               td->id, role, td->items_produced, td->items_consumed,
               td->total_block_time_ms);
        total_produced += td->items_produced;
        total_consumed += td->items_consumed;
    }

    printf("╠═ Summary ══════════════════════════════════════════════════════╣\n");
    printf("║  Total items produced : %ld\n", total_produced);
    printf("║  Total items consumed : %ld\n", total_consumed);
    printf("║  Deadlocks detected   : %ld\n", g_cfg.deadlock_count);
    printf("╚══════════════════════════════════════════════════════════════╝\n");
}
