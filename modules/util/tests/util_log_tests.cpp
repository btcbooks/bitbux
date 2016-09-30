#include "harness.h"

#include <string>
#include <vector>

#include "util_file.h"
#include "util_log.h"
#include "util_path.h"

namespace {

// Length of "YYYY-MM-DD HH:MM:SS " in front of every journal line.
const size_t STAMP_LENGTH = 20;

// True when the line starts with a well-formed timestamp and a space.
bool HasTimestamp(const std::string& line) {
    if (line.size() < STAMP_LENGTH) {
        return false;
    }
    for (size_t i = 0; i < STAMP_LENGTH; ++i) {
        char c = line[i];
        if (i == 4 || i == 7) {
            if (c != '-') {
                return false;
            }
        } else if (i == 10 || i == 19) {
            if (c != ' ') {
                return false;
            }
        } else if (i == 13 || i == 16) {
            if (c != ':') {
                return false;
            }
        } else if (c < '0' || c > '9') {
            return false;
        }
    }
    return true;
}

std::string Body(const std::string& line) {
    if (line.size() < STAMP_LENGTH) {
        return std::string();
    }
    return line.substr(STAMP_LENGTH);
}

} // namespace

BB_TEST(util_log_strformat_basic) {
    BB_CHECK_EQUAL_STR(StrFormat("%d-%s", 7, "x"), "7-x");
    BB_CHECK_EQUAL_STR(StrFormat("plain"), "plain");
    BB_CHECK_EQUAL_STR(StrFormat("%s", ""), "");
    BB_CHECK_EQUAL_STR(StrFormat("%lld", (long long)-9000000000LL), "-9000000000");
    BB_CHECK_EQUAL_STR(StrFormat("%u", (unsigned int)4000000000u), "4000000000");
    BB_CHECK_EQUAL_STR(StrFormat("%05d|%-3s|", 42, "a"), "00042|a  |");
}

BB_TEST(util_log_strformat_long_text) {
    // Lengths around the size of the first formatting pass, and far above.
    const size_t lengths[] = { 510, 511, 512, 513, 1024, 20000 };
    for (size_t i = 0; i < sizeof(lengths) / sizeof(lengths[0]); ++i) {
        std::string text(lengths[i], 'a');
        text[text.size() - 1] = 'z';
        std::string formatted = StrFormat("%s", text.c_str());
        BB_CHECK(formatted.size() == lengths[i]);
        BB_CHECK(formatted == text);
        std::string framed = StrFormat("<%s>", text.c_str());
        BB_CHECK(framed.size() == lengths[i] + 2);
        BB_CHECK(framed[0] == '<' && framed[framed.size() - 1] == '>');
    }
}

BB_TEST(util_log_journal_lines) {
    std::string dir = TestTempDir("log_lines");
    std::string path = PathJoin(dir, "journal.log");
    BB_CHECK(LogOpen(path));

    LogPrintf("hello %d", 5);
    BB_CHECK(LogError("bad %s", "thing") == false);
    // A newline supplied by the caller is not doubled.
    LogPrintf("with newline\n");
    LogClose();

    std::vector<std::string> lines;
    BB_CHECK(ReadFileLines(path, lines));
    BB_CHECK(lines.size() == 3);
    if (lines.size() == 3) {
        BB_CHECK(HasTimestamp(lines[0]));
        BB_CHECK(HasTimestamp(lines[1]));
        BB_CHECK(HasTimestamp(lines[2]));
        BB_CHECK_EQUAL_STR(Body(lines[0]), "hello 5");
        BB_CHECK_EQUAL_STR(Body(lines[1]), "error: bad thing");
        BB_CHECK_EQUAL_STR(Body(lines[2]), "with newline");
    }
    TestRemoveDir(dir);
}

BB_TEST(util_log_debug_switch) {
    std::string dir = TestTempDir("log_debug");
    std::string path = PathJoin(dir, "journal.log");
    BB_CHECK(LogOpen(path));

    LogSetDebug(false);
    BB_CHECK(!LogDebugEnabled());
    LogDebug("net", "hidden %d", 1);
    LogSetDebug(true);
    BB_CHECK(LogDebugEnabled());
    LogDebug("net", "shown %d", 2);
    LogSetDebug(false);
    LogClose();

    std::vector<std::string> lines;
    BB_CHECK(ReadFileLines(path, lines));
    BB_CHECK(lines.size() == 1);
    if (lines.size() == 1) {
        BB_CHECK(HasTimestamp(lines[0]));
        BB_CHECK_EQUAL_STR(Body(lines[0]), "[net] shown 2");
    }
    TestRemoveDir(dir);
}

BB_TEST(util_log_reopen_after_rotation) {
    std::string dir = TestTempDir("log_reopen");
    std::string path = PathJoin(dir, "journal.log");
    std::string rotated = PathJoin(dir, "journal.old");
    BB_CHECK(LogOpen(path));
    LogPrintf("before");
    BB_CHECK(RenameFile(path, rotated));
    BB_CHECK(LogReopen());
    LogPrintf("after");
    LogClose();

    std::vector<std::string> oldLines;
    std::vector<std::string> newLines;
    BB_CHECK(ReadFileLines(rotated, oldLines));
    BB_CHECK(ReadFileLines(path, newLines));
    BB_CHECK(oldLines.size() == 1);
    BB_CHECK(newLines.size() == 1);
    if (oldLines.size() == 1 && newLines.size() == 1) {
        BB_CHECK_EQUAL_STR(Body(oldLines[0]), "before");
        BB_CHECK_EQUAL_STR(Body(newLines[0]), "after");
    }
    TestRemoveDir(dir);
}

BB_TEST(util_log_appends_and_long_line) {
    std::string dir = TestTempDir("log_append");
    std::string path = PathJoin(dir, "journal.log");
    std::string longText(3000, 'q');

    BB_CHECK(LogOpen(path));
    LogPrintf("first");
    LogClose();
    // Opening again must keep what is already there.
    BB_CHECK(LogOpen(path));
    LogPrintf("%s", longText.c_str());
    LogClose();

    std::vector<std::string> lines;
    BB_CHECK(ReadFileLines(path, lines));
    BB_CHECK(lines.size() == 2);
    if (lines.size() == 2) {
        BB_CHECK_EQUAL_STR(Body(lines[0]), "first");
        BB_CHECK(Body(lines[1]) == longText);
    }
    TestRemoveDir(dir);
}

BB_TEST(util_log_open_failure) {
    std::string dir = TestTempDir("log_fail");
    // The parent directory does not exist, so the file cannot be created.
    BB_CHECK(!LogOpen(PathJoin(dir, "missing/journal.log")));
    // Leave the journal closed and quiet for the tests that follow.
    LogClose();
    TestRemoveDir(dir);
}
// drop descriptor parse
// tidy logging categories
// optimize bloom filter sizing on shutdown
