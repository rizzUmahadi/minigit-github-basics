#include "CommitStore.hpp"
#include "MiniGitRepository.hpp"
#include "RepositoryPaths.hpp"

#include <chrono>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <system_error>

namespace {

std::filesystem::path makeTempRoot(const std::string& name) {
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    return std::filesystem::temp_directory_path() /
        ("minigit_commit_store_" + name + "_" + std::to_string(stamp));
}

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
    const std::filesystem::path base = makeTempRoot("roots");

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

    const std::filesystem::path repositoryRoot = makeTempRoot("next_id");
    std::error_code error;
    std::filesystem::create_directories(repositoryRoot, error);
    if (error) {
        std::cerr << "CommitStore nextId setup failed\n";
        return 1;
    }

    try {
        minigit::MiniGitRepository repository(repositoryRoot);
        repository.init();
    } catch (const std::exception& error) {
        std::cerr << "CommitStore nextId setup failed: " << error.what() << '\n';
        std::filesystem::remove_all(repositoryRoot);
        return 1;
    }

    try {
        const minigit::RepositoryPaths paths(repositoryRoot);
        minigit::CommitStore store(paths);

        if (store.nextId() != "1") {
            std::cerr << "CommitStore nextId empty commits test failed\n";
            std::filesystem::remove_all(repositoryRoot, error);
            return 1;
        }
        std::cout << "CommitStore nextId empty commits test passed\n";

        std::filesystem::create_directories(paths.commitDirectory("1"), error);
        if (error) {
            std::cerr << "CommitStore nextId commit 1 setup failed\n";
            std::filesystem::remove_all(repositoryRoot, error);
            return 1;
        }
        if (store.nextId() != "2") {
            std::cerr << "CommitStore nextId after commit 1 test failed\n";
            std::filesystem::remove_all(repositoryRoot, error);
            return 1;
        }
        std::cout << "CommitStore nextId after commit 1 test passed\n";

        std::filesystem::create_directories(paths.commitDirectory("2"), error);
        if (error) {
            std::cerr << "CommitStore nextId commit 2 setup failed\n";
            std::filesystem::remove_all(repositoryRoot, error);
            return 1;
        }
        if (store.nextId() != "3") {
            std::cerr << "CommitStore nextId after commit 2 test failed\n";
            std::filesystem::remove_all(repositoryRoot, error);
            return 1;
        }
        std::cout << "CommitStore nextId after commit 2 test passed\n";
    } catch (const std::exception& error) {
        std::cerr << "CommitStore nextId test failed: " << error.what() << '\n';
        std::filesystem::remove_all(repositoryRoot);
        return 1;
    }

    const std::filesystem::path missingRoot = makeTempRoot("missing");
    std::filesystem::create_directories(missingRoot, error);
    if (error) {
        std::cerr << "CommitStore nextId missing setup failed\n";
        return 1;
    }
    try {
        const minigit::RepositoryPaths paths(missingRoot);
        minigit::CommitStore store(paths);
        (void)store.nextId();
        std::cerr << "CommitStore nextId missing commits test failed\n";
        std::filesystem::remove_all(missingRoot, error);
        return 1;
    } catch (const std::runtime_error&) {
        std::cout << "CommitStore nextId missing commits test passed\n";
    }

    std::filesystem::remove_all(repositoryRoot, error);
    std::filesystem::remove_all(missingRoot, error);
    return 0;
}
