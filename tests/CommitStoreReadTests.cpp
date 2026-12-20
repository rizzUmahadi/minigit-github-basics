// Tests for CommitStore::info() and history() (M4).
// Commit folders are written by hand here, in the format from docs/storage-format.md,
// so these tests do not depend on create().
#include "CommitStore.hpp"
#include "RepositoryPaths.hpp"

#include <chrono>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

fs::path makeTempRoot() {
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const fs::path root = fs::temp_directory_path() / ("minigit-commitstore-read-" + std::to_string(stamp));
    fs::create_directories(root / ".minigit" / "commits");
    return root;
}

void writeText(const fs::path& path, const std::string& text) {
    std::ofstream out(path, std::ios::binary);
    out << text;
}

// Writes .minigit/commits/<id>/ with message.txt, time.txt and parent.txt.
void writeCommit(const fs::path& root, const std::string& id, const std::string& message,
                 const std::string& time, const std::string& parent) {
    const fs::path folder = root / ".minigit" / "commits" / id;
    fs::create_directories(folder / "files");
    writeText(folder / "message.txt", message);
    writeText(folder / "time.txt", time);
    writeText(folder / "parent.txt", parent);
}

bool throws(const minigit::CommitStore& store, const std::string& id) {
    try {
        store.info(id);
    } catch (const std::exception&) {
        return true;
    }
    return false;
}

int fail(const fs::path& root, const std::string& message) {
    std::cerr << message << '\n';
    fs::remove_all(root);
    return 1;
}

} // namespace

int main() {
    const fs::path root = makeTempRoot();

    try {
        writeCommit(root, "1", "first commit", "2026-12-16 20:00:00", "");
        writeCommit(root, "2", "second commit", "2026-12-16 20:05:00\n", "1\n");
        writeCommit(root, "3", "third commit", "2026-12-16 20:10:00", "2");

        const minigit::RepositoryPaths paths(root);
        const minigit::CommitStore store(paths);

        // info() on the first commit: empty parent.txt means no parent
        {
            const minigit::CommitInfo first = store.info("1");
            if (first.id != "1" || first.message != "first commit" ||
                first.time != "2026-12-16 20:00:00" || first.parent.has_value()) {
                return fail(root, "info() read the first commit wrong");
            }
        }
        std::cout << "info first commit test passed\n";

        // info() on a later commit, with files that end in a newline
        {
            const minigit::CommitInfo second = store.info("2");
            if (second.message != "second commit" || second.time != "2026-12-16 20:05:00" ||
                !second.parent.has_value() || *second.parent != "1") {
                return fail(root, "info() read the second commit wrong");
            }
        }
        std::cout << "info later commit test passed\n";

        // info() on a missing or empty id throws
        if (!throws(store, "99") || !throws(store, "")) {
            return fail(root, "info() should throw for a missing or empty id");
        }
        std::cout << "info missing commit test passed\n";

        // history() walks from the start back to the first commit, newest first
        {
            const std::vector<minigit::CommitInfo> all = store.history("3");
            if (all.size() != 3 || all[0].id != "3" || all[1].id != "2" || all[2].id != "1") {
                return fail(root, "history(\"3\") should return 3, 2, 1");
            }
            const std::vector<minigit::CommitInfo> one = store.history("1");
            if (one.size() != 1 || one[0].id != "1") {
                return fail(root, "history(\"1\") should return only commit 1");
            }
        }
        std::cout << "history order test passed\n";

        // history() throws if a parent is missing or the chain loops
        {
            writeCommit(root, "4", "broken parent", "2026-12-16 20:15:00", "77");
            writeCommit(root, "5", "loop a", "2026-12-16 20:20:00", "6");
            writeCommit(root, "6", "loop b", "2026-12-16 20:25:00", "5");
            bool missingThrew = false;
            bool loopThrew = false;
            try { store.history("4"); } catch (const std::exception&) { missingThrew = true; }
            try { store.history("5"); } catch (const std::exception&) { loopThrew = true; }
            if (!missingThrew || !loopThrew) {
                return fail(root, "history() should throw for a missing parent or a loop");
            }
        }
        std::cout << "history broken chain test passed\n";
    } catch (const std::exception& error) {
        return fail(root, std::string("CommitStore read test failed: ") + error.what());
    }

    fs::remove_all(root);
    return 0;
}
