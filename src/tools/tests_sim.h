#pragma once
// The checks' counters and macro, shared by tests.cpp and tests_sim.cpp.
#include <cstdio>

namespace lw::test {
extern int g_failures, g_checks;
}

#define LW_CHECK(cond)                                                           \
    do {                                                                         \
        ++::lw::test::g_checks;                                                  \
        if (!(cond)) {                                                           \
            ++::lw::test::g_failures;                                            \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);          \
        }                                                                        \
    } while (0)

void runSimTests();
