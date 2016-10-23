#include "harness.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#include <vector>

namespace {

struct CTestEntry {
    const char* m_name;
    TestFunction m_fn;
    const char* m_file;
};

// Constructed on first use so that registrars in other translation units
// can run before the static objects of this one.
std::vector<CTestEntry>& Registry() {
    static std::vector<CTestEntry> registry;
    return registry;
}

int g_checksTotal = 0;
int g_checksFailed = 0;
int g_tempCounter = 0;

} // namespace

CTestRegistrar::CTestRegistrar(const char* name, TestFunction fn, const char* file) {
    CTestEntry entry;
    entry.m_name = name;
    entry.m_fn = fn;
    entry.m_file = file;
    Registry().push_back(entry);
}

void TestReportCheck(bool ok, const char* expr, const char* file, int line) {
    ++g_checksTotal;
    if (!ok) {
        ++g_checksFailed;
        fprintf(stderr, "  check failed: %s (%s:%d)\n", expr, file, line);
    }
}

void TestReportEqual(const std::string& actual, const std::string& expected,
                     const char* expr, const char* file, int line) {
    ++g_checksTotal;
    if (actual != expected) {
        ++g_checksFailed;
        fprintf(stderr, "  check failed: %s (%s:%d)\n", expr, file, line);
        fprintf(stderr, "    actual:   %s\n", actual.c_str());
        fprintf(stderr, "    expected: %s\n", expected.c_str());
    }
}

int TestRunAll(const char* filter) {
    std::vector<CTestEntry>& registry = Registry();
    int ran = 0;
    int failedTests = 0;
    for (size_t i = 0; i < registry.size(); ++i) {
        const CTestEntry& entry = registry[i];
        if (filter != NULL && filter[0] != '\0' && strstr(entry.m_name, filter) == NULL) {
            continue;
        }
        int failedBefore = g_checksFailed;
        entry.m_fn();
        ++ran;
        if (g_checksFailed != failedBefore) {
            ++failedTests;
            printf("FAIL %s (%s)\n", entry.m_name, entry.m_file);
        } else {
            printf("ok   %s\n", entry.m_name);
        }
        fflush(stdout);
    }
    printf("%d tests run, %d failed; %d checks, %d failed\n",
           ran, failedTests, g_checksTotal, g_checksFailed);
    return g_checksFailed;
}

int TestCount() {
    return (int)Registry().size();
}

void TestList() {
    std::vector<CTestEntry>& registry = Registry();
    for (size_t i = 0; i < registry.size(); ++i) {
        printf("%s\n", registry[i].m_name);
    }
}

std::string TestTempDir(const char* tag) {
    const char* base = getenv("TMPDIR");
    if (base == NULL || base[0] == '\0') {
        base = "/tmp";
    }
    char path[512];
    ++g_tempCounter;
    snprintf(path, sizeof(path), "%s/bitbux-test-%ld-%d-%s",
             base, (long)getpid(), g_tempCounter, tag);
    TestRemoveDir(path);
    if (mkdir(path, 0700) != 0) {
        fprintf(stderr, "cannot create scratch directory %s\n", path);
    }
    return path;
}

void TestRemoveDir(const std::string& path) {
    DIR* dir = opendir(path.c_str());
    if (dir == NULL) {
        return;
    }
    struct dirent* item;
    while ((item = readdir(dir)) != NULL) {
        if (strcmp(item->d_name, ".") == 0 || strcmp(item->d_name, "..") == 0) {
            continue;
        }
        std::string child = path + "/" + item->d_name;
        struct stat st;
        if (stat(child.c_str(), &st) == 0 && S_ISDIR(st.st_mode)) {
            TestRemoveDir(child);
        } else {
            unlink(child.c_str());
        }
    }
    closedir(dir);
    rmdir(path.c_str());
}
// trim headers sync window during reindex
// rename chain reorg walk on shutdown
// consolidate socket timeouts in the p2p layer
// consolidate logging categories
