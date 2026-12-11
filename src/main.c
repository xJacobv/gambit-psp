#include <pspkernel.h>
#include <pspctrl.h>
#include <SDL2/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "game.h"
#include "poker.h"
#include "bots.h"
#include "coach.h"
#include "render.h"

static int g_running = 1;

/* Save/Load Elo */
typedef struct {
    uint32_t magic;
    int elo;
    int hands_played;
    int hands_won;
} SaveData;

static void save_progress(const GameState *gs) {
    FILE *f = fopen("save.dat", "wb");
    if (!f) return;
    SaveData sd = {0x47414D42, gs->player_elo, gs->hands_played, gs->hands_won};
    fwrite(&sd, sizeof(sd), 1, f);
    fclose(f);
}

static void load_progress(GameState *gs) {
    FILE *f = fopen("save.dat", "rb");
    if (!f) return;
    SaveData sd;
    if (fread(&sd, sizeof(sd), 1, f) == 1 && sd.magic == 0x47414D42) {
        if (sd.elo >= 400 && sd.elo <= 3000) gs->player_elo = sd.elo;
        gs->hands_played = sd.hands_played;
        gs->hands_won = sd.hands_won;
    }
    fclose(f);
}

static int count_active_players(const GameState *gs) {
    int c = 0;
    for (int i = 0; i < gs->num_players; i++)
        if (gs->players[i].active) c++;
    return c;
}

static int count_in_hand(const GameState *gs) {
    int c = 0;
    for (int i = 0; i < gs->num_players; i++)
        if (gs->players[i].active && !gs->players[i].folded) c++;
    return c;
}

static int count_can_act(const GameState *gs) {
    int c = 0;
    for (int i = 0; i < gs->num_players; i++)
        if (gs->players[i].active && !gs->players[i].folded && !gs->players[i].all_in) c++;
    return c;
}

static int next_active_seat(const GameState *gs, int from) {
    for (int step = 1; step <= gs->num_players; step++) {
        int idx = (from + step) % gs->num_players;
        if (gs->players[idx].active) return idx;
    }
    return 0;
}

static int next_acting_seat(const GameState *gs, int from) {
    for (int step = 1; step <= gs->num_players; step++) {
        int idx = (from + step) % gs->num_players;
        const Player *p = &gs->players[idx];
        if (p->active && !p->folded && !p->all_in) return idx;
    }
    return -1;
}

static void post_blind(GameState *gs, int idx, int amount, const char *label) {
    Player *p = &gs->players[idx];
    int pay = (amount > p->chips) ? p->chips : amount;
    p->chips -= pay;
    p->bet_this_street += pay;
    p->total_bet_hand += pay;
    gs->pot += pay;
    if (p->chips == 0) p->all_in = 1;
    snprintf(p->last_action_str, sizeof(p->last_action_str), "%s $%d", label, pay);
}

static void update_raise_preset(GameState *gs) {
    Player *h = &gs->players[0];
    int max_bet = h->bet_this_street + h->chips;
    int min_target = gs->current_bet + gs->min_raise;
    if (min_target > max_bet) min_target = max_bet;

    int target = min_target;
    if (gs->ui_preset_idx == 1) target = gs->current_bet + gs->pot / 2;
    else if (gs->ui_preset_idx == 2) target = gs->current_bet + gs->pot;
    else if (gs->ui_preset_idx == 3) target = max_bet;

    if (target < min_target) target = min_target;
    if (target > max_bet) target = max_bet;
    gs->ui_raise_amount = target;
}

static void start_new_hand(GameState *gs);

static void start_mode(GameState *gs, GameMode mode, int single_bot_idx) {
    gs->mode = mode;
    gs->hand_num = 0;
    gs->small_blind = 10;
    gs->big_blind = 20;
    gs->dealer_idx = 0;

    int start_chips = (mode == MODE_GAMBIT_CUP) ? 1000 : 1500;
    gs->num_players = (mode == MODE_HEADS_UP) ? 2 : 6;

    /* Seat 0: Human */
    memset(&gs->players[0], 0, sizeof(Player));
    snprintf(gs->players[0].name, sizeof(gs->players[0].name), "You");
    gs->players[0].elo = gs->player_elo;
    gs->players[0].is_human = 1;
    gs->players[0].active = 1;
    gs->players[0].chips = start_chips;

    if (mode == MODE_HEADS_UP) {
        bots_setup_player(&gs->players[1], single_bot_idx, start_chips);
    } else {
        for (int i = 1; i < 6; i++) {
            bots_setup_player(&gs->players[i], i - 1, start_chips);
        }
    }

    gs->state = STATE_PLAYING;
    start_new_hand(gs);
}

static void start_new_hand(GameState *gs) {
    /* Rebuy busted bots in cash modes; eliminate in Gambit Cup */
    for (int i = 0; i < gs->num_players; i++) {
        if (gs->players[i].chips <= 0) {
            if (gs->mode == MODE_GAMBIT_CUP) {
                gs->players[i].active = 0;
            } else {
                gs->players[i].chips = 1500;
                gs->players[i].active = 1;
            }
        }
    }

    if (!gs->players[0].active) {
        /* Human busted in Cup */
        gs->players[0].active = 1;
        gs->players[0].chips = 1000;
        gs->state = STATE_MENU;
        return;
    }
    if (count_active_players(gs) < 2) {
        /* Won Gambit Cup! */
        gs->player_elo += 35;
        save_progress(gs);
        gs->state = STATE_MENU;
        return;
    }

    gs->hand_num++;
    if (gs->mode == MODE_GAMBIT_CUP && (gs->hand_num % 5 == 0)) {
        gs->small_blind *= 2;
        gs->big_blind *= 2;
    }

    deck_init(&gs->deck);
    deck_shuffle(&gs->deck);
    gs->board_count = 0;
    gs->street = STREET_PREFLOP;
    gs->pot = 0;
    gs->review_count = 0;
    gs->review_scroll = 0;
    gs->show_coach_hint = 0;
    gs->banner_msg[0] = '\0';
    gs->winner_idx = -1;

    for (int i = 0; i < gs->num_players; i++) {
        Player *p = &gs->players[i];
        p->folded = !p->active;
        p->all_in = 0;
        p->bet_this_street = 0;
        p->total_bet_hand = 0;
        p->has_acted = 0;
        p->last_action_str[0] = '\0';
        if (p->active) {
            p->hole[0] = deck_draw(&gs->deck);
            p->hole[1] = deck_draw(&gs->deck);
        }
    }

    gs->dealer_idx = next_active_seat(gs, gs->dealer_idx);
    int sb_idx = (count_active_players(gs) == 2) ? gs->dealer_idx : next_active_seat(gs, gs->dealer_idx);
    int bb_idx = next_active_seat(gs, sb_idx);

    post_blind(gs, sb_idx, gs->small_blind, "SB");
    post_blind(gs, bb_idx, gs->big_blind, "BB");
    gs->current_bet = gs->big_blind;
    gs->min_raise = gs->big_blind;

    gs->turn_idx = next_acting_seat(gs, bb_idx);
    gs->ui_action_idx = 1;
    gs->ui_preset_idx = 0;
    update_raise_preset(gs);
    gs->bot_think_timer = SDL_GetTicks();
    gs->state = STATE_PLAYING;
}

static void resolve_showdown(GameState *gs) {
    gs->street = STREET_SHOWDOWN;
    while (gs->board_count < 5) {
        gs->board[gs->board_count++] = deck_draw(&gs->deck);
    }

    int best_idx = -1;
    uint32_t best_score = 0;
    for (int i = 0; i < gs->num_players; i++) {
        Player *p = &gs->players[i];
        if (!p->active || p->folded) continue;
        Card all[7];
        all[0] = p->hole[0];
        all[1] = p->hole[1];
        for (int k = 0; k < 5; k++) all[2 + k] = gs->board[k];
        uint32_t sc = poker_eval_7(all, 7);
        if (sc > best_score) {
            best_score = sc;
            best_idx = i;
        }
    }

    if (best_idx >= 0) {
        gs->winner_idx = best_idx;
        gs->players[best_idx].chips += gs->pot;
        const char *hname = poker_category_name(poker_score_category(best_score));
        snprintf(gs->banner_msg, sizeof(gs->banner_msg), "%s wins $%d (%s)",
                 gs->players[best_idx].name, gs->pot, hname);

        gs->hands_played++;
        if (best_idx == 0) {
            gs->hands_won++;
            gs->last_elo_delta = 12;
            gs->player_elo += 12;
        } else if (!gs->players[0].folded) {
            gs->last_elo_delta = -8;
            gs->player_elo -= 8;
        } else {
            gs->last_elo_delta = 0;
        }
        if (gs->player_elo < 400) gs->player_elo = 400;
        save_progress(gs);
    }
    gs->state = STATE_HAND_OVER;
}

static void advance_street(GameState *gs) {
    if (count_in_hand(gs) <= 1) {
        for (int i = 0; i < gs->num_players; i++) {
            if (gs->players[i].active && !gs->players[i].folded) {
                gs->winner_idx = i;
                gs->players[i].chips += gs->pot;
                snprintf(gs->banner_msg, sizeof(gs->banner_msg), "%s wins $%d (Fold)",
                         gs->players[i].name, gs->pot);
                gs->hands_played++;
                if (i == 0) {
                    gs->hands_won++;
                    gs->last_elo_delta = 8;
                    gs->player_elo += 8;
                } else {
                    gs->last_elo_delta = -4;
                    gs->player_elo -= 4;
                }
                if (gs->player_elo < 400) gs->player_elo = 400;
                save_progress(gs);
                break;
            }
        }
        gs->state = STATE_HAND_OVER;
        return;
    }

    if (gs->street == STREET_RIVER) {
        resolve_showdown(gs);
        return;
    }

    gs->street++;
    if (gs->street == STREET_FLOP) {
        gs->board[0] = deck_draw(&gs->deck);
        gs->board[1] = deck_draw(&gs->deck);
        gs->board[2] = deck_draw(&gs->deck);
        gs->board_count = 3;
    } else if (gs->street == STREET_TURN || gs->street == STREET_RIVER) {
        gs->board[gs->board_count++] = deck_draw(&gs->deck);
    }

    gs->current_bet = 0;
    gs->min_raise = gs->big_blind;
    for (int i = 0; i < gs->num_players; i++) {
        gs->players[i].bet_this_street = 0;
        gs->players[i].has_acted = 0;
        if (gs->players[i].active && !gs->players[i].folded)
            gs->players[i].last_action_str[0] = '\0';
    }

    if (count_can_act(gs) < 2) {
        /* Runout remaining streets */
        advance_street(gs);
        return;
    }

    gs->turn_idx = next_acting_seat(gs, gs->dealer_idx);
    gs->ui_action_idx = 1;
    gs->ui_preset_idx = 0;
    update_raise_preset(gs);
    gs->show_coach_hint = 0;
    gs->bot_think_timer = SDL_GetTicks();
}

static int betting_round_complete(const GameState *gs) {
    if (count_in_hand(gs) <= 1) return 1;
    for (int i = 0; i < gs->num_players; i++) {
        const Player *p = &gs->players[i];
        if (!p->active || p->folded || p->all_in) continue;
        if (!p->has_acted) return 0;
        if (p->bet_this_street != gs->current_bet) return 0;
    }
    return 1;
}

static void apply_action(GameState *gs, int p_idx, PlayerAction act, int raise_to) {
    Player *p = &gs->players[p_idx];
    int to_call = gs->current_bet - p->bet_this_street;
    if (to_call < 0) to_call = 0;

    if (p->is_human) {
        coach_record_decision(gs, act);
        gs->show_coach_hint = 0;
    }

    p->has_acted = 1;

    if (act == ACT_FOLD) {
        p->folded = 1;
        snprintf(p->last_action_str, sizeof(p->last_action_str), "Fold");
    } else if (act == ACT_CHECK) {
        snprintf(p->last_action_str, sizeof(p->last_action_str), "Check");
    } else if (act == ACT_CALL) {
        int pay = (to_call > p->chips) ? p->chips : to_call;
        p->chips -= pay;
        p->bet_this_street += pay;
        p->total_bet_hand += pay;
        gs->pot += pay;
        if (p->chips == 0) p->all_in = 1;
        snprintf(p->last_action_str, sizeof(p->last_action_str), "Call $%d", pay);
    } else if (act == ACT_RAISE || act == ACT_ALLIN) {
        int need = raise_to - p->bet_this_street;
        if (need > p->chips) need = p->chips;
        if (need < 0) need = 0;
        p->chips -= need;
        p->bet_this_street += need;
        p->total_bet_hand += need;
        gs->pot += need;
        if (p->bet_this_street > gs->current_bet) {
            int diff = p->bet_this_street - gs->current_bet;
            if (diff > gs->min_raise) gs->min_raise = diff;
            gs->current_bet = p->bet_this_street;
            /* Re-open action for others */
            for (int i = 0; i < gs->num_players; i++) {
                if (i != p_idx) gs->players[i].has_acted = 0;
            }
        }
        if (p->chips == 0) {
            p->all_in = 1;
            snprintf(p->last_action_str, sizeof(p->last_action_str), "All-In $%d", p->bet_this_street);
        } else {
            snprintf(p->last_action_str, sizeof(p->last_action_str), "Raise $%d", p->bet_this_street);
        }
    }

    if (betting_round_complete(gs)) {
        advance_street(gs);
    } else {
        gs->turn_idx = next_acting_seat(gs, p_idx);
        if (gs->turn_idx == 0) {
            gs->ui_action_idx = 1;
            gs->ui_preset_idx = 0;
            update_raise_preset(gs);
        }
        gs->bot_think_timer = SDL_GetTicks();
    }
}

int main(int argc, char *argv[]) {
    (void)argc; (void)argv;
    srand((unsigned int)time(NULL));

    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);

    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
        return 1;
    }

    SDL_Window *win = SDL_CreateWindow("Gambit PSP",
                                       SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED,
                                       SCREEN_W, SCREEN_H, 0);
    SDL_Renderer *ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!ren) ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);

    GameState gs;
    memset(&gs, 0, sizeof(gs));
    gs.state = STATE_MENU;
    gs.player_elo = 1200;
    load_progress(&gs);

    SceCtrlData pad, old_pad;
    memset(&old_pad, 0, sizeof(old_pad));

    while (g_running) {
        sceCtrlPeekBufferPositive(&pad, 1);
        uint32_t pressed = pad.Buttons & ~old_pad.Buttons;
        old_pad = pad;

        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) g_running = 0;
        }

        if (gs.state == STATE_MENU) {
            if (pressed & PSP_CTRL_UP)   gs.menu_idx = (gs.menu_idx + 3) % 4;
            if (pressed & PSP_CTRL_DOWN) gs.menu_idx = (gs.menu_idx + 1) % 4;
            if (pressed & PSP_CTRL_CROSS) {
                if (gs.menu_idx == 0) start_mode(&gs, MODE_SIX_MAX, 0);
                else if (gs.menu_idx == 1) gs.state = STATE_BOT_SELECT;
                else if (gs.menu_idx == 2) start_mode(&gs, MODE_GAMBIT_CUP, 0);
                else if (gs.menu_idx == 3) {
                    gs.quiz_idx = 0;
                    gs.quiz_choice = 1;
                    gs.quiz_answered = 0;
                    gs.quiz_score = 0;
                    gs.state = STATE_QUIZ;
                }
            }
        } else if (gs.state == STATE_BOT_SELECT) {
            if (pressed & PSP_CTRL_UP)   gs.bot_select_idx = (gs.bot_select_idx + 4) % 5;
            if (pressed & PSP_CTRL_DOWN) gs.bot_select_idx = (gs.bot_select_idx + 1) % 5;
            if (pressed & PSP_CTRL_CIRCLE) gs.state = STATE_MENU;
            if (pressed & PSP_CTRL_CROSS) start_mode(&gs, MODE_HEADS_UP, gs.bot_select_idx);
        } else if (gs.state == STATE_PLAYING) {
            if (pressed & PSP_CTRL_START) {
                gs.pause_idx = 0;
                gs.state = STATE_PAUSE;
            } else if (pressed & PSP_CTRL_SQUARE) {
                gs.show_hud_odds = !gs.show_hud_odds;
            } else if (gs.turn_idx == 0) {
                if (pressed & PSP_CTRL_TRIANGLE) {
                    gs.show_coach_hint = !gs.show_coach_hint;
                    if (gs.show_coach_hint) coach_compute_hint(&gs);
                }
                if (pressed & PSP_CTRL_LEFT)  gs.ui_action_idx = (gs.ui_action_idx + 2) % 3;
                if (pressed & PSP_CTRL_RIGHT) gs.ui_action_idx = (gs.ui_action_idx + 1) % 3;
                if (pressed & PSP_CTRL_UP) {
                    gs.ui_preset_idx = (gs.ui_preset_idx + 1) % 4;
                    gs.ui_action_idx = 2;
                    update_raise_preset(&gs);
                }
                if (pressed & PSP_CTRL_DOWN) {
                    gs.ui_preset_idx = (gs.ui_preset_idx + 3) % 4;
                    gs.ui_action_idx = 2;
                    update_raise_preset(&gs);
                }
                if (pressed & PSP_CTRL_RTRIGGER) {
                    gs.ui_action_idx = 2;
                    int max_b = gs.players[0].bet_this_street + gs.players[0].chips;
                    gs.ui_raise_amount += gs.big_blind;
                    if (gs.ui_raise_amount > max_b) gs.ui_raise_amount = max_b;
                }
                if (pressed & PSP_CTRL_LTRIGGER) {
                    gs.ui_action_idx = 2;
                    int min_b = gs.current_bet + gs.min_raise;
                    int max_b = gs.players[0].bet_this_street + gs.players[0].chips;
                    if (min_b > max_b) min_b = max_b;
                    gs.ui_raise_amount -= gs.big_blind;
                    if (gs.ui_raise_amount < min_b) gs.ui_raise_amount = min_b;
                }
                if (pressed & PSP_CTRL_CROSS) {
                    int to_call = gs.current_bet - gs.players[0].bet_this_street;
                    if (gs.ui_action_idx == 0) apply_action(&gs, 0, ACT_FOLD, 0);
                    else if (gs.ui_action_idx == 1) apply_action(&gs, 0, to_call > 0 ? ACT_CALL : ACT_CHECK, 0);
                    else apply_action(&gs, 0, ACT_RAISE, gs.ui_raise_amount);
                }
            } else {
                /* Bot turn with 450ms pacing */
                if (SDL_GetTicks() - gs.bot_think_timer > 450) {
                    int raise_to = 0;
                    PlayerAction ba = bots_decide(&gs, gs.turn_idx, &raise_to);
                    apply_action(&gs, gs.turn_idx, ba, raise_to);
                }
            }
        } else if (gs.state == STATE_HAND_OVER) {
            if (pressed & PSP_CTRL_CROSS) start_new_hand(&gs);
            if (pressed & PSP_CTRL_TRIANGLE) {
                gs.review_scroll = 0;
                gs.state = STATE_HAND_REVIEW;
            }
            if (pressed & PSP_CTRL_START) {
                gs.pause_idx = 0;
                gs.state = STATE_PAUSE;
            }
        } else if (gs.state == STATE_HAND_REVIEW) {
            if ((pressed & PSP_CTRL_DOWN) && gs.review_scroll + 4 < gs.review_count) gs.review_scroll++;
            if ((pressed & PSP_CTRL_UP) && gs.review_scroll > 0) gs.review_scroll--;
            if (pressed & (PSP_CTRL_CROSS | PSP_CTRL_CIRCLE)) gs.state = STATE_HAND_OVER;
        } else if (gs.state == STATE_QUIZ) {
            if (pressed & PSP_CTRL_CIRCLE) gs.state = STATE_MENU;
            if (!gs.quiz_answered) {
                if (pressed & PSP_CTRL_LEFT)  gs.quiz_choice = (gs.quiz_choice + 2) % 3;
                if (pressed & PSP_CTRL_RIGHT) gs.quiz_choice = (gs.quiz_choice + 1) % 3;
                if (pressed & PSP_CTRL_CROSS) {
                    const QuizSpot *q = &QUIZ_SPOTS[gs.quiz_idx];
                    PlayerAction chosen = (gs.quiz_choice == 0) ? ACT_FOLD :
                                          (gs.quiz_choice == 1) ? (q->to_call == 0 ? ACT_CHECK : ACT_CALL) : ACT_RAISE;
                    if (chosen == q->best_act) {
                        gs.quiz_score++;
                        gs.player_elo += 15;
                        save_progress(&gs);
                    }
                    gs.quiz_answered = 1;
                }
            } else {
                if (pressed & PSP_CTRL_CROSS) {
                    gs.quiz_idx = (gs.quiz_idx + 1) % 5;
                    gs.quiz_choice = 1;
                    gs.quiz_answered = 0;
                }
            }
        } else if (gs.state == STATE_PAUSE) {
            if (pressed & PSP_CTRL_UP)   gs.pause_idx = (gs.pause_idx + 2) % 3;
            if (pressed & PSP_CTRL_DOWN) gs.pause_idx = (gs.pause_idx + 1) % 3;
            if (pressed & (PSP_CTRL_CIRCLE | PSP_CTRL_START)) gs.state = STATE_PLAYING;
            if (pressed & PSP_CTRL_CROSS) {
                if (gs.pause_idx == 0) gs.state = STATE_PLAYING;
                else if (gs.pause_idx == 1) gs.state = STATE_HAND_REVIEW;
                else gs.state = STATE_MENU;
            }
        }

        render_frame(ren, &gs);
        SDL_Delay(16);
    }

    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    sceKernelExitGame();
    return 0;
}
