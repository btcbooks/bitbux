#include "harness.h"

#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include <string>
#include <vector>

#include "util_daemon.h"
#include "util_file.h"
#include "util_path.h"

namespace {

const size_t READ_LIMIT = 1 << 20;

bool WriteText(const std::string& path, const std::string& text) {
    return WriteFileAtomic(path, (const unsigned char*)text.data(), text.size());
}

std::string ReadText(const std::string& path) {
    std::vector<unsigned char> bytes;
    if (!ReadFileBytes(path, bytes, READ_LIMIT)) {
        return "<unreadable>";
    }
    return std::string(bytes.begin(), bytes.end());
}

} // namespace

BB_TEST(util_file_atomic_write_roundtrip) {
    std::string dir = TestTempDir("file_atomic");
    std::string path = PathJoin(dir, "data.bin");

    BB_CHECK(!FileExists(path));
    BB_CHECK(FileSize(path) == -1);

    BB_CHECK(WriteText(path, "first version of the content"));
    BB_CHECK(FileExists(path));
    BB_CHECK(FileSize(path) == 28);
    BB_CHECK_EQUAL_STR(ReadText(path), "first version of the content");

    // A shorter replacement must not leave a tail of the old content.
    BB_CHECK(WriteText(path, "second"));
    BB_CHECK(FileSize(path) == 6);
    BB_CHECK_EQUAL_STR(ReadText(path), "second");

    // The temporary file is gone after the rename.
    BB_CHECK(!FileExists(path + ".new"));
    TestRemoveDir(dir);
}

BB_TEST(util_file_atomic_write_empty_and_binary) {
    std::string dir = TestTempDir("file_empty");
    std::string path = PathJoin(dir, "empty.bin");

    BB_CHECK(WriteFileAtomic(path, NULL, 0));
    BB_CHECK(FileExists(path));
    BB_CHECK(FileSize(path) == 0);
    std::vector<unsigned char> bytes(3, 0x55);
    BB_CHECK(ReadFileBytes(path, bytes, READ_LIMIT));
    BB_CHECK(bytes.empty());

    // Every byte value, including zero, survives.
    std::vector<unsigned char> all;
    for (int i = 0; i < 256; ++i) {
        all.push_back((unsigned char)i);
    }
    BB_CHECK(WriteFileAtomic(path, &all[0], all.size()));
    BB_CHECK(ReadFileBytes(path, bytes, READ_LIMIT));
    BB_CHECK(bytes == all);

    // The destination directory must exist.
    BB_CHECK(!WriteFileAtomic(PathJoin(dir, "missing/x.bin"), &all[0], all.size()));
    TestRemoveDir(dir);
}

BB_TEST(util_file_read_limit) {
    std::string dir = TestTempDir("file_limit");
    std::string path = PathJoin(dir, "ten.bin");
    BB_CHECK(WriteText(path, "0123456789"));

    std::vector<unsigned char> bytes;
    BB_CHECK(ReadFileBytes(path, bytes, 10));
    BB_CHECK(bytes.size() == 10);
    BB_CHECK(ReadFileBytes(path, bytes, 11));
    BB_CHECK(bytes.size() == 10);
    // One byte over the limit: failure and no partial content.
    BB_CHECK(!ReadFileBytes(path, bytes, 9));
    BB_CHECK(bytes.empty());
    BB_CHECK(!ReadFileBytes(path, bytes, 0));

    BB_CHECK(!ReadFileBytes(PathJoin(dir, "absent.bin"), bytes, READ_LIMIT));
    BB_CHECK(bytes.empty());
    TestRemoveDir(dir);
}

BB_TEST(util_file_large_content_crosses_chunks) {
    std::string dir = TestTempDir("file_large");
    std::string path = PathJoin(dir, "large.bin");
    std::string copy = PathJoin(dir, "copy.bin");

    // Larger than one internal read chunk and not a multiple of it.
    std::vector<unsigned char> content(200001);
    for (size_t i = 0; i < content.size(); ++i) {
        content[i] = (unsigned char)((i * 31 + 7) & 0xff);
    }
    BB_CHECK(WriteFileAtomic(path, &content[0], content.size()));
    BB_CHECK(FileSize(path) == 200001);

    std::vector<unsigned char> bytes;
    BB_CHECK(ReadFileBytes(path, bytes, content.size()));
    BB_CHECK(bytes == content);

    BB_CHECK(CopyFileBytes(path, copy));
    BB_CHECK(ReadFileBytes(copy, bytes, content.size()));
    BB_CHECK(bytes == content);
    TestRemoveDir(dir);
}

BB_TEST(util_file_copy_rename_remove) {
    std::string dir = TestTempDir("file_copy");
    std::string a = PathJoin(dir, "a.txt");
    std::string b = PathJoin(dir, "b.txt");
    std::string c = PathJoin(dir, "c.txt");

    BB_CHECK(WriteText(a, "alpha"));
    BB_CHECK(WriteText(b, "a much longer text that the copy replaces"));
    BB_CHECK(CopyFileBytes(a, b));
    BB_CHECK_EQUAL_STR(ReadText(b), "alpha");
    BB_CHECK_EQUAL_STR(ReadText(a), "alpha");
    BB_CHECK(!CopyFileBytes(PathJoin(dir, "absent.txt"), c));

    BB_CHECK(RenameFile(b, c));
    BB_CHECK(!FileExists(b));
    BB_CHECK_EQUAL_STR(ReadText(c), "alpha");
    BB_CHECK(!RenameFile(b, c));

    BB_CHECK(RemoveFile(c));
    BB_CHECK(!FileExists(c));
    // Removing what is already gone still leaves it gone.
    BB_CHECK(RemoveFile(c));
    TestRemoveDir(dir);
}

BB_TEST(util_file_read_lines) {
    std::string dir = TestTempDir("file_lines");
    std::string path = PathJoin(dir, "lines.txt");
    std::vector<std::string> lines;

    BB_CHECK(WriteText(path, "a\nb\r\n\nlast"));
    BB_CHECK(ReadFileLines(path, lines));
    BB_CHECK(lines.size() == 4);
    if (lines.size() == 4) {
        BB_CHECK_EQUAL_STR(lines[0], "a");
        BB_CHECK_EQUAL_STR(lines[1], "b");
        BB_CHECK_EQUAL_STR(lines[2], "");
        BB_CHECK_EQUAL_STR(lines[3], "last");
    }

    // A final terminator does not add an empty line.
    BB_CHECK(WriteText(path, "x\n"));
    BB_CHECK(ReadFileLines(path, lines));
    BB_CHECK(lines.size() == 1);

    BB_CHECK(WriteText(path, ""));
    BB_CHECK(ReadFileLines(path, lines));
    BB_CHECK(lines.empty());

    BB_CHECK(WriteText(path, "\n\n"));
    BB_CHECK(ReadFileLines(path, lines));
    BB_CHECK(lines.size() == 2);

    BB_CHECK(!ReadFileLines(PathJoin(dir, "absent.txt"), lines));
    BB_CHECK(lines.empty());
    TestRemoveDir(dir);
}

BB_TEST(util_file_commit) {
    std::string dir = TestTempDir("file_commit");
    std::string path = PathJoin(dir, "commit.bin");
    BB_CHECK(!FileCommit(NULL));

    FILE* file = fopen(path.c_str(), "wb");
    BB_CHECK(file != NULL);
    if (file != NULL) {
        BB_CHECK(fwrite("abc", 1, 3, file) == 3);
        BB_CHECK(FileCommit(file));
        // Committed bytes are visible before the stream is closed.
        BB_CHECK(FileSize(path) == 3);
        fclose(file);
    }
    TestRemoveDir(dir);
}

BB_TEST(util_file_lock_is_exclusive) {
    std::string dir = TestTempDir("file_lock");
    std::string path = PathJoin(dir, ".lock");

    int first = LockFile(path);
    BB_CHECK(first >= 0);
    BB_CHECK(FileExists(path));
    // A second descriptor cannot take the lock while the first holds it.
    int second = LockFile(path);
    BB_CHECK(second == -1);
    UnlockFile(first);

    int third = LockFile(path);
    BB_CHECK(third >= 0);
    UnlockFile(third);
    // Releasing an invalid descriptor is harmless.
    UnlockFile(-1);

    BB_CHECK(LockFile(PathJoin(dir, "missing/.lock")) == -1);
    TestRemoveDir(dir);
}

BB_TEST(util_file_pid_file) {
    std::string dir = TestTempDir("file_pid");
    std::string path = PathJoin(dir, "bitbuxd.pid");
    long pid = 0;

    BB_CHECK(!ReadPidFile(path, &pid));
    BB_CHECK(WritePidFile(path));
    BB_CHECK(ReadPidFile(path, &pid));
    BB_CHECK(pid == (long)getpid());
    BB_CHECK(!ReadPidFile(path, NULL));
    BB_CHECK(ProcessAlive(pid));
    BB_CHECK(!ProcessAlive(0));
    BB_CHECK(!ProcessAlive(-1));

    BB_CHECK(RemovePidFile(path));
    BB_CHECK(!FileExists(path));
    BB_CHECK(!WritePidFile(PathJoin(dir, "missing/bitbuxd.pid")));
    TestRemoveDir(dir);
}

BB_TEST(util_file_pid_file_malformed) {
    std::string dir = TestTempDir("file_pid_bad");
    std::string path = PathJoin(dir, "bitbuxd.pid");
    long pid = -5;

    BB_CHECK(WriteText(path, "123\n"));
    BB_CHECK(ReadPidFile(path, &pid));
    BB_CHECK(pid == 123);
    BB_CHECK(WriteText(path, "4567"));
    BB_CHECK(ReadPidFile(path, &pid));
    BB_CHECK(pid == 4567);

    const char* const bad[] = { "", "\n", "abc", "12x", "-12", " 12", "12 34",
                                "99999999999999999999" };
    for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); ++i) {
        pid = 77;
        BB_CHECK(WriteText(path, bad[i]));
        BB_CHECK(!ReadPidFile(path, &pid));
        // A failed read leaves the output alone.
        BB_CHECK(pid == 77);
    }
    TestRemoveDir(dir);
}
// guard merkle branch build
// guard Berkeley DB cursor scope
// reorder mempool eviction path during reindex
// consolidate lock ordering in net in the p2p layer
// trim addr relay
