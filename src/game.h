/* game.h - gameplay state, scoring and rendering */
#ifndef MUSI_GAME_H
#define MUSI_GAME_H

#include "analysis.h"
#include "audio.h"
#include "util.h"

typedef enum { JUDG_PERFECT = 0, JUDG_GREAT, JUDG_GOOD, JUDG_MISS, JUDG_NONE } Judgment;

typedef struct {
    int   score;
    float accuracy;      /* 0..100 */
    int   max_combo;
    int   counts[4];     /* per Judgment */
    int   total_notes;
} GameResult;

typedef enum {
    GR_RUNNING = 0,
    GR_FINISHED,
    GR_QUIT,             /* back to menu from pause */
    GR_RESTART
} GameStatus;

typedef struct GameState GameState;

GameState *game_create(Chart *chart, SongData *song, const Config *cfg,
                       const char *cover_path);
GameStatus game_update(GameState *g);   /* update + draw */
GameResult game_result(const GameState *g);
void       game_free(GameState *g);
int        game_rank(const GameResult *r);
const Config *game_settings(const GameState *g);   /* live offset/speed edits */

#endif
