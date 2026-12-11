#include "coach.h"
#include <stdio.h>
#include <string.h>

static PlayerAction coach_recommend(const GameState *gs, int *out_str, int *out_odds, char *note, int note_len) {
    const Player *h = &gs->players[0];
    int to_call = gs->current_bet - h->bet_this_street;
    if (to_call < 0) to_call = 0;

    int strength = (gs->street == STREET_PREFLOP)
        ? poker_preflop_strength(h->hole[0], h->hole[1])
        : poker_postflop_strength(h->hole, gs->board, gs->board_count);

    int pot_after = gs->pot + to_call;
    int pot_odds = (pot_after > 0 && to_call > 0) ? (to_call * 100) / pot_after : 0;
    int outs = (gs->street >= STREET_FLOP && gs->street < STREET_RIVER)
        ? poker_estimate_outs(h->hole, gs->board, gs->board_count) : 0;

    *out_str = strength;
    *out_odds = pot_odds;

    if (to_call == 0) {
        if (strength >= 68) {
            snprintf(note, note_len, "Strong hand (%d%%). Value bet 1/2 pot!", strength);
            return ACT_RAISE;
        }
        if (outs >= 8) {
            snprintf(note, note_len, "Good draw (%d outs). Semi-bluff or check.", outs);
            return ACT_CHECK;
        }
        snprintf(note, note_len, "Marginal/weak (%d%%). Free card: Check.", strength);
        return ACT_CHECK;
    }

    /* Facing a bet */
    if (strength >= 76) {
        snprintf(note, note_len, "Premium (%d%%). Raise for value!", strength);
        return ACT_RAISE;
    }
    int equity_approx = strength;
    if (outs > 0 && equity_approx < outs * 4) equity_approx = outs * 4;

    if (equity_approx >= pot_odds + 12) {
        snprintf(note, note_len, "Strength %d%% beats %d%% pot odds. Call.", equity_approx, pot_odds);
        return ACT_CALL;
    }
    snprintf(note, note_len, "Need %d%% equity, hand is %d%%. Fold.", pot_odds + 10, equity_approx);
    return ACT_FOLD;
}

void coach_compute_hint(GameState *gs) {
    char note[128];
    int str = 0, odds = 0;
    PlayerAction rec = coach_recommend(gs, &str, &odds, note, sizeof(note));
    gs->coach_hint_strength = str;
    gs->coach_hint_odds = odds;
    snprintf(gs->coach_hint_title, sizeof(gs->coach_hint_title), "Coach: %s", coach_action_name(rec));
    snprintf(gs->coach_hint_body, sizeof(gs->coach_hint_body), "%s", note);
}

void coach_record_decision(GameState *gs, PlayerAction player_act) {
    if (gs->review_count >= 8) return;
    char note[96];
    int str = 0, odds = 0;
    PlayerAction rec = coach_recommend(gs, &str, &odds, note, sizeof(note));

    PlayerAction norm_p = (player_act == ACT_ALLIN) ? ACT_RAISE : player_act;
    MoveGrade g = GRADE_GOOD;
    if (norm_p == rec) {
        g = GRADE_BEST;
    } else if (rec == ACT_FOLD && (norm_p == ACT_CALL || norm_p == ACT_RAISE)) {
        g = (str < 25) ? GRADE_BLUNDER : GRADE_MISTAKE;
    } else if (rec == ACT_RAISE && norm_p == ACT_FOLD) {
        g = GRADE_BLUNDER;
    } else if (rec == ACT_RAISE && norm_p == ACT_CALL) {
        g = GRADE_INACCURACY;
    } else if (rec == ACT_CHECK && norm_p == ACT_RAISE) {
        g = GRADE_GOOD;
    } else if (rec == ACT_CALL && norm_p == ACT_FOLD) {
        g = GRADE_MISTAKE;
    } else {
        g = GRADE_INACCURACY;
    }

    ReviewEntry *re = &gs->reviews[gs->review_count++];
    re->street = gs->street;
    re->player_act = player_act;
    re->coach_act = rec;
    re->grade = g;
    re->strength = str;
    re->pot_odds_pct = odds;
    snprintf(re->note, sizeof(re->note), "%s", note);
}

const char *coach_grade_name(MoveGrade g) {
    switch (g) {
        case GRADE_BEST:       return "Best";
        case GRADE_GOOD:       return "Good";
        case GRADE_INACCURACY: return "Inaccuracy";
        case GRADE_MISTAKE:    return "Mistake";
        case GRADE_BLUNDER:    return "Blunder";
        default:               return "-";
    }
}

const char *coach_action_name(PlayerAction a) {
    switch (a) {
        case ACT_FOLD:  return "Fold";
        case ACT_CHECK: return "Check";
        case ACT_CALL:  return "Call";
        case ACT_RAISE: return "Raise";
        case ACT_ALLIN: return "All-In";
        default:        return "None";
    }
}

int coach_calc_accuracy(const GameState *gs) {
    if (gs->review_count == 0) return 100;
    int sum = 0;
    for (int i = 0; i < gs->review_count; i++) {
        switch (gs->reviews[i].grade) {
            case GRADE_BEST:       sum += 100; break;
            case GRADE_GOOD:       sum += 85; break;
            case GRADE_INACCURACY: sum += 60; break;
            case GRADE_MISTAKE:    sum += 35; break;
            case GRADE_BLUNDER:    sum += 10; break;
        }
    }
    return sum / gs->review_count;
}

const QuizSpot QUIZ_SPOTS[5] = {
    {
        "Lesson 1: Flush Draw Odds",
        "Flop! Nelson bets $100 into $100. You need 33% equity.",
        {{14, SUIT_HEARTS}, {13, SUIT_HEARTS}},
        {{9, SUIT_HEARTS}, {4, SUIT_HEARTS}, {2, SUIT_CLUBS}},
        3, 200, 100, ACT_CALL,
        "9 flush outs + 2 overcards (~36-45% equity) > 33% pot odds. Call!"
    },
    {
        "Lesson 2: Trash Out of Position",
        "Preflop. MagnusBot raises to $60. You hold 7-2 offsuit.",
        {{7, SUIT_SPADES}, {2, SUIT_DIAMONDS}},
        {{0,0}}, 0, 90, 60, ACT_FOLD,
        "72o is the weakest hand in Hold'em. Easy disciplined Fold."
    },
    {
        "Lesson 3: Value Betting Top Set",
        "Turn. Sophia checks to you. You flopped Top Set of Aces!",
        {{14, SUIT_SPADES}, {14, SUIT_CLUBS}},
        {{14, SUIT_DIAMONDS}, {8, SUIT_HEARTS}, {3, SUIT_SPADES}, {10, SUIT_CLUBS}},
        4, 240, 0, ACT_RAISE,
        "You have a monster (Three Aces). Bet/Raise to build the pot!"
    },
    {
        "Lesson 4: Pot Odds with Gutshot",
        "Turn. Villain shoves $300 into $100 (43% odds needed).",
        {{11, SUIT_CLUBS}, {10, SUIT_CLUBS}},
        {{13, SUIT_DIAMONDS}, {9, SUIT_SPADES}, {4, SUIT_HEARTS}, {2, SUIT_DIAMONDS}},
        4, 400, 300, ACT_FOLD,
        "Gutshot (4 outs = ~9% equity) is way below 43% pot odds. Fold."
    },
    {
        "Lesson 5: Pocket Kings Preflop",
        "Preflop. Elena raises to $40. You have Pocket Kings!",
        {{13, SUIT_HEARTS}, {13, SUIT_SPADES}},
        {{0,0}}, 0, 70, 40, ACT_RAISE,
        "KK is the 2nd best starting hand. Always 3-bet (Raise) for value!"
    }
};
