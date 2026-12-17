#include "CommitStore.hpp"
#include "RepositoryPaths.hpp"

#include <filesystem>
#include <iostream>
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
    const std::filesystem::path base =
        std::filesystem::temp_directory_path() / "minigit_commit_store_tests";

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

    return 0;
}
