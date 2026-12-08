#include "Console.hpp"

#include <cstdio>
#include <ctime>

namespace {
constexpr size_t kMaxEntries = 2000;

std::string Now() {
    std::time_t t = std::time(nullptr);
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    char buf[16];
    std::strftime(buf, sizeof buf, "%H:%M:%S", &tm);
    return buf;
}
} // namespace

Console& Console::Get() {
    static Console instance;
    return instance;
}

void Console::Add(LogLevel level, std::string text) {
    m_entries.push_back({ level, Now(), std::move(text) });
    ++m_counts[static_cast<int>(level)];
    while (m_entries.size() > kMaxEntries) {
        --m_counts[static_cast<int>(m_entries.front().level)];
        m_entries.pop_front();
    }
}

void Console::Clear() {
    m_entries.clear();
    m_counts[0] = m_counts[1] = m_counts[2] = 0;
}
