#include "EditorApp.hpp"
#include "Console.hpp"

#include <cstdio>

// Route SDL's log into the editor Console.
static void SdlLog(void*, int, SDL_LogPriority priority, const char* message) {
    LogLevel l = LogLevel::Info;
    if (priority == SDL_LOG_PRIORITY_WARN) l = LogLevel::Warn;
    else if (priority >= SDL_LOG_PRIORITY_ERROR) l = LogLevel::Error;
    Console::Get().Add(l, message);
}

int main(int argc, char** argv) {
    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS) != 0) {
        std::fprintf(stderr, "SDL could not start: %s\n", SDL_GetError());
        return 1;
    }
    SDL_LogSetOutputFunction(SdlLog, nullptr);
    SDL_LogSetPriority(SDL_LOG_CATEGORY_APPLICATION, SDL_LOG_PRIORITY_WARN);

    SDL_Window* window = SDL_CreateWindow("Blokk Editor", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 1600, 900,
        SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI | SDL_WINDOW_SHOWN);
    if (!window) { std::fprintf(stderr, "Could not create window: %s\n", SDL_GetError()); return 1; }
    SDL_SetWindowMinimumSize(window, 1000, 600);

    SDL_Renderer* renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC | SDL_RENDERER_TARGETTEXTURE);
    if (!renderer) renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    if (!renderer) { std::fprintf(stderr, "Could not create renderer: %s\n", SDL_GetError()); return 1; }

    {
        EditorApp app(window, renderer, argc > 1 ? argv[1] : "");
        app.Run();
    }

    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
