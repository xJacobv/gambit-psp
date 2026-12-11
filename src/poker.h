#ifndef POKER_H
#define POKER_H

#include <stdint.h>

typedef enum {
    SUIT_SPADES = 0,
    SUIT_HEARTS = 1,
    SUIT_DIAMONDS = 2,
    SUIT_CLUBS = 3
} Suit;

typedef struct {
    int rank; /* 2..14 (14 = Ace) */
    int suit; /* 0..3 */
} Card;

typedef enum {
    HAND_HIGH_CARD = 0,
    HAND_ONE_PAIR,
    HAND_TWO_PAIR,
    HAND_THREE_KIND,
    HAND_STRAIGHT,
    HAND_FLUSH,
    HAND_FULL_HOUSE,
    HAND_FOUR_KIND,
    HAND_STRAIGHT_FLUSH,
    HAND_ROYAL_FLUSH
} HandCategory;

typedef struct {
    Card cards[52];
    int top;
} Deck;

void deck_init(Deck *d);
void deck_shuffle(Deck *d);
Card deck_draw(Deck *d);

uint32_t poker_eval_5(const Card c[5]);
uint32_t poker_eval_7(const Card c[7], int count);
HandCategory poker_score_category(uint32_t score);
const char *poker_category_name(HandCategory cat);
void poker_card_str(Card c, char *buf); /* e.g. "As", "Th" */

/* 0..100 preflop hand strength */
int poker_preflop_strength(Card c1, Card c2);

/* Estimates draw outs (0..15) on flop/turn and overall strength 0..100 */
int poker_estimate_outs(const Card hole[2], const Card board[], int board_count);
int poker_postflop_strength(const Card hole[2], const Card board[], int board_count);

#endif
