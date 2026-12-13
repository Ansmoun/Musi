/* util.c - config, scores, song discovery, paths */
#include "util.h"
#include "diag.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#include <dirent.h>

/* ------------------------------ paths ------------------------------ */

static void mkdir_p(const char *path)
{
    char tmp[1024];
    snprintf(tmp, sizeof(tmp), "%s", path);
    for (char *p = tmp + 1; *p; p++) {
        if (*p == '/') { *p = 0; mkdir(tmp, 0755); *p = '/'; }
    }
    mkdir(tmp, 0755);
}

void util_mkdir_p(const char *path) { mkdir_p(path); }

char *user_config_dir(void)
{
    const char *xdg = getenv("XDG_CONFIG_HOME");
    char base[512];
    if (xdg && *xdg) snprintf(base, sizeof(base), "%s/musi", xdg);
    else {
        const char *home = getenv("HOME");
        if (!home) return NULL;
        snprintf(base, sizeof(base), "%s/.config/musi", home);
    }
    mkdir_p(base);
    return str_dup(base);
}

char *user_cache_dir(void)
{
    const char *xdg = getenv("XDG_CACHE_HOME");
    char base[512];
    if (xdg && *xdg) snprintf(base, sizeof(base), "%s/musi", xdg);
    else {
        const char *home = getenv("HOME");
        if (!home) return NULL;
        snprintf(base, sizeof(base), "%s/.cache/musi", home);
    }
    mkdir_p(base);
    return str_dup(base);
}

char *user_data_dir(void)
{
    const char *xdg = getenv("XDG_DATA_HOME");
    char base[512];
    if (xdg && *xdg) snprintf(base, sizeof(base), "%s/musi", xdg);
    else {
        const char *home = getenv("HOME");
        if (!home) return NULL;
        snprintf(base, sizeof(base), "%s/.local/share/musi", home);
    }
    mkdir_p(base);
    return str_dup(base);
}

char *make_temp_path(const char *prefix)
{
    char *tmp = getenv("TMPDIR");
    static char buf[1024];
    snprintf(buf, sizeof(buf), "%s/%s-%d-%d.tmp", tmp && *tmp ? tmp : "/tmp",
             prefix, (int)getpid(), (int)(fnv1a(prefix) & 0xffff));
    return buf;
}

unsigned long long fnv1a(const char *s)
{
    unsigned long long h = 1469598103934665603ULL;
    for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
        h ^= *p;
        h *= 1099511628211ULL;
    }
    return h;
}

char *str_dup(const char *s)
{
    size_t n = strlen(s) + 1;
    char *d = malloc(n);
    if (d) memcpy(d, s, n);
    return d;
}

/* ------------------------------ config ------------------------------ */

void config_load(Config *c)
{
    memset(c, 0, sizeof(*c));
    c->offset_ms = 0;
    c->scroll_speed = 5;
    c->volume = 0.8f;
    c->difficulty = DIFF_NORMAL;
    c->key_mode = 1;
    c->sfx_volume = 0.8f;
    c->dim = 0.25f;
    c->doubles = 0;
    c->holds = 0;
#if defined(PLATFORM_ANDROID)
    /* por defecto: la carpeta Music del sistema (el permiso de audio se pide
     * al arrancar); si no existe, el almacenamiento externo de la app */
    struct stat ms;
    if (stat("/storage/emulated/0/Music", &ms) == 0 && S_ISDIR(ms.st_mode)) {
        snprintf(c->music_dir, sizeof(c->music_dir), "/storage/emulated/0/Music");
    } else {
        const char *ext = getenv("MUSI_MUSIC_DIR");
        if (ext && *ext) {
            snprintf(c->music_dir, sizeof(c->music_dir), "%s/music", ext);
            mkdir(c->music_dir, 0755);
        } else
            snprintf(c->music_dir, sizeof(c->music_dir), "music");
    }
#else
    snprintf(c->music_dir, sizeof(c->music_dir), "music");
#endif

    char *dir = user_config_dir();
    if (!dir) return;
    char path[1024];
    snprintf(path, sizeof(path), "%s/config.ini", dir);
    FILE *f = fopen(path, "r");
    free(dir);
    if (!f) return;
    char line[1024];
    while (fgets(line, sizeof(line), f)) {
        char key[64] = { 0 }, val[512] = { 0 };
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = 0;
        snprintf(key, sizeof(key), "%.63s", line);
        snprintf(val, sizeof(val), "%s", eq + 1);
        val[strcspn(val, "\r\n")] = 0;
        if (!strcmp(key, "offset_ms"))          c->offset_ms = atoi(val);
        else if (!strcmp(key, "scroll_speed"))  c->scroll_speed = atoi(val);
        else if (!strcmp(key, "volume"))        c->volume = (float)atof(val);
        else if (!strcmp(key, "difficulty"))    c->difficulty = atoi(val);
        else if (!strcmp(key, "key_mode"))      c->key_mode = atoi(val);
        else if (!strcmp(key, "sfx_volume"))    c->sfx_volume = (float)atof(val);
        else if (!strcmp(key, "dim"))           c->dim = (float)atof(val);
        else if (!strcmp(key, "doubles"))       c->doubles = atoi(val);
        else if (!strcmp(key, "holds"))         c->holds = atoi(val);
        else if (!strcmp(key, "theme"))         snprintf(c->theme, sizeof(c->theme), "%s", val);
        else if (!strcmp(key, "music_dir"))     snprintf(c->music_dir, sizeof(c->music_dir), "%s", val);
    }
    fclose(f);
    if (c->scroll_speed < 1) c->scroll_speed = 1;
    if (c->scroll_speed > 10) c->scroll_speed = 10;
    if (c->volume < 0.0f) c->volume = 0.0f;
    if (c->volume > 1.0f) c->volume = 1.0f;
    if (c->difficulty < 0 || c->difficulty >= DIFF_COUNT) c->difficulty = DIFF_NORMAL;
    if (c->key_mode < 0 || c->key_mode > 2) c->key_mode = 1;
    if (c->sfx_volume < 0.0f) c->sfx_volume = 0.0f;
    if (c->sfx_volume > 1.0f) c->sfx_volume = 1.0f;
    if (c->dim < 0.0f) c->dim = 0.0f;
    if (c->dim > 1.0f) c->dim = 1.0f;
    if (c->doubles != 1) c->doubles = 0;
    if (c->holds != 1) c->holds = 0;
}

int key_mode_lanes(int mode)
{
    if (mode == 0) return 3;
    if (mode == 2) return 5;
    return 4;
}

const char *key_mode_name(int mode)
{
    if (mode == 0) return "3 teclas";
    if (mode == 2) return "5 teclas";
    return "4 teclas";
}

const char *key_mode_keys(int mode)
{
    if (mode == 0) return "D F J";
    if (mode == 2) return "D F [ESPACIO] J K";
    return "D F J K";
}

void config_save(const Config *c)
{
    char *dir = user_config_dir();
    if (!dir) return;
    char path[1024];
    snprintf(path, sizeof(path), "%s/config.ini", dir);
    FILE *f = fopen(path, "w");
    if (!f) { free(dir); return; }
    fprintf(f, "offset_ms=%d\n", c->offset_ms);
    fprintf(f, "scroll_speed=%d\n", c->scroll_speed);
    fprintf(f, "volume=%g\n", c->volume);
    fprintf(f, "difficulty=%d\n", (int)c->difficulty);
    fprintf(f, "key_mode=%d\n", c->key_mode);
    fprintf(f, "sfx_volume=%g\n", c->sfx_volume);
    fprintf(f, "dim=%g\n", c->dim);
    fprintf(f, "doubles=%d\n", c->doubles);
    fprintf(f, "holds=%d\n", c->holds);
    fprintf(f, "theme=%s\n", c->theme);
    fprintf(f, "music_dir=%s\n", c->music_dir);
    fclose(f);
    free(dir);
}

/* ------------------------------ scores ------------------------------ */

static BestScore *g_scores = NULL;
static int g_score_count = 0, g_score_cap = 0;
static int g_score_version = 0;   /* cambia en cualquier mutacion (cache del titulo) */

int scores_version(void) { return g_score_version; }

void scores_init(void)
{
    char *dir = user_data_dir();
    if (!dir) return;
    char path[1024];
    snprintf(path, sizeof(path), "%s/scores.db", dir);
    free(dir);
    FILE *f = fopen(path, "r");
    if (!f) return;
    char line[2048];
    int fields = 4; /* formato v1: score|acc|combo|rank */
    while (fgets(line, sizeof(line), f)) {
        char *nl = strchr(line, '\n'); if (nl) *nl = 0;
        if (!strcmp(line, "#v2")) { fields = 5; continue; }
        /* la clave puede contener '|'; se parsean los ultimos campos desde
         * el final; el resto es la clave */
        char *ends[5] = { 0 };
        int nf = 0;
        char *p = NULL;
        while (nf < fields && (p = strrchr(line, '|')) != NULL) {
            ends[nf++] = p;
            *p = 0;
        }
        if (nf < fields) continue;
        const char *key = line;
        int idx = nf;
        /* ends[0] es el campo mas a la derecha */
        const char *f_score = ends[idx - 1] + 1;
        const char *f_acc   = idx >= 2 ? ends[idx - 2] + 1 : "0";
        const char *f_combo = idx >= 3 ? ends[idx - 3] + 1 : "0";
        const char *f_rank  = idx >= 4 ? ends[idx - 4] + 1 : "5";
        const char *f_plays = idx >= 5 ? ends[idx - 5] + 1 : "1";
        if (g_score_count == g_score_cap) {
            g_score_cap = g_score_cap ? g_score_cap * 2 : 64;
            g_scores = realloc(g_scores, sizeof(BestScore) * g_score_cap);
        }
        BestScore *b = &g_scores[g_score_count++];
        snprintf(b->key, sizeof(b->key), "%.*s", (int)(sizeof(b->key) - 1), key);
        b->score = atoi(f_score);
        b->accuracy = (float)atof(f_acc);
        b->max_combo = atoi(f_combo);
        b->rank = atoi(f_rank);
        b->plays = atoi(f_plays);
        if (b->plays < 1) b->plays = 1;
    }
    fclose(f);
}

void scores_shutdown(void)
{
    free(g_scores);
    g_scores = NULL;
    g_score_count = g_score_cap = 0;
}

const BestScore *scores_find(const char *path, Difficulty d, int lanes)
{
    char key[1024];
    snprintf(key, sizeof(key), "%s|%d|%d", path, (int)d, lanes);
    for (int i = 0; i < g_score_count; i++)
        if (!strcmp(g_scores[i].key, key)) return &g_scores[i];
    return NULL;
}

void scores_record(const char *path, Difficulty d, int lanes, int score, float acc,
                   int max_combo, int rank)
{
    BestScore *b = (BestScore *)scores_find(path, d, lanes);
    g_score_version++;
    if (b) {
        b->plays++;
        if (score > b->score) {
            b->score = score;
            b->accuracy = acc;
            b->max_combo = max_combo;
            b->rank = rank;
        }
    } else {
        if (g_score_count == g_score_cap) {
            g_score_cap = g_score_cap ? g_score_cap * 2 : 64;
            g_scores = realloc(g_scores, sizeof(BestScore) * g_score_cap);
        }
        b = &g_scores[g_score_count++];
        snprintf(b->key, sizeof(b->key), "%s|%d|%d", path, (int)d, lanes);
        b->score = score;
        b->accuracy = acc;
        b->max_combo = max_combo;
        b->rank = rank;
        b->plays = 1;
    }
    char *dir = user_data_dir();
    if (!dir) return;
    char fpath[1024];
    snprintf(fpath, sizeof(fpath), "%s/scores.db", dir);
    free(dir);
    FILE *f = fopen(fpath, "w");
    if (!f) {
        diag_step("puntuaciones: NO se pudo escribir %s", fpath);
        return;
    }
    diag_step("puntuaciones: guardadas en %s", fpath);
    fprintf(f, "#v2\n");
    for (int i = 0; i < g_score_count; i++)
        fprintf(f, "%s|%d|%g|%d|%d|%d\n", g_scores[i].key, g_scores[i].score,
                g_scores[i].accuracy, g_scores[i].max_combo, g_scores[i].rank,
                g_scores[i].plays);
    fclose(f);
}

int scores_plays_total(const char *path)
{
    char prefix[1024];
    snprintf(prefix, sizeof(prefix), "%s|", path);
    size_t plen = strlen(prefix);
    int total = 0;
    for (int i = 0; i < g_score_count; i++)
        if (!strncmp(g_scores[i].key, prefix, plen)) total += g_scores[i].plays;
    return total;
}

static int cmp_score_desc(const void *a, const void *b)
{
    const BestScore *x = a, *y = b;
    return y->score - x->score;
}

/* mejores marcas GLOBALES, una sola entrada por cancion: jugar con otra
 * dificultad o modo de teclas no multiplica la canción en el panel; se muestra
 * la mejor marca de cualquiera de sus variantes */
int scores_top(BestScore *out, int cap)
{
    if (!out || cap <= 0 || g_score_count == 0) return 0;
    BestScore *tmp = malloc(sizeof(BestScore) * (size_t)g_score_count);
    if (!tmp) return 0;
    memcpy(tmp, g_scores, sizeof(BestScore) * (size_t)g_score_count);
    qsort(tmp, (size_t)g_score_count, sizeof(BestScore), cmp_score_desc);
    int n = 0;
    for (int i = 0; i < g_score_count && n < cap; i++) {
        const char *bar = strchr(tmp[i].key, '|');
        size_t plen = bar ? (size_t)(bar - tmp[i].key) : strlen(tmp[i].key);
        bool dup = false;
        for (int j = 0; j < n; j++) {
            const char *bar2 = strchr(out[j].key, '|');
            size_t plen2 = bar2 ? (size_t)(bar2 - out[j].key) : strlen(out[j].key);
            if (plen == plen2 && !strncmp(out[j].key, tmp[i].key, plen)) {
                dup = true;
                break;
            }
        }
        if (!dup) out[n++] = tmp[i];
    }
    free(tmp);
    return n;
}

/* ------------------------------ songs ------------------------------ */

static const char *AUDIO_EXTS[] = {
    ".m4a", ".mp3", ".flac", ".ogg", ".oga", ".wav", ".aac", ".opus",
    ".wma", ".aiff", ".aif", ".mp4", ".alac", NULL
};

bool is_audio_file(const char *name)
{
    const char *dot = strrchr(name, '.');
    if (!dot) return false;
    for (int i = 0; AUDIO_EXTS[i]; i++)
        if (!strcasecmp(dot, AUDIO_EXTS[i])) return true;
    return false;
}

static int cmp_str(const void *a, const void *b)
{
    return strcasecmp(*(const char **)a, *(const char **)b);
}

static void list_songs_walk(const char *dir, int depth, char ***list, int *count, int *cap)
{
    if (depth > 6) return;
    DIR *d = opendir(dir);
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        char full[1024];
        snprintf(full, sizeof(full), "%s/%s", dir, e->d_name);
        struct stat st;
        if (stat(full, &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) {
            list_songs_walk(full, depth + 1, list, count, cap);
            continue;
        }
        if (!S_ISREG(st.st_mode) || !is_audio_file(e->d_name)) continue;
        if (*count == *cap) {
            *cap *= 2;
            *list = realloc(*list, sizeof(char *) * (size_t)*cap);
        }
        (*list)[(*count)++] = str_dup(full);
    }
    closedir(d);
}

char **list_songs(const char *dir, int *out_count)
{
    *out_count = 0;
    int cap = 32, count = 0;
    char **list = malloc(sizeof(char *) * cap);
    diag_step("escaneo: dir=%s existe=%d", dir,
              dir ? (access(dir, R_OK) == 0) : 0);
    list_songs_walk(dir, 0, &list, &count, &cap);
    qsort(list, (size_t)count, sizeof(char *), cmp_str);
    *out_count = count;
    diag_step("escaneo: %d canciones encontradas", count);
    return list;
}

char *chart_cache_path(const char *song_path, Difficulty d, int lanes,
                       int doubles, int holds)
{
    char key[2048];
    struct stat st;
    unsigned long long sz = 0;
    if (stat(song_path, &st) == 0) sz = (unsigned long long)st.st_size;
    snprintf(key, sizeof(key), "%s|%llu|%d|%d|%d%d", song_path, sz, (int)d, lanes,
             doubles ? 1 : 0, holds ? 1 : 0);
    char *cache = user_cache_dir();
    if (!cache) return NULL;
    char *out = malloc(1024);
    snprintf(out, 1024, "%s/%016llx.chart", cache, fnv1a(key));
    free(cache);
    return out;
}
