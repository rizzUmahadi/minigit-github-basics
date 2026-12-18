#include "CommitStore.hpp"
#include <optional>

#include <set>
#include <stdexcept>

namespace minigit {

CommitStore::CommitStore(const RepositoryPaths& paths)
    : paths_(paths) {}

namespace {

// Reads a small text file and drops a trailing "\n" or "\r\n", so a file
// saved as "hello" or "hello\n" both read back as "hello".
std::string readText(const FileSystem& fileSystem, const std::filesystem::path& path) {
    const std::vector<char> bytes = fileSystem.readBytes(path);
    std::string text(bytes.begin(), bytes.end());
    if (!text.empty() && text.back() == '\n') {
        text.pop_back();
        if (!text.empty() && text.back() == '\r') {
            text.pop_back();
        }
    }
    return text;
}

} // namespace

CommitInfo CommitStore::info(const std::string& id) const {
    if (id.empty()) {
        throw std::invalid_argument("commit id is empty");
    }
    const std::filesystem::path folder = paths_.commitDirectory(id);
    if (!std::filesystem::is_directory(folder)) {
        throw std::runtime_error("commit does not exist: " + id);
    }

    CommitInfo commit;
    commit.id = id;
    commit.message = readText(fileSystem_, folder / "message.txt");
    commit.time = readText(fileSystem_, folder / "time.txt");
    const std::string parent = readText(fileSystem_, folder / "parent.txt");
    if (!parent.empty()) {
        commit.parent = parent;   // an empty parent.txt means this is the first commit
    }
    return commit;
}

std::vector<CommitInfo> CommitStore::history(const std::string& startId) const {
    std::vector<CommitInfo> commits;
    std::set<std::string> seen;   // stops a broken parent chain from looping forever

    std::optional<std::string> current = startId;
    while (current.has_value()) {
        if (!seen.insert(*current).second) {
            throw std::runtime_error("commit history loops back to commit " + *current);
        }
        CommitInfo commit = info(*current);
        current = commit.parent;
        commits.push_back(std::move(commit));
    }
    return commits;   // newest first, because we start at startId and walk back
}

} // namespace minigit

