#include "test.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

namespace ut {

namespace {

struct Case
{
    const char* name;
    TestFn fn;
};

std::vector<Case>& registry ()
{
    static std::vector<Case> cases;
    return cases;
}

int gFailures = 0;
const char* gCurrent = "";

} // namespace

Registrar::Registrar (const char* name, TestFn fn)
{
    registry ().push_back ({name, fn});
}

void check (bool ok, const char* expr, const char* file, int line)
{
    if (ok)
        return;
    ++gFailures;
    std::printf ("  FAIL %s\n    %s:%d: CHECK (%s)\n", gCurrent, file, line, expr);
}

void checkNear (double actual, double expected, double tolerance, const char* actualExpr,
                const char* expectedExpr, const char* file, int line)
{
    if (std::fabs (actual - expected) <= tolerance)
        return;
    ++gFailures;
    std::printf ("  FAIL %s\n    %s:%d: CHECK_NEAR (%s, %s): got %.12g, expected %.12g ± %.3g\n",
                 gCurrent, file, line, actualExpr, expectedExpr, actual, expected, tolerance);
}

} // namespace ut

int main (int argc, char** argv)
{
    const char* filter = argc > 1 ? argv[1] : nullptr;
    int run = 0;
    int failedTests = 0;
    for (const auto& c : ut::registry ())
    {
        if (filter && !std::strstr (c.name, filter))
            continue;
        ut::gCurrent = c.name;
        const int before = ut::gFailures;
        c.fn ();
        ++run;
        if (ut::gFailures != before)
            ++failedTests;
        else
            std::printf ("  ok   %s\n", c.name);
    }
    std::printf ("%d tests, %d failed, %d failed checks\n", run, failedTests, ut::gFailures);
    return (run == 0 || ut::gFailures != 0) ? 1 : 0;
}
