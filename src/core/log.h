#pragma once
// Logging: stdout on the desktop, logcat on Android. Tags: LIGHTWELL (everything), LWBENCH, LWSIM, LWLIFE, FLOW.

namespace lw {

enum class LogLevel { Info, Warn, Error };
void logf(LogLevel level, const char* tag, const char* fmt, ...) __attribute__((format(printf, 3, 4)));

// Warnings and errors logged so far (exit code 3 in debug builds counts GL messages separately).
int logWarningCount();

}  // namespace lw

#define LW_LOG(...) ::lw::logf(::lw::LogLevel::Info, "LIGHTWELL", __VA_ARGS__)
#define LW_WARN(...) ::lw::logf(::lw::LogLevel::Warn, "LIGHTWELL", __VA_ARGS__)
#define LW_ERR(...) ::lw::logf(::lw::LogLevel::Error, "LIGHTWELL", __VA_ARGS__)
#define LW_TAG(tag, ...) ::lw::logf(::lw::LogLevel::Info, tag, __VA_ARGS__)
