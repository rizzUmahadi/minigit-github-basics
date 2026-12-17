// Tests for MiniGitRepository::commit() (M4).
#include "MiniGitRepository.hpp"

#include <chrono>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>

namespace fs = std::filesystem;

namespace {

fs::path makeTempRoot(const std::string& name) {
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const fs::path root = fs::temp_directory_path() / ("minigit-commit-" + name + "-" + std::to_string(stamp));
    fs::create_directories(root);
    return root;
}

void writeText(const fs::path& path, const std::string& text) {
    fs::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary);
    out << text;
}

std::string readText(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

bool commitThrows(minigit::MiniGitRepository& repo, const std::string& message) {
    try {
        repo.commit(message);
    } catch (const std::exception&) {
        return true;
    }
    return false;
}

bool folderIsEmpty(const fs::path& folder) {
    return fs::is_directory(folder) && fs::is_empty(folder);
}

int fail(const fs::path& root, const std::string& message) {
    std::cerr << message << '\n';
    fs::remove_all(root);
    return 1;
}

} // namespace

int main() {
    // First and later commits
    {
        const fs::path root = makeTempRoot("flow");
        const fs::path git = root / ".minigit";
        try {
            minigit::MiniGitRepository repo(root);
            repo.init();
            writeText(root / "a.txt", "a v1");
            writeText(root / "docs" / "b.txt", "b v1");
            repo.add("a.txt");
            repo.add("docs/b.txt");

            // First commit: commits/1 holds every tracked file, no parent, HEAD = 1, stage emptied
            repo.commit("first commit");
            const fs::path c1 = git / "commits" / "1";
            if (readText(c1 / "files" / "a.txt") != "a v1" || readText(c1 / "files" / "docs" / "b.txt") != "b v1") {
                return fail(root, "first commit snapshot is wrong");
            }
            if (readText(c1 / "parent.txt") != "" || readText(c1 / "message.txt") != "first commit" ||
                readText(c1 / "time.txt").empty() || readText(c1 / "index.txt") != "a.txt\ndocs/b.txt\n") {
                return fail(root, "first commit metadata is wrong");
            }
            if (readText(git / "HEAD") != "1" || !folderIsEmpty(git / "stage")) {
                return fail(root, "after the first commit HEAD should be 1 and the stage empty");
            }
            std::cout << "first commit test passed\n";

            // Later commit: only a.txt changed and was added again; b.txt still in the snapshot
            writeText(root / "a.txt", "a v2");
            repo.add("a.txt");
            repo.commit("second commit");
            const fs::path c2 = git / "commits" / "2";
            if (readText(c2 / "files" / "a.txt") != "a v2" || readText(c2 / "files" / "docs" / "b.txt") != "b v1") {
                return fail(root, "second commit should have the new a.txt and the unchanged b.txt");
            }
            if (readText(c2 / "parent.txt") != "1" || readText(git / "HEAD") != "2" || !folderIsEmpty(git / "stage")) {
                return fail(root, "second commit should have parent 1, HEAD 2 and an empty stage");
            }
            if (readText(c1 / "files" / "a.txt") != "a v1") {
                return fail(root, "a later commit changed an earlier commit");
            }
            std::cout << "later commit test passed\n";

            // Nothing staged: throws and changes nothing
            if (!commitThrows(repo, "third commit")) {
                return fail(root, "commit with nothing staged should throw");
            }
            if (fs::exists(git / "commits" / "3") || readText(git / "HEAD") != "2") {
                return fail(root, "a failed commit changed the repository");
            }
            std::cout << "nothing staged test passed\n";

            // Empty message: throws and changes nothing, the staged file stays staged
            writeText(root / "a.txt", "a v3");
            repo.add("a.txt");
            if (!commitThrows(repo, "")) {
                return fail(root, "commit with an empty message should throw");
            }
            if (fs::exists(git / "commits" / "3") || readText(git / "HEAD") != "2" ||
                readText(git / "stage" / "a.txt") != "a v3") {
                return fail(root, "a commit with no message changed the repository");
            }
            std::cout << "empty message test passed\n";
        } catch (const std::exception& error) {
            return fail(root, std::string("commit flow test failed: ") + error.what());
        }
        fs::remove_all(root);
    }

    // Not a repository: throws and creates nothing
    {
        const fs::path root = makeTempRoot("norepo");
        minigit::MiniGitRepository repo(root);
        if (!commitThrows(repo, "message")) {
            return fail(root, "commit outside a repository should throw");
        }
        if (fs::exists(root / ".minigit")) {
            return fail(root, "commit outside a repository created .minigit");
        }
        fs::remove_all(root);
    }
    std::cout << "not a repository test passed\n";

    return 0;
}
