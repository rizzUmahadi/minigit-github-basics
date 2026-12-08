// Tests for IndexTable::save() (M3).
#include "FileSystem.hpp"
#include "IndexTable.hpp"

#include <chrono>
#include <exception>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

fs::path makeTempRoot() {
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const fs::path root = fs::temp_directory_path() / ("minigit-index-save-" + std::to_string(stamp));
    fs::create_directories(root);
    return root;
}

std::vector<char> bytes(const std::string& text) {
    return std::vector<char>(text.begin(), text.end());
}

int fail(const fs::path& root, const std::string& message) {
    std::cerr << message << '\n';
    fs::remove_all(root);
    return 1;
}

} // namespace

int main() {
    const fs::path root = makeTempRoot();
    const minigit::FileSystem fileSystem;

    // save() writes one sorted path per line, each ending in a newline, using '/'
    {
        minigit::IndexTable table(root / "index.txt");
        table.add("notes.txt");
        table.add("docs/plan.txt");
        table.save();
        if (fileSystem.readBytes(root / "index.txt") != bytes("docs/plan.txt\nnotes.txt\n")) {
            return fail(root, "save() wrote the wrong contents");
        }
    }
    std::cout << "save format test passed\n";

    // An empty table saves a 0-byte file, the same as minigit init creates
    {
        const minigit::IndexTable table(root / "empty-index.txt");
        table.save();
        if (!fileSystem.fileExists(root / "empty-index.txt") ||
            fs::file_size(root / "empty-index.txt") != 0) {
            return fail(root, "saving an empty table should write a 0-byte file");
        }
    }
    std::cout << "empty save test passed\n";

    // save() replaces the old contents instead of appending to them
    {
        fileSystem.writeBytes(root / "old-index.txt", bytes("zzz.txt\nold.txt\n"));
        minigit::IndexTable table(root / "old-index.txt");
        table.add("a.txt");
        table.save();
        if (fileSystem.readBytes(root / "old-index.txt") != bytes("a.txt\n")) {
            return fail(root, "save() should replace the whole file");
        }
    }
    std::cout << "save replaces old contents test passed\n";

    // Error case: saving into a folder that does not exist throws and creates nothing
    {
        minigit::IndexTable table(root / "missing" / "index.txt");
        table.add("a.txt");
        bool threw = false;
        try {
            table.save();
        } catch (const std::exception&) {
            threw = true;
        }
        if (!threw) {
            return fail(root, "save() into a missing folder should throw");
        }
        if (fs::exists(root / "missing")) {
            return fail(root, "a failed save() should not create folders");
        }
    }
    std::cout << "save error test passed\n";

    fs::remove_all(root);
    return 0;
}
