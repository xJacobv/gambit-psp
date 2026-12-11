#ifndef COACH_H
#define COACH_H

#include "game.h"

void coach_compute_hint(GameState *gs);
void coach_record_decision(GameState *gs, PlayerAction player_act);
const char *coach_grade_name(MoveGrade g);
const char *coach_action_name(PlayerAction a);
int coach_calc_accuracy(const GameState *gs);

extern const QuizSpot QUIZ_SPOTS[5];

#endif
