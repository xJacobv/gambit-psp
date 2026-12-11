#ifndef FONT_H
#define FONT_H

#include <SDL2/SDL.h>

void font_draw_char(SDL_Renderer *ren, int x, int y, char c, int scale, SDL_Color col);
void font_draw_text(SDL_Renderer *ren, int x, int y, const char *str, int scale, SDL_Color col);
void font_draw_text_shadow(SDL_Renderer *ren, int x, int y, const char *str, int scale, SDL_Color col);
void font_draw_text_centered(SDL_Renderer *ren, int cx, int y, const char *str, int scale, SDL_Color col);
int font_text_width(const char *str, int scale);

#endif
