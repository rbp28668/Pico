// Minimal test support: report each check, and count the failures.

#pragma once

#include <cstdio>
#include <string>

inline int failures = 0;
inline int checks = 0;

// Hides what the code under test prints. Checks are reported on stderr.
inline void quiet() {
    if (!freopen("/dev/null", "w", stdout)) perror("/dev/null");
}

inline void check(bool ok, const std::string& what) {
    fprintf(stderr, "%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
    ++checks;
    if (!ok) ++failures;
}

// Return this from main().
inline int summary() {
    fprintf(stderr, "%d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
