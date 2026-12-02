/* analysis.h - automatic chart generation (onset detection + BPM + lanes) */
#ifndef MUSI_ANALYSIS_H
#define MUSI_ANALYSIS_H

#include <stdbool.h>

typedef enum {
    DIFF_EASY = 0,
    DIFF_NORMAL,
    DIFF_HARD,
    DIFF_EXPERT,
    DIFF_COUNT
} Difficulty;

typedef struct {
    float time;      /* seconds from song start */
    int   lane;      /* 0..lanes-1 (3, 4 or 5 lanes) */
    float strength;  /* onset salience 0..1 */
    float duration;  /* >0 = nota sostenida hasta time+duration */
} ChartNote;

typedef struct {
    ChartNote *notes;
    int        count;
    float      bpm;
    float      duration;      /* seconds */
    int        sample_rate;
    float     *pulse;         /* decimated bass-energy envelope (0..1) for visuals */
    int        pulse_count;
    float      pulse_rate;    /* samples per second of the envelope */
} Chart;

Chart *analysis_generate(const float *mono, int sample_rate, long frame_count,
                         Difficulty diff, int lanes, bool doubles, bool holds);
void   chart_free(Chart *c);

/* Cache (so reopening a song is instant). */
bool   chart_save(const Chart *c, const char *path);
Chart *chart_load(const char *path);

const char *difficulty_name(Difficulty d);

#endif
