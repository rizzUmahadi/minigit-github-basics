#include "CommitStore.hpp"
#include "MiniGitRepository.hpp"
#include "RepositoryPaths.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <system_error>

namespace {

bool constructionTest(const std::filesystem::path& root) {
    std::error_code error;
    std::filesystem::remove_all(root, error);
    if (error) {
        return false;
    }
    std::filesystem::create_directories(root, error);
    if (error) {
        return false;
    }

    const minigit::RepositoryPaths paths(root);
    const std::filesystem::path commitsDir = paths.commitsDir();

    if (std::filesystem::exists(commitsDir, error)) {
        std::filesystem::remove_all(root, error);
        return false;
    }

    {
        const minigit::CommitStore store(paths);
        (void)store;
    }

    if (std::filesystem::exists(commitsDir, error)) {
        std::filesystem::remove_all(root, error);
        return false;
    }
    if (std::filesystem::exists(paths.metadataRoot(), error)) {
        std::filesystem::remove_all(root, error);
        return false;
    }

    std::filesystem::remove_all(root, error);
    return !error;
}

} // namespace

int main() {
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const std::filesystem::path base =
        std::filesystem::temp_directory_path() / ("minigit_commit_store_tests_" + std::to_string(stamp));

    if (!constructionTest(base / "repo")) {
        std::cerr << "CommitStore ordinary root construction test failed\n";
        return 1;
    }
    std::cout << "CommitStore ordinary root construction test passed\n";

    if (!constructionTest(base / "course" / "team" / "repo")) {
        std::cerr << "CommitStore nested root construction test failed\n";
        return 1;
    }
    std::cout << "CommitStore nested root construction test passed\n";

    const std::filesystem::path repositoryRoot = base / "initialized";
    std::error_code error;
    std::filesystem::create_directories(repositoryRoot, error);
    if (error) {
        std::cerr << "CommitStore setup failed\n";
        return 1;
    }

    try {
        minigit::MiniGitRepository repository(repositoryRoot);
        repository.init();

        const minigit::RepositoryPaths paths(repositoryRoot);
        minigit::CommitStore store(paths);

        if (store.nextId() != "1") {
            std::cerr << "CommitStore nextId empty commits test failed\n";
            std::filesystem::remove_all(base, error);
            return 1;
        }

        std::filesystem::create_directories(paths.stageFile("sub/a.txt").parent_path(), error);
        if (error) {
            std::cerr << "CommitStore create setup failed\n";
            std::filesystem::remove_all(base, error);
            return 1;
        }
        {
            std::ofstream output(paths.stageFile("notes.txt"), std::ios::binary);
            output << "notes\n";
        }

        store.create("1", {"notes.txt"}, "Initial commit", std::nullopt);

        if (!std::filesystem::is_directory(paths.commitDirectory("1"), error) ||
            !std::filesystem::is_regular_file(paths.committedFile("1", "notes.txt"), error)) {
            std::cerr << "CommitStore create first commit test failed\n";
            std::filesystem::remove_all(base, error);
            return 1;
        }

        std::ifstream messageInput(paths.commitDirectory("1") / "message.txt", std::ios::binary);
        const std::string message((std::istreambuf_iterator<char>(messageInput)),
                                  std::istreambuf_iterator<char>());
        std::ifstream parentInput(paths.commitDirectory("1") / "parent.txt", std::ios::binary);
        const std::string parent((std::istreambuf_iterator<char>(parentInput)),
                                 std::istreambuf_iterator<char>());
        if (message != "Initial commit" || !parent.empty()) {
            std::cerr << "CommitStore first commit metadata test failed\n";
            std::filesystem::remove_all(base, error);
            return 1;
        }
        std::cout << "CommitStore create first commit test passed\n";

        std::filesystem::create_directories(paths.stageFile("sub/a.txt").parent_path(), error);
        {
            std::ofstream output(paths.stageFile("notes.txt"), std::ios::binary);
            output << "updated notes\n";
        }
        {
            std::ofstream output(paths.stageFile("sub/a.txt"), std::ios::binary);
            output << "a\n";
        }

        store.create("2", {"notes.txt", "sub/a.txt"}, "Second commit", std::string("1"));

        if (!std::filesystem::is_regular_file(paths.committedFile("2", "notes.txt"), error) ||
            !std::filesystem::is_regular_file(paths.committedFile("2", "sub/a.txt"), error) ||
            !std::filesystem::is_regular_file(paths.commitDirectory("2") / "index.txt", error)) {
            std::cerr << "CommitStore create nested commit test failed\n";
            std::filesystem::remove_all(base, error);
            return 1;
        }

        std::ifstream secondParentInput(paths.commitDirectory("2") / "parent.txt", std::ios::binary);
        const std::string secondParent((std::istreambuf_iterator<char>(secondParentInput)),
                                       std::istreambuf_iterator<char>());
        if (secondParent != "1") {
            std::cerr << "CommitStore second commit parent test failed\n";
            std::filesystem::remove_all(base, error);
            return 1;
        }
        std::cout << "CommitStore create nested commit test passed\n";

        if (store.nextId() != "3") {
            std::cerr << "CommitStore nextId after commits test failed\n";
            std::filesystem::remove_all(base, error);
            return 1;
        }

        bool emptyIdThrew = false;
        try {
            store.create("", {"notes.txt"}, "message", std::nullopt);
        } catch (const std::exception&) {
            emptyIdThrew = true;
        }
        if (!emptyIdThrew) {
            std::cerr << "CommitStore empty id test failed\n";
            std::filesystem::remove_all(base, error);
            return 1;
        }

        bool emptyMessageThrew = false;
        try {
            store.create("3", {"notes.txt"}, "", std::nullopt);
        } catch (const std::exception&) {
            emptyMessageThrew = true;
        }
        if (!emptyMessageThrew || std::filesystem::exists(paths.commitDirectory("3"))) {
            std::cerr << "CommitStore empty message test failed\n";
            std::filesystem::remove_all(base, error);
            return 1;
        }

        bool emptyFilesThrew = false;
        try {
            store.create("3", {}, "message", std::nullopt);
        } catch (const std::exception&) {
            emptyFilesThrew = true;
        }
        if (!emptyFilesThrew || std::filesystem::exists(paths.commitDirectory("3"))) {
            std::cerr << "CommitStore empty files test failed\n";
            std::filesystem::remove_all(base, error);
            return 1;
        }

        bool existingThrew = false;
        try {
            store.create("1", {"notes.txt"}, "duplicate", std::nullopt);
        } catch (const std::exception&) {
            existingThrew = true;
        }
        if (!existingThrew) {
            std::cerr << "CommitStore existing commit test failed\n";
            std::filesystem::remove_all(base, error);
            return 1;
        }

        bool missingThrew = false;
        try {
            store.create("3", {"missing.txt"}, "missing", std::nullopt);
        } catch (const std::exception&) {
            missingThrew = true;
        }
        if (!missingThrew || std::filesystem::exists(paths.commitDirectory("3"))) {
            std::cerr << "CommitStore missing staged file test failed\n";
            std::filesystem::remove_all(base, error);
            return 1;
        }
        std::cout << "CommitStore create error tests passed\n";
    } catch (const std::exception& error) {
        std::cerr << "CommitStore create test failed: " << error.what() << '\n';
        std::filesystem::remove_all(base);
        return 1;
    }

    std::filesystem::remove_all(base, error);
    return 0;
}
