#include "bots.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const BotProfile BOT_PROFILES[5] = {
    {"Martin",    800,  1, "Loose-Passive. Calls too much.",     92, 148, 214},
    {"Elena",     1050, 0, "Tight-Passive. Plays only strong.",  175, 118, 210},
    {"Nelson",    1300, 2, "Aggressive. Loves early raises.",    225, 112, 85},
    {"Sophia",    1550, 3, "Balanced. Solid pot-odds play.",     82, 185, 130},
    {"MagnusBot", 1850, 4, "Shark. Relentless GTO pressure.",    240, 178, 52}
};

void bots_setup_player(Player *p, int profile_idx, int starting_chips) {
    if (profile_idx < 0 || profile_idx >= 5) profile_idx = 0;
    const BotProfile *bp = &BOT_PROFILES[profile_idx];
    snprintf(p->name, sizeof(p->name), "%s", bp->name);
    p->elo = bp->elo;
    p->style = bp->style;
    p->is_human = 0;
    p->active = 1;
    p->folded = 0;
    p->all_in = 0;
    p->chips = starting_chips;
    p->bet_this_street = 0;
    p->total_bet_hand = 0;
    p->has_acted = 0;
    p->last_action_str[0] = '\0';
    p->avatar_r = bp->r;
    p->avatar_g = bp->g;
    p->avatar_b = bp->b;
}

PlayerAction bots_decide(const GameState *gs, int p_idx, int *out_raise_to) {
    const Player *p = &gs->players[p_idx];
    int to_call = gs->current_bet - p->bet_this_street;
    if (to_call < 0) to_call = 0;

    int strength = (gs->street == STREET_PREFLOP)
        ? poker_preflop_strength(p->hole[0], p->hole[1])
        : poker_postflop_strength(p->hole, gs->board, gs->board_count);

    /* Add small personality noise so bots aren't robotic */
    int noise = (rand() % 13) - 6;
    int eff = strength + noise;

    int pot_after = gs->pot + to_call;
    int pot_odds = (pot_after > 0 && to_call > 0) ? (to_call * 100) / pot_after : 0;

    /* Style adjustments */
    int looseness = 0;
    int aggro = 0;
    switch (p->style) {
        case 0: looseness = -8; aggro = -10; break; /* Tight-Passive */
        case 1: looseness = +12; aggro = -15; break;/* Loose-Passive (Martin) */
        case 2: looseness = +5; aggro = +18; break; /* Aggro (Nelson) */
        case 3: looseness = 0; aggro = +6; break;   /* Balanced (Sophia) */
        case 4: looseness = +2; aggro = +14; break; /* Shark (MagnusBot) */
    }

    int can_raise = (p->chips > to_call + gs->min_raise);
    int bluff = (rand() % 100) < (p->style == 2 ? 18 : (p->style == 4 ? 14 : 5));

    if (to_call == 0) {
        /* Can check or bet */
        if (can_raise && (eff + aggro >= 66 || bluff)) {
            int bet_sz = gs->pot / 2;
            if (bet_sz < gs->big_blind) bet_sz = gs->big_blind;
            if (eff >= 85) bet_sz = (gs->pot * 3) / 4;
            int target = gs->current_bet + bet_sz;
            if (target >= p->bet_this_street + p->chips) {
                *out_raise_to = p->bet_this_street + p->chips;
                return ACT_ALLIN;
            }
            *out_raise_to = target;
            return ACT_RAISE;
        }
        return ACT_CHECK;
    }

    /* Facing a bet */
    if (to_call >= p->chips) {
        /* Facing all-in */
        if (eff + looseness >= 58 || (pot_odds < 25 && eff >= 45)) {
            *out_raise_to = p->bet_this_street + p->chips;
            return ACT_ALLIN;
        }
        return ACT_FOLD;
    }

    /* Raise if very strong or occasional semi-bluff */
    if (can_raise && (eff + aggro >= 78 || (bluff && gs->street >= STREET_FLOP && to_call <= gs->pot / 2))) {
        int raise_by = gs->min_raise;
        if (gs->pot / 2 > raise_by) raise_by = gs->pot / 2;
        int target = gs->current_bet + raise_by;
        if (target >= p->bet_this_street + p->chips) {
            *out_raise_to = p->bet_this_street + p->chips;
            return ACT_ALLIN;
        }
        *out_raise_to = target;
        return ACT_RAISE;
    }

    /* Call if hand justifies pot odds */
    int required = pot_odds + 15 - looseness;
    if (eff >= required || to_call <= gs->big_blind / 2) {
        return ACT_CALL;
    }

    return ACT_FOLD;
}
