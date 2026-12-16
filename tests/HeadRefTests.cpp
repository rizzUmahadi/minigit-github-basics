// Tests for the HeadRef constructor (M4).
#include "HeadRef.hpp"

#include <chrono>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>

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
    } catch (const std::exception& error) {
        return fail(root, std::string("HeadRef constructor test failed: ") + error.what());
    }

    fs::remove_all(root);
    return 0;
}

