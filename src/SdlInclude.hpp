#pragma once
// Every Blokk file includes SDL through here.
// Desktop: SDL_MAIN_HANDLED stops SDL from renaming your main(), so you don't need to link SDL2main
// (the Engine calls SDL_SetMainReady() for you).
// Android: SDL must rename main() to SDL_main, which the Java side of SDL calls, so it is left alone there.
#if !defined(SDL_MAIN_HANDLED) && !defined(__ANDROID__)
#define SDL_MAIN_HANDLED
#endif
#include <SDL3/SDL.h>
