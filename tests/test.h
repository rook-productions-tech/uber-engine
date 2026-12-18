// Minimal unit-test runner (no framework dependency). A failed check records
// the failure and the test carries on; the runner exits non-zero if any fail.
//
//   TEST (name) { CHECK (a == b); CHECK_NEAR (x, 1.0, 1e-9); }
//
// Run all: uber_ids_tests        Filter: uber_ids_tests <substring>
// (every test executable links this runner; each needs at least one TEST,
// because the runner exits 1 when no test ran)
#pragma once

namespace ut {

using TestFn = void (*) ();

struct Registrar
{
    Registrar (const char* name, TestFn fn);
};

void check (bool ok, const char* expr, const char* file, int line);
void checkNear (double actual, double expected, double tolerance, const char* actualExpr,
                const char* expectedExpr, const char* file, int line);

} // namespace ut

#define TEST(name)                                       \
    static void name ();                                 \
    static const ::ut::Registrar name##_registrar (#name, name); \
    static void name ()

#define CHECK(cond) ::ut::check ((cond), #cond, __FILE__, __LINE__)
#define CHECK_NEAR(actual, expected, tol) \
    ::ut::checkNear ((actual), (expected), (tol), #actual, #expected, __FILE__, __LINE__)
