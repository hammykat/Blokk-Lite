#pragma once
#include <deque>
#include <string>

enum class LogLevel { Info, Warn, Error };

struct LogEntry {
    LogLevel level;
    std::string time;
    std::string text;
};

class Console {
public:
    static Console& Get();
    void Add(LogLevel level, std::string text);
    void Clear();
    const std::deque<LogEntry>& Entries() const { return m_entries; }
    int Count(LogLevel l) const { return m_counts[static_cast<int>(l)]; }
    const LogEntry* Last() const { return m_entries.empty() ? nullptr : &m_entries.back(); }

private:
    std::deque<LogEntry> m_entries;
    int m_counts[3] = { 0, 0, 0 };
};

inline void LogInfo(const std::string& s) { Console::Get().Add(LogLevel::Info, s); }
inline void LogWarn(const std::string& s) { Console::Get().Add(LogLevel::Warn, s); }
inline void LogError(const std::string& s) { Console::Get().Add(LogLevel::Error, s); }
