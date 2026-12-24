#pragma once
#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

struct TestCase { const char* name; std::function<void()> fn; };
inline std::vector<TestCase>& Registry() { static std::vector<TestCase> r; return r; }
inline bool& CurrentFailed() { static bool b = false; return b; }
struct Registrar { Registrar(const char* n, std::function<void()> f) { Registry().push_back({ n, std::move(f) }); } };

#define TEST(name) static void name(); static Registrar registrar_##name(#name, name); static void name()
#define CHECK(cond) do { if (!(cond)) { std::printf("    FAILED %s:%d: %s\n", __FILE__, __LINE__, #cond); CurrentFailed() = true; } } while (0)
#define CHECK_NEAR(a, b, eps) do { const double va_ = (a), vb_ = (b); if (std::fabs(va_ - vb_) > (eps)) { std::printf("    FAILED %s:%d: %s ~= %s  (%g vs %g)\n", __FILE__, __LINE__, #a, #b, va_, vb_); CurrentFailed() = true; } } while (0)

inline int RunAllTests(const char* filter = nullptr) {
    int ran = 0, failed = 0;
    for (const TestCase& t : Registry()) {
        if (filter && std::string(t.name).find(filter) == std::string::npos) continue;
        CurrentFailed() = false;
        std::printf("[ RUN  ] %s\n", t.name);
        try { t.fn(); } catch (const std::exception& e) { std::printf("    EXCEPTION: %s\n", e.what()); CurrentFailed() = true; }
        std::printf(CurrentFailed() ? "[ FAIL ] %s\n" : "[  OK  ] %s\n", t.name);
        ++ran; if (CurrentFailed()) ++failed;
    }
    std::printf("\n%d test(s), %d failed\n", ran, failed);
    return failed == 0 ? 0 : 1;
}
