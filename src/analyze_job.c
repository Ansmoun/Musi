/* analyze_job.c - worker de analisis sin raylib */
#include "analyze_job.h"

#include "diag.h"
#include "util.h"

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef struct {
    pthread_t thread;
    bool      running;
    bool      quit;      /* app cerrandose: el worker termina y libera */
    char      song[1024];
    char      cache[1024];
    int       difficulty;
    int       lanes;
    bool      doubles;
    bool      holds;
    bool      from_cache;
    AnalyzeResult res;
    pthread_mutex_t lock;
} AnalyzeJob;

static AnalyzeJob g_job = { .running = false, .quit = false,
                            .lock = PTHREAD_MUTEX_INITIALIZER };

static double now_seconds(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
}

static const char *file_name_only(const char *path)
{
    const char *slash = strrchr(path, '/');
    return slash ? slash + 1 : path;
}

static void result_free(AnalyzeResult *r)
{
    if (r->song) { song_data_free(r->song); r->song = NULL; }
    if (r->chart) { chart_free(r->chart); r->chart = NULL; }
}

/* el worker no llama a ninguna funcion de raylib: solo stdio/pthread,
 * decodificadores propios (dr_mp3/dr_flac/stb/ffmpeg) y analisis puro */
static void *analyze_worker(void *arg)
{
    (void)arg;
    char song[1024], cache[1024];
    int difficulty, lanes;
    bool doubles, holds;

    pthread_mutex_lock(&g_job.lock);
    snprintf(song, sizeof(song), "%s", g_job.song);
    snprintf(cache, sizeof(cache), "%s", g_job.cache);
    difficulty = g_job.difficulty;
    lanes = g_job.lanes;
    doubles = g_job.doubles;
    holds = g_job.holds;
    pthread_mutex_unlock(&g_job.lock);

    AnalyzeResult r;
    memset(&r, 0, sizeof(r));
    double t0 = now_seconds();
    if (cache[0]) {
        r.chart = chart_load(cache);
        if (r.chart)
            diag_step("chart desde cache: %d notas, bpm %.0f",
                      r.chart->count, r.chart->bpm);
    }
    r.song = audio_decode(song, r.err, sizeof(r.err));
    double t1 = now_seconds();
    r.decode_s = t1 - t0;
    if (r.song && !r.chart) {
        float *mono = song_data_mono_float(r.song);
        r.chart = mono ? analysis_generate(mono, r.song->sample_rate,
                                           r.song->frame_count, difficulty, lanes,
                                           doubles, holds)
                       : NULL;
        free(mono);
        if (r.chart && cache[0]) chart_save(r.chart, cache);
    }
    if (!r.song && r.err[0] == 0)
        snprintf(r.err, sizeof(r.err), "No se pudo decodificar la cancion");
    if (r.song && !r.chart)
        snprintf(r.err, sizeof(r.err), "No se detectaron notas en esta cancion");
    r.total_s = now_seconds() - t0;

    pthread_mutex_lock(&g_job.lock);
    if (g_job.quit) {
        result_free(&r);
    } else {
        g_job.res = r;
        g_job.res.done = true;
        diag_step("analyze_job: decode %.2fs, total %.2fs", r.decode_s, r.total_s);
    }
    g_job.running = false;
    pthread_mutex_unlock(&g_job.lock);
    return NULL;
}

bool analyze_job_start(const char *song_path, const char *cache_path,
                       int difficulty, int lanes, bool doubles, bool holds)
{
    pthread_mutex_lock(&g_job.lock);
    if (g_job.running) {
        pthread_mutex_unlock(&g_job.lock);
        return false;
    }
    snprintf(g_job.song, sizeof(g_job.song), "%s", song_path);
    snprintf(g_job.cache, sizeof(g_job.cache), "%s", cache_path ? cache_path : "");
    g_job.difficulty = difficulty;
    g_job.lanes = lanes;
    g_job.doubles = doubles;
    g_job.holds = holds;
    g_job.running = true;
    pthread_mutex_unlock(&g_job.lock);

    if (pthread_create(&g_job.thread, NULL, analyze_worker, NULL) != 0) {
        pthread_mutex_lock(&g_job.lock);
        g_job.running = false;
        pthread_mutex_unlock(&g_job.lock);
        return false;
    }
    diag_step("analyze_job: lanzado para %s", file_name_only(song_path));
    return true;
}

bool analyze_job_poll(AnalyzeResult *out)
{
    pthread_mutex_lock(&g_job.lock);
    bool ready = !g_job.running && g_job.res.done;
    if (ready) {
        *out = g_job.res;
        memset(&g_job.res, 0, sizeof(g_job.res));
    }
    pthread_mutex_unlock(&g_job.lock);
    return ready;
}

void analyze_job_shutdown(void)
{
    pthread_mutex_lock(&g_job.lock);
    g_job.quit = true;
    bool was_running = g_job.running;
    pthread_mutex_unlock(&g_job.lock);

    if (was_running) pthread_join(g_job.thread, NULL);

    pthread_mutex_lock(&g_job.lock);
    result_free(&g_job.res);
    memset(&g_job.res, 0, sizeof(g_job.res));
    g_job.quit = false;
    pthread_mutex_unlock(&g_job.lock);
}
