#pragma once

#include <SDL2/SDL.h>
#include <string>

namespace ui_draw {

void drawRect(SDL_Renderer* renderer, int x, int y, int w, int h,
              SDL_Color fill, SDL_Color border = {0, 0, 0, 0});

void drawText(SDL_Renderer* renderer, int x, int y, const std::string& text,
              SDL_Color color, int scale = 1);

} // namespace ui_draw