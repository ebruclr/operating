#include "common/common.h"
#include "buffer.h"

void *consumer_func(void *arg) {
    ThreadDesc *td = (ThreadDesc *)arg;
    int produced_counter = 0;

    log_event("[START]  Consumer %s started (interval=%d ms, in=%s, out=%s)",
              td->id, td->interval_ms,
              td->in_buf  ? td->in_buf->name  : "none",
              td->out_buf ? td->out_buf->name : "none");

    while (g_running) {
        if (!td->in_buf) { usleep(50000); continue; }

        int value;
        td->is_blocked = 1;

        int ret = buffer_remove(td->in_buf, &value, td);
        if (ret != 0) continue;          /* timed-out; loop and check g_running */

        td->items_consumed++;
        log_event("[CONSUME] %s consumed item %d from %s (total=%ld)",
                  td->id, value, td->in_buf->name, td->items_consumed);

        /* simulate processing */
        usleep(td->interval_ms * 1000);
        if (!g_running) break;

        /* prosumer: forward to output buffer */
        if (td->out_buf) {
            int new_val = ++produced_counter;
            td->is_blocked = 1;
            ret = buffer_insert(td->out_buf, new_val, td);
            if (ret == 0) {
                td->items_produced++;
                log_event("[PRODUCE] Prosumer %s produced item %d -> %s (total=%ld)",
                          td->id, new_val, td->out_buf->name, td->items_produced);
            }
        }
    }

    log_event("[STOP]   Consumer %s exiting (consumed=%ld, produced=%ld, block=%.2f ms)",
              td->id, td->items_consumed, td->items_produced, td->total_block_time_ms);
    return NULL;
}
