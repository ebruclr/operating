#include "common/common.h"
#include "buffer.h"

void *producer_func(void *arg) {
    ThreadDesc *td = (ThreadDesc *)arg;
    int counter = 0;

    log_event("[START]  Producer %s started (interval=%d ms, out=%s)",
              td->id, td->interval_ms,
              td->out_buf ? td->out_buf->name : "none");

    while (g_running) {
        usleep(td->interval_ms * 1000);
        if (!g_running) break;

        if (!td->out_buf) continue;

        int value = ++counter;
        td->is_blocked = 1;

        int ret = buffer_insert(td->out_buf, value, td);
        if (ret == 0) {
            td->items_produced++;
            log_event("[PRODUCE] %s produced item %d -> %s (total=%ld)",
                      td->id, value, td->out_buf->name, td->items_produced);
        }
        /* on timeout: silently retry next iteration */
    }

    log_event("[STOP]   Producer %s exiting (produced=%ld, block=%.2f ms)",
              td->id, td->items_produced, td->total_block_time_ms);
    return NULL;
}
