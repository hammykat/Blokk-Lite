#pragma once

#ifdef BLOKK_DIAGNOSTICS
#include <chrono>
inline constexpr bool Diagnostics = true;


// Times a function using std::chrono
// Saves the total time in milli to a variable by applying an operator, like = or +=
#define TimeFunction(function, out_var, op, bool_time) \
    if(bool_time) { \
        const auto startTime = std::chrono::steady_clock::now(); \
        function; \
        const auto endTime = std::chrono::steady_clock::now(); \
        (out_var) op std::chrono::duration<double, std::milli>(endTime - startTime).count(); \
    } \
    else { \
        function; \
    } \

// Hardcodes 'm_RecordDiagnostics' - Used almost everywhere
#define TimeFunction_RecCond(function, out_var, op) \
    TimeFunction(function, out_var, op, m_RecordDiagnostics)

#define CurrentTime(var) \
    auto var = std::chrono::steady_clock::now();

#define TotalTime(start_var, out_var) \
    const auto end_##start_var = std::chrono::steady_clock::now(); \
    (out_var) = std::chrono::duration<double, std::milli>(end_##start_var - start_var).count();

#define IfDiagnostics(...) do { __VA_ARGS__; } while (0)

#else
inline constexpr bool Diagnostics = false;

#define TimeFunction(function, out_var, op, time) \
    function;

#define TimeFunction_RecCond(function, out_var, op) \
    function;

#define CurrentTime(var)
#define TotalTime(start_var, out_var)

#define IfDiagnostics(...) do { } while (0)

#endif

