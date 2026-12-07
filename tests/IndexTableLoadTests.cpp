// Tests for IndexTable::load() (M3).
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
    const fs::path root = fs::temp_directory_path() / ("minigit-index-load-" + std::to_string(stamp));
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

    try {
        // Normal file loads one entry per line
        {
            fileSystem.writeBytes(root / "normal.txt", bytes("a.txt\ndocs/plan.txt\n"));
            minigit::IndexTable table(root / "normal.txt");
            table.load();
            if (table.files() != std::vector<std::string>{"a.txt", "docs/plan.txt"}) {
                return fail(root, "load() did not read the normal file correctly");
            }
        }
        std::cout << "normal load test passed\n";

        // Missing file loads as empty and creates nothing
        {
            minigit::IndexTable table(root / "missing.txt");
            table.load();
            if (!table.files().empty() || fs::exists(root / "missing.txt")) {
                return fail(root, "missing index.txt should load as empty and create nothing");
            }
        }
        std::cout << "missing file test passed\n";

        // Empty file loads as empty
        {
            fileSystem.writeBytes(root / "empty.txt", {});
            minigit::IndexTable table(root / "empty.txt");
            table.load();
            if (!table.files().empty()) {
                return fail(root, "empty index.txt should load as empty");
            }
        }
        std::cout << "empty file test passed\n";

        // Windows line endings and blank lines, out of order
        {
            fileSystem.writeBytes(root / "windows.txt", bytes("b.txt\r\na.txt\r\n\r\n"));
            minigit::IndexTable table(root / "windows.txt");
            table.load();
            if (table.files() != std::vector<std::string>{"a.txt", "b.txt"}) {
                return fail(root, "load() should strip \\r, skip blank lines and sort");
            }
        }
        std::cout << "line endings test passed\n";

        // Duplicates in the file become one entry
        {
            fileSystem.writeBytes(root / "dupes.txt", bytes("a.txt\na.txt\n"));
            minigit::IndexTable table(root / "dupes.txt");
            table.load();
            if (table.files() != std::vector<std::string>{"a.txt"}) {
                return fail(root, "load() should not keep duplicates");
            }
        }
        std::cout << "duplicates test passed\n";

        // Calling load() twice does not double the list
        {
            fileSystem.writeBytes(root / "twice.txt", bytes("a.txt\nb.txt\n"));
            minigit::IndexTable table(root / "twice.txt");
            table.load();
            table.load();
            if (table.files() != std::vector<std::string>{"a.txt", "b.txt"}) {
                return fail(root, "calling load() twice should not double the entries");
            }
        }
        std::cout << "load twice test passed\n";

        // A folder at the index path throws
        {
            fs::create_directories(root / "folder-index");
            minigit::IndexTable table(root / "folder-index");
            bool threw = false;
            try {
                table.load();
            } catch (const std::exception&) {
                threw = true;
            }
            if (!threw) {
                return fail(root, "load() should throw when the index path is a folder");
            }
        }
        std::cout << "folder error test passed\n";
    } catch (const std::exception& error) {
        return fail(root, std::string("load test failed: ") + error.what());
    }

    fs::remove_all(root);
    return 0;
}