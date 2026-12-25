#include "mouse_report_resample.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <math.h>
#include <stdio.h>

static void check_sequence(int hz, int fps, const int *counts, const double *expected, int length)
{
    mouse_report_resample_t state = {0};
    double x, y, period = 1000.0 / fps;
    int i;
    for (i = 0; i < length; ++i) {
        MouseReport_Step(&state, counts[i], 3 * counts[i], -6 * counts[i],
            i * period, period, hz, &x, &y);
        assert(fabs(x - expected[i]) < 0.0001);
        assert(fabs(y + 2 * expected[i]) < 0.0002);
    }
    assert(state.count == 0);
}

int main(void)
{
    mouse_report_resample_t state = {0};
    double x, y, sum_x = 0, sum_y = 0;
    int i;
    const int radio165[] = {10, 2, 6, 6, 6, 0};
    const double expected165[] = {18.181818, 17.818182, 18, 18, 18, 0};
    const int radio500[] = {5, 1, 0, 2, 1, 0, 0};
    const double expected500[] = {6, 6, 6, 6, 3, 0, 0};
    const int bt165[] = {1, 1, 1, 0};
    const double expected_bt165[] = {2.272727, 2.272727, 2.272727, 2.181818};
    const int bt500[] = {1, 0, 0, 0};
    const double expected_bt500[] = {0.75, 0.75, 0.75, 0.75};
    check_sequence(1000, 165, radio165, expected165, 6);
    check_sequence(1000, 500, radio500, expected500, 7);
    check_sequence(125, 165, bt165, expected_bt165, 4);
    check_sequence(125, 500, bt500, expected_bt500, 4);

    /* Expired reports are released promptly, even if the frame budget is small. */
    MouseReport_Step(&state, 8, 8, 0, 0, 1, 1000, &x, &y);
    assert(x == 1);
    MouseReport_Step(&state, 0, 0, 0, 10, 1, 1000, &x, &y);
    assert(x == 7 && state.count == 0);
    /* Unmatched deltas must survive a fallback, including both axes. */
    MouseReport_Step(&state, 8, 8, 0, 0, 1, 1000, &x, &y);
    MouseReport_Step(&state, -1, -3, 5, 1, 1, 1000, &x, &y);
    assert(x == 4 && y == 5 && state.count == 0);
    MouseReport_Step(&state, 0, 3, 1, 2, 1, 1000, &x, &y);
    assert(x == 3 && y == 1 && state.count == 0);
    /* Focus and mode changes cannot leak a previous turn into a new one. */
    MouseReport_Step(&state, 2, 9, -1, 0, 1, 125, &x, &y);
    MouseReport_Reset(&state);
    MouseReport_Step(&state, 0, 0, 0, 1, 1, 125, &x, &y);
    assert(x == 0 && y == 0 && state.count == 0);
    /* Stress the bounded queue at high FPS with reversals and short pauses. */
    for (i = 0; i < 250; ++i) {
        double dx = (i % 7) - 3, dy = (i % 11) - 5;
        MouseReport_Step(&state, 1, dx, dy, i * 0.1, 0.1, 8000, &x, &y);
        sum_x += x - dx;
        sum_y += y - dy;
        assert(state.count <= MOUSE_REPORT_CAPACITY);
    }
    MouseReport_Step(&state, 0, 0, 0, 100, 1, 8000, &x, &y);
    assert(state.count == 0 && fabs(sum_x + x) < 1e-8 && fabs(sum_y + y) < 1e-8);
    puts("Mouse report pacing regression tests passed");
    return 0;
}
