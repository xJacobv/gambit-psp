#include "render.h"
#include "font.h"
#include "bots.h"
#include "coach.h"
#include <stdio.h>
#include <string.h>

/* Chess.com / Gambit palette */
static const SDL_Color COL_BG       = {28, 27, 25, 255};
static const SDL_Color COL_PANEL    = {42, 40, 37, 255};
static const SDL_Color COL_PANEL_LT = {56, 53, 49, 255};
static const SDL_Color COL_GREEN    = {129, 182, 76, 255};
static const SDL_Color COL_GREEN_DK = {83, 122, 46, 255};
static const SDL_Color COL_FELT     = {32, 82, 54, 255};
static const SDL_Color COL_RAIL     = {22, 52, 35, 255};
static const SDL_Color COL_GOLD     = {245, 166, 35, 255};
static const SDL_Color COL_WHITE    = {245, 245, 240, 255};
static const SDL_Color COL_GRAY     = {165, 162, 155, 255};
static const SDL_Color COL_RED      = {215, 72, 65, 255};
static const SDL_Color COL_BLUE     = {85, 155, 225, 255};
static const SDL_Color COL_CARD_BG  = {248, 246, 240, 255};
static const SDL_Color COL_CARD_BK  = {55, 105, 65, 255};

static void fill_rect(SDL_Renderer *ren, int x, int y, int w, int h, SDL_Color c) {
    SDL_SetRenderDrawColor(ren, c.r, c.g, c.b, c.a);
    SDL_Rect r = {x, y, w, h};
    SDL_RenderFillRect(ren, &r);
}

static void draw_rect(SDL_Renderer *ren, int x, int y, int w, int h, SDL_Color c) {
    SDL_SetRenderDrawColor(ren, c.r, c.g, c.b, c.a);
    SDL_Rect r = {x, y, w, h};
    SDL_RenderDrawRect(ren, &r);
}

static void draw_filled_circle(SDL_Renderer *ren, int cx, int cy, int rad, SDL_Color c) {
    SDL_SetRenderDrawColor(ren, c.r, c.g, c.b, c.a);
    for (int dy = -rad; dy <= rad; dy++) {
        for (int dx = -rad; dx <= rad; dx++) {
            if (dx * dx + dy * dy <= rad * rad) {
                SDL_RenderDrawPoint(ren, cx + dx, cy + dy);
            }
        }
    }
}

/* 7x7 pixel suit icons */
static const unsigned char SUIT_BITS[4][7] = {
    /* Spade */
    {0x10, 0x38, 0x7C, 0xFE, 0xFE, 0x10, 0x38},
    /* Heart */
    {0x6C, 0xFE, 0xFE, 0xFE, 0x7C, 0x38, 0x10},
    /* Diamond */
    {0x10, 0x38, 0x7C, 0xFE, 0x7C, 0x38, 0x10},
    /* Club */
    {0x38, 0x38, 0xD6, 0xFE, 0xD6, 0x10, 0x38}
};

static void draw_suit_icon(SDL_Renderer *ren, int x, int y, int suit, SDL_Color c) {
    if (suit < 0 || suit > 3) return;
    SDL_SetRenderDrawColor(ren, c.r, c.g, c.b, c.a);
    for (int r = 0; r < 7; r++) {
        unsigned char bits = SUIT_BITS[suit][r];
        for (int k = 0; k < 7; k++) {
            if (bits & (0x80 >> k)) {
                SDL_RenderDrawPoint(ren, x + k, y + r);
            }
        }
    }
}

static void draw_card(SDL_Renderer *ren, int x, int y, int w, int h, Card c, int face_up) {
    if (!face_up) {
        fill_rect(ren, x, y, w, h, COL_CARD_BK);
        draw_rect(ren, x, y, w, h, COL_WHITE);
        draw_rect(ren, x + 2, y + 2, w - 4, h - 4, COL_GREEN);
        return;
    }

    fill_rect(ren, x, y, w, h, COL_CARD_BG);
    draw_rect(ren, x, y, w, h, (SDL_Color){180, 178, 170, 255});

    SDL_Color scol = (c.suit == SUIT_HEARTS || c.suit == SUIT_DIAMONDS)
        ? (SDL_Color){205, 45, 45, 255}
        : (SDL_Color){25, 25, 28, 255};

    static const char *ranks[] = {"", "", "2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K", "A"};
    const char *rstr = (c.rank >= 2 && c.rank <= 14) ? ranks[c.rank] : "?";

    font_draw_text(ren, x + 3, y + 3, rstr, 1, scol);
    draw_suit_icon(ren, x + w / 2 - 3, y + h / 2 - 1, c.suit, scol);
}

static void draw_top_bar(SDL_Renderer *ren, const GameState *gs) {
    fill_rect(ren, 0, 0, SCREEN_W, 22, COL_PANEL);
    draw_rect(ren, 0, 21, SCREEN_W, 1, (SDL_Color){65, 62, 57, 255});

    font_draw_text(ren, 8, 7, "GAMBIT", 1, COL_GREEN);
    font_draw_text(ren, 60, 7, "PSP", 1, COL_WHITE);

    char mid[48];
    const char *mname = (gs->mode == MODE_HEADS_UP) ? "1v1" :
                        (gs->mode == MODE_GAMBIT_CUP) ? "CUP" : "6-MAX";
    snprintf(mid, sizeof(mid), "%s | H#%d | Blinds %d/%d", mname, gs->hand_num, gs->small_blind, gs->big_blind);
    font_draw_text_centered(ren, 230, 7, mid, 1, COL_GRAY);

    char elobuf[24];
    snprintf(elobuf, sizeof(elobuf), "ELO %d", gs->player_elo);
    fill_rect(ren, 398, 3, 76, 16, COL_PANEL_LT);
    draw_rect(ren, 398, 3, 76, 16, COL_GOLD);
    font_draw_text_centered(ren, 436, 7, elobuf, 1, COL_GOLD);
}

static void draw_menu(SDL_Renderer *ren, const GameState *gs) {
    fill_rect(ren, 0, 0, SCREEN_W, SCREEN_H, COL_BG);

    /* Header */
    fill_rect(ren, 0, 0, SCREEN_W, 56, COL_PANEL);
    draw_rect(ren, 0, 55, SCREEN_W, 2, COL_GREEN);
    font_draw_text_centered(ren, 240, 12, "GAMBIT PSP", 2, COL_GREEN);
    font_draw_text_centered(ren, 240, 34, "Chess.com Poker Edition - Learn & Play Hold'em", 1, COL_GRAY);

    /* Elo Badge */
    char stats[64];
    snprintf(stats, sizeof(stats), "Your Rating: %d ELO  |  Hands: %d  |  Won: %d",
             gs->player_elo, gs->hands_played, gs->hands_won);
    font_draw_text_centered(ren, 240, 68, stats, 1, COL_GOLD);

    const char *items[4] = {
        "Quick 6-Max Table",
        "Heads-Up Duel (Pick Bot)",
        "Gambit Cup (Tournament)",
        "Virtual Coach Lessons"
    };
    const char *descs[4] = {
        "Play 6-player No-Limit Hold'em vs Gambit bots",
        "Challenge a specific Chess.com-style poker bot 1v1",
        "6-player Sit & Go tournament with rising blinds",
        "Practice pot odds & decisions with Virtual Coach"
    };

    for (int i = 0; i < 4; i++) {
        int y = 92 + i * 36;
        int sel = (gs->menu_idx == i);
        fill_rect(ren, 70, y, 340, 30, sel ? COL_GREEN_DK : COL_PANEL);
        draw_rect(ren, 70, y, 340, 30, sel ? COL_GREEN : COL_PANEL_LT);
        font_draw_text_centered(ren, 240, y + 6, items[i], 1, sel ? COL_WHITE : COL_GRAY);
        font_draw_text_centered(ren, 240, y + 18, descs[i], 1, sel ? (SDL_Color){220, 235, 200, 255} : (SDL_Color){125, 122, 115, 255});
    }

    font_draw_text_centered(ren, 240, 248, "[UP/DOWN] Select   [X] Start   [TRI] Coach Ready", 1, COL_GRAY);
}

static void draw_bot_select(SDL_Renderer *ren, const GameState *gs) {
    fill_rect(ren, 0, 0, SCREEN_W, SCREEN_H, COL_BG);
    fill_rect(ren, 0, 0, SCREEN_W, 34, COL_PANEL);
    font_draw_text_centered(ren, 240, 12, "CHOOSE YOUR OPPONENT", 1, COL_GREEN);

    for (int i = 0; i < 5; i++) {
        const BotProfile *bp = &BOT_PROFILES[i];
        int y = 44 + i * 38;
        int sel = (gs->bot_select_idx == i);
        fill_rect(ren, 36, y, 408, 32, sel ? COL_PANEL_LT : COL_PANEL);
        draw_rect(ren, 36, y, 408, 32, sel ? COL_GREEN : (SDL_Color){60, 58, 54, 255});

        draw_filled_circle(ren, 56, y + 16, 10, (SDL_Color){bp->r, bp->g, bp->b, 255});
        char hdr[40];
        snprintf(hdr, sizeof(hdr), "%s (%d ELO)", bp->name, bp->elo);
        font_draw_text(ren, 76, y + 5, hdr, 1, sel ? COL_WHITE : COL_GRAY);
        font_draw_text(ren, 76, y + 18, bp->tagline, 1, COL_GRAY);
    }

    font_draw_text_centered(ren, 240, 248, "[UP/DOWN] Choose Bot   [X] Play 1v1   [O] Back", 1, COL_GRAY);
}

/* Seat coordinates for up to 6 players */
static const int SEAT_X[6] = {240, 54, 68, 240, 412, 426};
static const int SEAT_Y[6] = {198, 146, 52, 42, 52, 146};

static int map_seat_slot(int p_idx, int num_players) {
    if (num_players == 2) {
        return (p_idx == 0) ? 0 : 3;
    }
    return p_idx;
}

static void draw_table_scene(SDL_Renderer *ren, const GameState *gs) {
    fill_rect(ren, 0, 0, SCREEN_W, SCREEN_H, COL_BG);
    draw_top_bar(ren, gs);

    /* Poker table felt */
    fill_rect(ren, 62, 52, 356, 146, COL_RAIL);
    fill_rect(ren, 72, 60, 336, 130, COL_FELT);
    draw_rect(ren, 72, 60, 336, 130, (SDL_Color){54, 118, 82, 255});

    /* Pot display */
    char potbuf[32];
    snprintf(potbuf, sizeof(potbuf), "POT: $%d", gs->pot);
    fill_rect(ren, 190, 76, 100, 16, (SDL_Color){20, 45, 30, 230});
    draw_rect(ren, 190, 76, 100, 16, COL_GOLD);
    font_draw_text_centered(ren, 240, 80, potbuf, 1, COL_GOLD);

    /* Community cards */
    int start_x = 156;
    for (int i = 0; i < 5; i++) {
        int cx = start_x + i * 34;
        int cy = 98;
        if (i < gs->board_count) {
            draw_card(ren, cx, cy, 30, 42, gs->board[i], 1);
        } else {
            draw_rect(ren, cx, cy, 30, 42, (SDL_Color){45, 96, 66, 255});
        }
    }

    /* Banner message */
    if (gs->banner_msg[0]) {
        fill_rect(ren, 115, 148, 250, 16, (SDL_Color){20, 20, 20, 210});
        font_draw_text_centered(ren, 240, 152, gs->banner_msg, 1, COL_WHITE);
    }

    /* Draw seats */
    for (int i = 0; i < gs->num_players; i++) {
        const Player *p = &gs->players[i];
        int slot = map_seat_slot(i, gs->num_players);
        int sx = SEAT_X[slot];
        int sy = SEAT_Y[slot];

        if (p->is_human) {
            /* Human cards & box */
            int box_x = 155, box_y = 176, box_w = 170, box_h = 54;
            int is_turn = (gs->state == STATE_PLAYING && gs->turn_idx == 0);
            fill_rect(ren, box_x, box_y, box_w, box_h, p->folded ? (SDL_Color){35, 35, 35, 255} : COL_PANEL);
            draw_rect(ren, box_x, box_y, box_w, box_h, is_turn ? COL_GREEN : COL_PANEL_LT);

            if (p->active) {
                draw_card(ren, box_x + 8, box_y + 6, 30, 42, p->hole[0], !p->folded);
                draw_card(ren, box_x + 42, box_y + 6, 30, 42, p->hole[1], !p->folded);
            }
            char hinfo[24];
            font_draw_text(ren, box_x + 80, box_y + 8, p->name, 1, COL_WHITE);
            snprintf(hinfo, sizeof(hinfo), "$%d", p->chips);
            font_draw_text(ren, box_x + 80, box_y + 20, hinfo, 1, COL_GOLD);
            if (p->last_action_str[0]) {
                font_draw_text(ren, box_x + 80, box_y + 34, p->last_action_str, 1, COL_GREEN);
            }
            if (gs->dealer_idx == i) {
                draw_filled_circle(ren, box_x + box_w - 10, box_y + 10, 6, COL_GOLD);
                font_draw_text(ren, box_x + box_w - 13, box_y + 6, "D", 1, COL_BG);
            }
        } else {
            /* Bot box */
            int bw = 96, bh = 36;
            int bx = sx - bw / 2;
            int by = sy - bh / 2;
            int is_turn = (gs->state == STATE_PLAYING && gs->turn_idx == i);

            fill_rect(ren, bx, by, bw, bh, (!p->active || p->folded) ? (SDL_Color){30, 30, 30, 220} : COL_PANEL);
            draw_rect(ren, bx, by, bw, bh, is_turn ? COL_GOLD : COL_PANEL_LT);

            draw_filled_circle(ren, bx + 11, by + 11, 7, (SDL_Color){p->avatar_r, p->avatar_g, p->avatar_b, 255});
            font_draw_text(ren, bx + 22, by + 5, p->name, 1, p->folded ? COL_GRAY : COL_WHITE);

            char cbuf[20];
            if (!p->active) snprintf(cbuf, sizeof(cbuf), "BUSTED");
            else snprintf(cbuf, sizeof(cbuf), "$%d", p->chips);
            font_draw_text(ren, bx + 22, by + 15, cbuf, 1, COL_GOLD);

            if (p->last_action_str[0]) {
                font_draw_text(ren, bx + 4, by + 26, p->last_action_str, 1, COL_GREEN);
            }

            /* Bot cards (face up at showdown) */
            if (p->active && !p->folded) {
                int show = (gs->state == STATE_HAND_OVER && gs->street == STREET_SHOWDOWN);
                draw_card(ren, bx + bw - 34, by + 14, 15, 20, p->hole[0], show);
                draw_card(ren, bx + bw - 18, by + 14, 15, 20, p->hole[1], show);
            }

            if (gs->dealer_idx == i) {
                draw_filled_circle(ren, bx + bw - 6, by + 6, 5, COL_GOLD);
                font_draw_text(ren, bx + bw - 9, by + 2, "D", 1, COL_BG);
            }
        }
    }

    /* Optional HUD Odds ([SQ]) */
    if (gs->show_hud_odds && gs->players[0].active && !gs->players[0].folded) {
        int str = (gs->street == STREET_PREFLOP)
            ? poker_preflop_strength(gs->players[0].hole[0], gs->players[0].hole[1])
            : poker_postflop_strength(gs->players[0].hole, gs->board, gs->board_count);
        int outs = poker_estimate_outs(gs->players[0].hole, gs->board, gs->board_count);
        char hud[48];
        snprintf(hud, sizeof(hud), "Strength: %d%% | Outs: %d", str, outs);
        fill_rect(ren, 8, 180, 142, 26, (SDL_Color){25, 25, 25, 230});
        draw_rect(ren, 8, 180, 142, 26, COL_BLUE);
        font_draw_text(ren, 12, 184, hud, 1, COL_WHITE);
        if (gs->board_count >= 3) {
            Card all[7];
            all[0] = gs->players[0].hole[0];
            all[1] = gs->players[0].hole[1];
            for (int k = 0; k < gs->board_count; k++) all[2 + k] = gs->board[k];
            uint32_t sc = poker_eval_7(all, 2 + gs->board_count);
            font_draw_text(ren, 12, 195, poker_category_name(poker_score_category(sc)), 1, COL_GOLD);
        }
    }

    /* Coach Hint Overlay ([TRI]) */
    if (gs->show_coach_hint) {
        fill_rect(ren, 90, 56, 300, 62, (SDL_Color){28, 34, 28, 245});
        draw_rect(ren, 90, 56, 300, 62, COL_GREEN);
        font_draw_text(ren, 100, 63, gs->coach_hint_title, 1, COL_GREEN);
        /* Wrap body roughly at 34 chars */
        char line1[40], line2[40];
        strncpy(line1, gs->coach_hint_body, 34);
        line1[34] = '\0';
        font_draw_text(ren, 100, 77, line1, 1, COL_WHITE);
        if (strlen(gs->coach_hint_body) > 34) {
            strncpy(line2, gs->coach_hint_body + 34, 34);
            line2[34] = '\0';
            font_draw_text(ren, 100, 89, line2, 1, COL_WHITE);
        }
        font_draw_text(ren, 100, 104, "[TRI] Close Coach Hint", 1, COL_GRAY);
    }

    /* Bottom Action Bar */
    fill_rect(ren, 0, 234, SCREEN_W, 38, COL_PANEL);
    draw_rect(ren, 0, 234, SCREEN_W, 1, (SDL_Color){65, 62, 57, 255});

    if (gs->state == STATE_PLAYING && gs->turn_idx == 0) {
        int to_call = gs->current_bet - gs->players[0].bet_this_street;
        if (to_call < 0) to_call = 0;

        const char *lbl0 = "FOLD";
        char lbl1[20];
        if (to_call == 0) snprintf(lbl1, sizeof(lbl1), "CHECK");
        else if (to_call >= gs->players[0].chips) snprintf(lbl1, sizeof(lbl1), "ALL-IN $%d", gs->players[0].chips);
        else snprintf(lbl1, sizeof(lbl1), "CALL $%d", to_call);

        char lbl2[24];
        snprintf(lbl2, sizeof(lbl2), "RAISE $%d", gs->ui_raise_amount);

        const char *btns[3] = {lbl0, lbl1, lbl2};
        for (int b = 0; b < 3; b++) {
            int bx = 10 + b * 116;
            int sel = (gs->ui_action_idx == b);
            SDL_Color bg = sel ? (b == 0 ? COL_RED : COL_GREEN_DK) : COL_PANEL_LT;
            SDL_Color bd = sel ? COL_WHITE : (SDL_Color){80, 78, 74, 255};
            fill_rect(ren, bx, 240, 108, 26, bg);
            draw_rect(ren, bx, 240, 108, 26, bd);
            font_draw_text_centered(ren, bx + 54, 249, btns[b], 1, COL_WHITE);
        }
        font_draw_text(ren, 362, 241, "[TRI] Coach", 1, COL_GREEN);
        font_draw_text(ren, 362, 253, "[UP/DN] Bet", 1, COL_GRAY);
    } else if (gs->state == STATE_HAND_OVER) {
        fill_rect(ren, 40, 240, 190, 24, COL_GREEN_DK);
        draw_rect(ren, 40, 240, 190, 24, COL_GREEN);
        font_draw_text_centered(ren, 135, 248, "[X] Next Hand", 1, COL_WHITE);

        fill_rect(ren, 250, 240, 190, 24, COL_PANEL_LT);
        draw_rect(ren, 250, 240, 190, 24, COL_GOLD);
        font_draw_text_centered(ren, 345, 248, "[TRI] Hand Review", 1, COL_GOLD);
    } else {
        font_draw_text_centered(ren, 240, 249, "Waiting for bots...", 1, COL_GRAY);
    }
}

static void draw_hand_review(SDL_Renderer *ren, const GameState *gs) {
    fill_rect(ren, 0, 0, SCREEN_W, SCREEN_H, COL_BG);
    draw_top_bar(ren, gs);

    font_draw_text(ren, 16, 30, "GAMBIT HAND REVIEW", 1, COL_GREEN);
    int acc = coach_calc_accuracy(gs);
    char accbuf[40];
    snprintf(accbuf, sizeof(accbuf), "Accuracy: %d%%  |  Elo: %+d", acc, gs->last_elo_delta);
    font_draw_text(ren, 240, 30, accbuf, 1, COL_GOLD);

    if (gs->review_count == 0) {
        font_draw_text_centered(ren, 240, 130, "No decisions recorded this hand.", 1, COL_GRAY);
    } else {
        int max_show = 4;
        for (int i = 0; i < max_show; i++) {
            int idx = gs->review_scroll + i;
            if (idx >= gs->review_count) break;
            const ReviewEntry *re = &gs->reviews[idx];
            int y = 50 + i * 45;
            fill_rect(ren, 16, y, 448, 40, COL_PANEL);
            draw_rect(ren, 16, y, 448, 40, COL_PANEL_LT);

            static const char *snames[] = {"Preflop", "Flop", "Turn", "River", "Show"};
            char hdr[64];
            snprintf(hdr, sizeof(hdr), "%s: You=%s | Coach=%s [%s]",
                     snames[re->street],
                     coach_action_name(re->player_act),
                     coach_action_name(re->coach_act),
                     coach_grade_name(re->grade));
            SDL_Color gcol = (re->grade <= GRADE_GOOD) ? COL_GREEN :
                             (re->grade == GRADE_INACCURACY) ? COL_GOLD : COL_RED;
            font_draw_text(ren, 24, y + 6, hdr, 1, gcol);
            font_draw_text(ren, 24, y + 20, re->note, 1, COL_WHITE);
        }
    }

    font_draw_text_centered(ren, 240, 248, "[UP/DOWN] Scroll   [X / O] Back to Table", 1, COL_GRAY);
}

static void draw_quiz(SDL_Renderer *ren, const GameState *gs) {
    fill_rect(ren, 0, 0, SCREEN_W, SCREEN_H, COL_BG);
    draw_top_bar(ren, gs);

    const QuizSpot *q = &QUIZ_SPOTS[gs->quiz_idx];
    font_draw_text(ren, 16, 30, q->title, 1, COL_GREEN);
    char scbuf[24];
    snprintf(scbuf, sizeof(scbuf), "Score: %d/5", gs->quiz_score);
    font_draw_text(ren, 380, 30, scbuf, 1, COL_GOLD);

    font_draw_text(ren, 16, 46, q->situation, 1, COL_WHITE);

    /* Hole & Board */
    font_draw_text(ren, 16, 68, "Your Hand:", 1, COL_GRAY);
    draw_card(ren, 16, 80, 30, 42, q->hole[0], 1);
    draw_card(ren, 50, 80, 30, 42, q->hole[1], 1);

    if (q->board_count > 0) {
        font_draw_text(ren, 120, 68, "Board:", 1, COL_GRAY);
        for (int i = 0; i < q->board_count; i++) {
            draw_card(ren, 120 + i * 34, 80, 30, 42, q->board[i], 1);
        }
    }

    char potinfo[48];
    snprintf(potinfo, sizeof(potinfo), "Pot: $%d   To Call: $%d", q->pot, q->to_call);
    font_draw_text(ren, 16, 134, potinfo, 1, COL_GOLD);

    const char *opts[3] = {"FOLD", (q->to_call == 0 ? "CHECK" : "CALL"), "RAISE"};
    for (int i = 0; i < 3; i++) {
        int bx = 30 + i * 145;
        int sel = (gs->quiz_choice == i);
        fill_rect(ren, bx, 156, 130, 28, sel ? COL_GREEN_DK : COL_PANEL);
        draw_rect(ren, bx, 156, 130, 28, sel ? COL_WHITE : COL_PANEL_LT);
        font_draw_text_centered(ren, bx + 65, 166, opts[i], 1, COL_WHITE);
    }

    if (gs->quiz_answered) {
        PlayerAction chosen = (gs->quiz_choice == 0) ? ACT_FOLD :
                              (gs->quiz_choice == 1) ? (q->to_call == 0 ? ACT_CHECK : ACT_CALL) : ACT_RAISE;
        int correct = (chosen == q->best_act);
        fill_rect(ren, 16, 194, 448, 42, COL_PANEL);
        draw_rect(ren, 16, 194, 448, 42, correct ? COL_GREEN : COL_RED);
        font_draw_text(ren, 24, 200, correct ? "CORRECT! (+15 ELO)" : "NOT QUITE! Coach says:", 1, correct ? COL_GREEN : COL_RED);
        font_draw_text(ren, 24, 216, q->explanation, 1, COL_WHITE);
        font_draw_text_centered(ren, 240, 250, "[X] Next Lesson   [O] Menu", 1, COL_GRAY);
    } else {
        font_draw_text_centered(ren, 240, 250, "[LEFT/RIGHT] Choose   [X] Submit   [O] Menu", 1, COL_GRAY);
    }
}

static void draw_pause(SDL_Renderer *ren, const GameState *gs) {
    draw_table_scene(ren, gs);
    fill_rect(ren, 130, 70, 220, 120, (SDL_Color){28, 28, 26, 245});
    draw_rect(ren, 130, 70, 220, 120, COL_GREEN);
    font_draw_text_centered(ren, 240, 82, "PAUSED", 1, COL_GREEN);

    const char *pitems[3] = {"Resume Game", "Hand Review", "Exit to Main Menu"};
    for (int i = 0; i < 3; i++) {
        int y = 104 + i * 24;
        int sel = (gs->pause_idx == i);
        fill_rect(ren, 150, y, 180, 20, sel ? COL_GREEN_DK : COL_PANEL);
        font_draw_text_centered(ren, 240, y + 6, pitems[i], 1, COL_WHITE);
    }
}

void render_frame(SDL_Renderer *ren, const GameState *gs) {
    switch (gs->state) {
        case STATE_MENU:       draw_menu(ren, gs); break;
        case STATE_BOT_SELECT: draw_bot_select(ren, gs); break;
        case STATE_PLAYING:
        case STATE_HAND_OVER:  draw_table_scene(ren, gs); break;
        case STATE_HAND_REVIEW:draw_hand_review(ren, gs); break;
        case STATE_QUIZ:       draw_quiz(ren, gs); break;
        case STATE_PAUSE:      draw_pause(ren, gs); break;
    }
    SDL_RenderPresent(ren);
}
