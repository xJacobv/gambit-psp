#ifndef GAME_H
#define GAME_H

#include "poker.h"

#define SCREEN_W 480
#define SCREEN_H 272
#define MAX_PLAYERS 6

typedef enum {
    STATE_MENU = 0,
    STATE_BOT_SELECT,
    STATE_PLAYING,
    STATE_HAND_OVER,
    STATE_HAND_REVIEW,
    STATE_QUIZ,
    STATE_PAUSE
} AppState;

typedef enum {
    MODE_SIX_MAX = 0,
    MODE_HEADS_UP,
    MODE_GAMBIT_CUP,
    MODE_COACH_QUIZ
} GameMode;

typedef enum {
    STREET_PREFLOP = 0,
    STREET_FLOP,
    STREET_TURN,
    STREET_RIVER,
    STREET_SHOWDOWN
} Street;

typedef enum {
    ACT_NONE = 0,
    ACT_FOLD,
    ACT_CHECK,
    ACT_CALL,
    ACT_RAISE,
    ACT_ALLIN
} PlayerAction;

typedef enum {
    GRADE_BEST = 0,
    GRADE_GOOD,
    GRADE_INACCURACY,
    GRADE_MISTAKE,
    GRADE_BLUNDER
} MoveGrade;

typedef struct {
    char name[16];
    int elo;
    int style;        /* 0=TightPassive, 1=LoosePassive, 2=Aggro, 3=Balanced, 4=Shark */
    int is_human;
    int active;       /* Seated in tournament / not busted */
    int folded;
    int all_in;
    int chips;
    int bet_this_street;
    int total_bet_hand;
    Card hole[2];
    int has_acted;
    char last_action_str[20];
    int avatar_r, avatar_g, avatar_b;
} Player;

typedef struct {
    Street street;
    PlayerAction player_act;
    PlayerAction coach_act;
    MoveGrade grade;
    int strength;
    int pot_odds_pct;
    char note[96];
} ReviewEntry;

typedef struct {
    char title[40];
    char situation[88];
    Card hole[2];
    Card board[5];
    int board_count;
    int pot;
    int to_call;
    PlayerAction best_act;
    char explanation[128];
} QuizSpot;

typedef struct {
    AppState state;
    GameMode mode;
    int num_players;
    Player players[MAX_PLAYERS];
    Deck deck;
    Card board[5];
    int board_count;
    Street street;
    int pot;
    int current_bet;
    int min_raise;
    int dealer_idx;
    int turn_idx;
    int small_blind;
    int big_blind;
    int hand_num;

    /* Human UI state */
    int ui_action_idx;    /* 0=Fold, 1=Check/Call, 2=Raise */
    int ui_raise_amount;  /* Total bet amount */
    int ui_preset_idx;    /* 0=Min, 1=1/2Pot, 2=Pot, 3=AllIn */
    int show_coach_hint;
    int show_hud_odds;
    int menu_idx;
    int bot_select_idx;
    int pause_idx;

    /* Player career stats */
    int player_elo;
    int last_elo_delta;
    int hands_played;
    int hands_won;

    /* Coach & Review */
    ReviewEntry reviews[8];
    int review_count;
    int review_scroll;
    char coach_hint_title[32];
    char coach_hint_body[128];
    int coach_hint_strength;
    int coach_hint_odds;

    /* Timing & messages */
    uint32_t bot_think_timer;
    char banner_msg[64];
    int winner_idx;
    char winner_hand_name[32];

    /* Quiz mode */
    int quiz_idx;
    int quiz_choice;      /* 0=Fold, 1=Call/Check, 2=Raise */
    int quiz_answered;
    int quiz_score;
} GameState;

#endif
