// Tests for the HeadRef (M4).
#include "HeadRef.hpp"

#include <chrono>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <optional>

namespace fs = std::filesystem;

namespace {

fs::path makeTempRoot() {
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const fs::path root = fs::temp_directory_path() / ("minigit-headref-test-" + std::to_string(stamp));
    fs::create_directories(root);
    return root;
}

std::string readFile(const fs::path& path) {
    std::ifstream input(path, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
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
        // An existing HEAD is left exactly as it was
        {
            const fs::path head = root / "HEAD";
            {
                std::ofstream out(head, std::ios::binary);
                out << "1";
            }
            const minigit::HeadRef headRef(head);
            if (readFile(head) != "1") {
                return fail(root, "HeadRef constructor changed an existing HEAD");
            }
        }
        std::cout << "existing HEAD test passed\n";

        // A missing HEAD is not created
        {
            const fs::path head = root / "missing-HEAD";
            const minigit::HeadRef headRef(head);
            if (fs::exists(head)) {
                return fail(root, "HeadRef constructor created a missing HEAD");
            }
        }
        std::cout << "missing HEAD test passed\n";

        // A nested missing path creates no folders
        {
            const fs::path head = root / "missing" / ".minigit" / "HEAD";
            const minigit::HeadRef headRef(head);
            if (fs::exists(root / "missing")) {
                return fail(root, "HeadRef constructor created folders");
            }
        }
        std::cout << "nested missing path test passed\n";

        
        // read() on an empty HEAD gives no value
        {
            const fs::path head = root / "empty-HEAD";
            { std::ofstream out(head, std::ios::binary); }
            const minigit::HeadRef headRef(head);
            if (headRef.read().has_value()) {
                return fail(root, "read() on an empty HEAD should give no value");
            }
        }
        std::cout << "read empty HEAD test passed\n";

        // read() gives the ID, with or without a trailing newline, and leaves HEAD unchanged
        {
            const fs::path head = root / "id-HEAD";
            const std::string inputs[] = {"1", "1\n", "1\r\n"};
            for (const std::string& input : inputs) {
                {
                    std::ofstream out(head, std::ios::binary);
                    out << input;
                }
                const minigit::HeadRef headRef(head);
                const std::optional<std::string> id = headRef.read();
                if (!id.has_value() || *id != "1") {
                    return fail(root, "read() should give \"1\" for every line ending");
                }
                if (readFile(head) != input) {
                    return fail(root, "read() changed HEAD");
                }
            }
        }
        std::cout << "read ID test passed\n";

        // read() throws when HEAD is missing or is a folder
        {
            const minigit::HeadRef missing(root / "no-HEAD");
            fs::create_directories(root / "folder-HEAD");
            const minigit::HeadRef folder(root / "folder-HEAD");

            bool missingThrew = false;
            bool folderThrew = false;
            try { missing.read(); } catch (const std::exception&) { missingThrew = true; }
            try { folder.read(); } catch (const std::exception&) { folderThrew = true; }
            if (!missingThrew || !folderThrew) {
                return fail(root, "read() should throw when HEAD is missing or is a folder");
            }
        }
        std::cout << "read error test passed\n";

    } catch (const std::exception& error) {
        return fail(root, std::string("HeadRef test failed: ") + error.what());
    }

    fs::remove_all(root);
    return 0;
}

