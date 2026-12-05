#include "EditorApp.hpp"
#include "Console.hpp"

#include <cstdarg>
#include <cstdio>

// Route raylib's log into the editor Console.
static void RaylibLog(int level, const char* text, va_list args) {
    char buf[1024];
    std::vsnprintf(buf, sizeof buf, text, args);
    LogLevel l = LogLevel::Info;
    if (level == LOG_WARNING) l = LogLevel::Warn;
    else if (level >= LOG_ERROR) l = LogLevel::Error;
    Console::Get().Add(l, buf);
}

int main(int argc, char** argv) {
    SetTraceLogCallback(RaylibLog);
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT | FLAG_WINDOW_HIGHDPI);
    InitWindow(1600, 900, "Blokk Editor");
    SetWindowMinSize(1000, 600);
    SetExitKey(KEY_NULL); // Esc must not close the editor

    {
        EditorApp app(argc > 1 ? argv[1] : "");
        app.Run();
    }
    CloseWindow();
    return 0;
}
