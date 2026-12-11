#ifndef BOTS_H
#define BOTS_H

#include "game.h"

typedef struct {
    const char *name;
    int elo;
    int style;
    const char *tagline;
    int r, g, b;
} BotProfile;

extern const BotProfile BOT_PROFILES[5];

void bots_setup_player(Player *p, int profile_idx, int starting_chips);
PlayerAction bots_decide(const GameState *gs, int p_idx, int *out_raise_to);

#endif
