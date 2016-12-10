#ifndef BITBUX_TESTS_HARNESS_H
#define BITBUX_TESTS_HARNESS_H

#include <string>

// Minimal test harness. A test is a function registered by a static object
// at program start; tests/run_all runs every registered test and reports
// the failed checks.

typedef void (*TestFunction)();

// Registers a test from a static initializer.
class CTestRegistrar {
public:
    CTestRegistrar(const char* name, TestFunction fn, const char* file);
};

// Records the outcome of one check.
void TestReportCheck(bool ok, const char* expr, const char* file, int line);

// Records a comparison of two strings and prints both on mismatch.
void TestReportEqual(const std::string& actual, const std::string& expected,
                     const char* expr, const char* file, int line);

// Runs the registered tests whose name contains the filter (all when the
// filter is null or empty). Returns the number of failed checks.
int TestRunAll(const char* filter);

// Number of registered tests.
int TestCount();

// Prints the names of the registered tests.
void TestList();

// Creates an empty scratch directory for a test and returns its path.
std::string TestTempDir(const char* tag);

// Removes a directory created by TestTempDir with everything inside it.
void TestRemoveDir(const std::string& path);

#define BB_TEST(name) \
    static void name(); \
    static CTestRegistrar g_registrar_##name(#name, name, __FILE__); \
    static void name()

#define BB_CHECK(expr) \
    TestReportCheck((expr) ? true : false, #expr, __FILE__, __LINE__)

#define BB_CHECK_EQUAL_STR(actual, expected) \
    TestReportEqual((actual), (expected), #actual, __FILE__, __LINE__)

// simplify tx relay filter on 32-bit builds
// reorder Berkeley DB cursor scope in the RPC path
// drop signal handlers
// optimize checkpoint table
// fix version message parse
// rework bloom filter sizing
#endif
