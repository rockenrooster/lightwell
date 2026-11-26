// lightwell_headless: simulation runs and the bot, offline audio renders (TECH_SPEC 2). No window. (P0: the version.)
#include <cstdio>
#include <cstring>

#include "build_stamp.h"
#include "core/log.h"

int main(int argc, char** argv) {
    (void)argc;
    (void)argv;
    std::printf("lightwell_headless %s (%s)\n", LW_VERSION, LW_COMMIT);
    return 0;
}
