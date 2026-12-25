#ifndef EZQUAKE_MOUSE_REPORT_RESAMPLE_H
#define EZQUAKE_MOUSE_REPORT_RESAMPLE_H
#include <string.h>

#define MOUSE_REPORT_CAPACITY 32

typedef struct {
    double reports, dx, dy, time_ms;
} mouse_report_batch_t;

typedef struct {
    mouse_report_batch_t batches[MOUSE_REPORT_CAPACITY];
    int count;
} mouse_report_resample_t;

static inline void MouseReport_Reset(mouse_report_resample_t *state)
{
    state->count = 0;
}

static inline void MouseReport_Flush(mouse_report_resample_t *state, double *out_x, double *out_y)
{
    for (int i = 0; i < state->count; ++i) {
        *out_x += state->batches[i].dx;
        *out_y += state->batches[i].dy;
    }
    MouseReport_Reset(state);
}

/* Release real motion in report order, with a bounded queue and deadline. */
static inline void MouseReport_Step(mouse_report_resample_t *state,
    int reports, double dx, double dy, double now_ms, double frame_ms, double report_hz,
    double *out_x, double *out_y)
{
    const double limit_ms = report_hz <= 250.0 ? 15.0 : 9.0;
    const double deadline_ms = limit_ms + 1.0;
    double budget = frame_ms * report_hz / 1000.0, queued = 0;
    int consumed = 0;
    *out_x = *out_y = 0;
    if (reports < 0 || (reports == 0 && (dx != 0 || dy != 0)) ||
        frame_ms <= 0 || report_hz <= 0) {
        MouseReport_Flush(state, out_x, out_y);
        *out_x += dx;
        *out_y += dy;
        return;
    }
    if (reports > 0) {
        if (state->count == MOUSE_REPORT_CAPACITY)
            MouseReport_Flush(state, out_x, out_y);
        state->batches[state->count++] = (mouse_report_batch_t){reports, dx, dy, now_ms};
    }
    for (int i = 0; i < state->count; ++i)
        queued += state->batches[i].reports;
    if (budget < queued - report_hz * limit_ms / 1000.0)
        budget = queued - report_hz * limit_ms / 1000.0;
    for (int i = 0; i < state->count; ++i) {
        mouse_report_batch_t *batch = &state->batches[i];
        double take;
        if (now_ms - batch->time_ms >= deadline_ms)
            take = batch->reports;
        else if (budget <= 0)
            break;
        else
            take = budget < batch->reports ? budget : batch->reports;
        if (take >= batch->reports - 1e-9) {
            *out_x += batch->dx;
            *out_y += batch->dy;
            ++consumed;
        } else {
            double ratio = take / batch->reports;
            double x = batch->dx * ratio, y = batch->dy * ratio;
            *out_x += x;
            *out_y += y;
            batch->dx -= x;
            batch->dy -= y;
            batch->reports -= take;
        }
        budget -= take;
    }
    if (consumed > 0) {
        state->count -= consumed;
        memmove(state->batches, state->batches + consumed,
            state->count * sizeof(state->batches[0]));
    }
}
#endif
