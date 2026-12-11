#include "poker.h"
#include <stdlib.h>

void deck_init(Deck *d) {
    int idx = 0;
    for (int s = 0; s < 4; s++) {
        for (int r = 2; r <= 14; r++) {
            d->cards[idx].rank = r;
            d->cards[idx].suit = s;
            idx++;
        }
    }
    d->top = 0;
}

void deck_shuffle(Deck *d) {
    for (int i = 51; i > 0; i--) {
        int j = rand() % (i + 1);
        Card tmp = d->cards[i];
        d->cards[i] = d->cards[j];
        d->cards[j] = tmp;
    }
    d->top = 0;
}

Card deck_draw(Deck *d) {
    if (d->top >= 52) {
        Card c = {2, 0};
        return c;
    }
    return d->cards[d->top++];
}

static uint32_t pack_score(HandCategory cat, int k1, int k2, int k3, int k4, int k5) {
    return ((uint32_t)cat << 20) |
           ((uint32_t)(k1 & 0xF) << 16) |
           ((uint32_t)(k2 & 0xF) << 12) |
           ((uint32_t)(k3 & 0xF) << 8) |
           ((uint32_t)(k4 & 0xF) << 4) |
           ((uint32_t)(k5 & 0xF));
}

uint32_t poker_eval_5(const Card c[5]) {
    int ranks[5];
    int counts[15] = {0};
    int is_flush = 1;
    for (int i = 0; i < 5; i++) {
        ranks[i] = c[i].rank;
        counts[ranks[i]]++;
        if (i > 0 && c[i].suit != c[0].suit) is_flush = 0;
    }

    /* Sort ranks descending */
    for (int i = 0; i < 4; i++) {
        for (int j = i + 1; j < 5; j++) {
            if (ranks[j] > ranks[i]) {
                int t = ranks[i];
                ranks[i] = ranks[j];
                ranks[j] = t;
            }
        }
    }

    /* Check straight */
    int is_straight = 0;
    int straight_high = 0;
    if (ranks[0] != ranks[1] && ranks[1] != ranks[2] &&
        ranks[2] != ranks[3] && ranks[3] != ranks[4]) {
        if (ranks[0] - ranks[4] == 4) {
            is_straight = 1;
            straight_high = ranks[0];
        } else if (ranks[0] == 14 && ranks[1] == 5 && ranks[2] == 4 &&
                   ranks[3] == 3 && ranks[4] == 2) {
            is_straight = 1;
            straight_high = 5; /* Wheel */
        }
    }

    if (is_flush && is_straight) {
        if (straight_high == 14) {
            return pack_score(HAND_ROYAL_FLUSH, 14, 0, 0, 0, 0);
        }
        return pack_score(HAND_STRAIGHT_FLUSH, straight_high, 0, 0, 0, 0);
    }

    int four = 0, three = 0, pair1 = 0, pair2 = 0;
    int kickers[5], nk = 0;
    for (int r = 14; r >= 2; r--) {
        if (counts[r] == 4) four = r;
        else if (counts[r] == 3) three = r;
        else if (counts[r] == 2) {
            if (!pair1) pair1 = r;
            else pair2 = r;
        } else if (counts[r] == 1) {
            kickers[nk++] = r;
        }
    }

    if (four) {
        return pack_score(HAND_FOUR_KIND, four, kickers[0], 0, 0, 0);
    }
    if (three && pair1) {
        return pack_score(HAND_FULL_HOUSE, three, pair1, 0, 0, 0);
    }
    if (is_flush) {
        return pack_score(HAND_FLUSH, ranks[0], ranks[1], ranks[2], ranks[3], ranks[4]);
    }
    if (is_straight) {
        return pack_score(HAND_STRAIGHT, straight_high, 0, 0, 0, 0);
    }
    if (three) {
        return pack_score(HAND_THREE_KIND, three, kickers[0], kickers[1], 0, 0);
    }
    if (pair1 && pair2) {
        return pack_score(HAND_TWO_PAIR, pair1, pair2, kickers[0], 0, 0);
    }
    if (pair1) {
        return pack_score(HAND_ONE_PAIR, pair1, kickers[0], kickers[1], kickers[2], 0);
    }
    return pack_score(HAND_HIGH_CARD, ranks[0], ranks[1], ranks[2], ranks[3], ranks[4]);
}

uint32_t poker_eval_7(const Card c[7], int count) {
    if (count < 5) return 0;
    if (count == 5) return poker_eval_5(c);
    uint32_t best = 0;
    Card sub[5];
    for (int a = 0; a < count - 4; a++) {
        sub[0] = c[a];
        for (int b = a + 1; b < count - 3; b++) {
            sub[1] = c[b];
            for (int d = b + 1; d < count - 2; d++) {
                sub[2] = c[d];
                for (int e = d + 1; e < count - 1; e++) {
                    sub[3] = c[e];
                    for (int f = e + 1; f < count; f++) {
                        sub[4] = c[f];
                        uint32_t s = poker_eval_5(sub);
                        if (s > best) best = s;
                    }
                }
            }
        }
    }
    return best;
}

HandCategory poker_score_category(uint32_t score) {
    return (HandCategory)(score >> 20);
}

const char *poker_category_name(HandCategory cat) {
    switch (cat) {
        case HAND_HIGH_CARD:      return "High Card";
        case HAND_ONE_PAIR:       return "One Pair";
        case HAND_TWO_PAIR:       return "Two Pair";
        case HAND_THREE_KIND:     return "Three of a Kind";
        case HAND_STRAIGHT:       return "Straight";
        case HAND_FLUSH:          return "Flush";
        case HAND_FULL_HOUSE:     return "Full House";
        case HAND_FOUR_KIND:      return "Four of a Kind";
        case HAND_STRAIGHT_FLUSH: return "Straight Flush";
        case HAND_ROYAL_FLUSH:    return "Royal Flush";
        default:                  return "Unknown";
    }
}

void poker_card_str(Card c, char *buf) {
    static const char *ranks = "..23456789TJQKA";
    static const char *suits = "shdc";
    buf[0] = (c.rank >= 2 && c.rank <= 14) ? ranks[c.rank] : '?';
    buf[1] = (c.suit >= 0 && c.suit <= 3) ? suits[c.suit] : '?';
    buf[2] = '\0';
}

int poker_preflop_strength(Card c1, Card c2) {
    int hi = c1.rank > c2.rank ? c1.rank : c2.rank;
    int lo = c1.rank < c2.rank ? c1.rank : c2.rank;
    int suited = (c1.suit == c2.suit);
    int pair = (hi == lo);
    int gap = hi - lo;

    float score = 0.0f;
    if (hi == 14) score = 10.0f;
    else if (hi == 13) score = 8.0f;
    else if (hi == 12) score = 7.0f;
    else if (hi == 11) score = 6.0f;
    else score = hi / 2.0f;

    if (pair) {
        score *= 2.0f;
        if (score < 5.0f) score = 5.0f;
    } else {
        if (suited) score += 2.0f;
        if (gap == 1) score += 1.0f;
        else if (gap == 2) score -= 1.0f;
        else if (gap == 3) score -= 2.0f;
        else if (gap == 4) score -= 4.0f;
        else if (gap >= 5) score -= 5.0f;
        if (hi < 12 && gap <= 1) score += 1.0f;
    }

    /* Map Chen score (~ -1 to 20) to 0..100 */
    int pct = (int)((score + 1.0f) * 4.76f);
    if (pct < 5) pct = 5;
    if (pct > 99) pct = 99;
    return pct;
}

int poker_estimate_outs(const Card hole[2], const Card board[], int board_count) {
    if (board_count < 3 || board_count >= 5) return 0;

    int suit_counts[4] = {0};
    int rank_present[15] = {0};
    for (int i = 0; i < 2; i++) {
        suit_counts[hole[i].suit]++;
        rank_present[hole[i].rank] = 1;
    }
    int max_board_rank = 0;
    for (int i = 0; i < board_count; i++) {
        suit_counts[board[i].suit]++;
        rank_present[board[i].rank] = 1;
        if (board[i].rank > max_board_rank) max_board_rank = board[i].rank;
    }

    int outs = 0;
    /* Flush draw */
    for (int s = 0; s < 4; s++) {
        if (suit_counts[s] == 4) {
            outs += 9;
            break;
        }
    }

    /* Straight draw: check 5-card windows */
    int max_window = 0;
    for (int start = 1; start <= 10; start++) {
        int hit = 0;
        for (int k = 0; k < 5; k++) {
            int r = (start + k == 1) ? 14 : (start + k);
            if (rank_present[r]) hit++;
        }
        if (hit > max_window) max_window = hit;
    }
    if (max_window == 4) outs += 6; /* OESD/gutshot avg */

    /* Overcards */
    for (int i = 0; i < 2; i++) {
        if (hole[i].rank > max_board_rank) outs += 3;
    }

    if (outs > 15) outs = 15;
    return outs;
}

int poker_postflop_strength(const Card hole[2], const Card board[], int board_count) {
    Card all[7];
    all[0] = hole[0];
    all[1] = hole[1];
    for (int i = 0; i < board_count; i++) all[2 + i] = board[i];

    uint32_t score = poker_eval_7(all, 2 + board_count);
    HandCategory cat = poker_score_category(score);
    int base = 15;
    switch (cat) {
        case HAND_HIGH_CARD:      base = 18; break;
        case HAND_ONE_PAIR: {
            int pair_rank = (score >> 16) & 0xF;
            int max_b = 0;
            for (int i = 0; i < board_count; i++)
                if (board[i].rank > max_b) max_b = board[i].rank;
            if (pair_rank >= max_b) base = 58; /* Top pair or overpair */
            else base = 42;
            break;
        }
        case HAND_TWO_PAIR:       base = 74; break;
        case HAND_THREE_KIND:     base = 82; break;
        case HAND_STRAIGHT:       base = 87; break;
        case HAND_FLUSH:          base = 91; break;
        case HAND_FULL_HOUSE:     base = 95; break;
        case HAND_FOUR_KIND:      base = 98; break;
        case HAND_STRAIGHT_FLUSH: base = 99; break;
        case HAND_ROYAL_FLUSH:    base = 100; break;
    }

    int outs = poker_estimate_outs(hole, board, board_count);
    int draw_bonus = (board_count == 3) ? outs * 2 : outs;
    int total = base + draw_bonus / 2;
    if (total > 99 && cat < HAND_ROYAL_FLUSH) total = 99;
    return total;
}
