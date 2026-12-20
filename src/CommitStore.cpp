#include "CommitStore.hpp"
#include <optional>

#include <set>
#include <stdexcept>

#include <chrono>
#include <ctime>
#include <filesystem>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <system_error>
#include <vector>

namespace minigit {

namespace {

std::string timestampNow() {
    const std::time_t now = std::chrono::system_clock::to_time_t(
        std::chrono::system_clock::now());
    std::tm localTime{};
#ifdef _WIN32
    localtime_s(&localTime, &now);
#else
    localtime_r(&now, &localTime);
#endif
    std::ostringstream output;
    output << std::put_time(&localTime, "%Y-%m-%d %H:%M:%S");
    return output.str();
}

bool validCommitId(const std::string& id) {
    if (id.empty()) {
        return false;
    }
    const std::filesystem::path path(id);
    if (path.is_absolute() || path.empty() || path == "." || path == "..") {
        return false;
    }
    for (const std::filesystem::path& part : path) {
        if (part == "." || part == "..") {
            return false;
        }
    }
    return true;
}

std::vector<char> textBytes(const std::string& text) {
    return std::vector<char>(text.begin(), text.end());
}

} // namespace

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

std::string CommitStore::nextId() const {
    const std::filesystem::path commitsDir = paths_.commitsDir();
    std::error_code error;
    if (!std::filesystem::is_directory(commitsDir, error) || error) {
        throw std::runtime_error("commits directory does not exist");
    }

    std::size_t count = 0;
    std::filesystem::directory_iterator iterator(commitsDir, error);
    if (error) {
        throw std::runtime_error("unable to read commits directory");
    }
    const std::filesystem::directory_iterator end;
    while (iterator != end) {
        bool isDirectory = iterator->is_directory(error);
        if (error) {
            throw std::runtime_error("unable to inspect commits directory");
        }
        if (isDirectory) {
            ++count;
        }
        iterator.increment(error);
        if (error) {
            throw std::runtime_error("unable to read commits directory");
        }
    }
    return std::to_string(count + 1);
}

void CommitStore::create(const std::string& id,
                         const std::vector<std::string>& files,
                         const std::string& message,
                         const std::optional<std::string>& parent) const {
    if (!validCommitId(id)) {
        throw std::invalid_argument("commit id is empty or invalid");
    }
    if (message.empty()) {
        throw std::invalid_argument("commit message is empty");
    }
    if (files.empty()) {
        throw std::invalid_argument("commit files list is empty");
    }

    const std::filesystem::path commitsDir = paths_.commitsDir();
    std::error_code error;
    if (!std::filesystem::is_directory(commitsDir, error) || error) {
        throw std::runtime_error("commits directory does not exist");
    }

    const std::filesystem::path finalFolder = paths_.commitDirectory(id);
    if (std::filesystem::exists(finalFolder, error) || error) {
        throw std::runtime_error("commit already exists: " + id);
    }

    std::vector<std::string> relativeFiles;
    relativeFiles.reserve(files.size());
    for (const std::string& file : files) {
        const std::string relative = paths_.safeRelativeFile(file);
        const std::filesystem::path staged = paths_.stageFile(relative);
        if (!std::filesystem::is_regular_file(staged, error) || error) {
            throw std::runtime_error("staged file is missing: " + relative);
        }
        relativeFiles.push_back(relative);
    }

    std::filesystem::path parentFiles;
    if (parent.has_value()) {
        if (!parent->empty()) {
            const std::filesystem::path parentFolder = paths_.commitDirectory(*parent);
            if (!std::filesystem::is_directory(parentFolder, error) || error) {
                throw std::runtime_error("parent commit does not exist: " + *parent);
            }
            parentFiles = parentFolder / "files";
        }
    }

    const std::filesystem::path tempFolder =
        commitsDir / (".commit-" + id + "-" +
                      std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));

    try {
        fileSystem_.createDirectories(tempFolder);

        if (!parentFiles.empty() && std::filesystem::is_directory(parentFiles, error) && !error) {
            for (std::filesystem::recursive_directory_iterator iterator(parentFiles),
                 end; iterator != end; ++iterator) {
                if (!iterator->is_regular_file(error) || error) {
                    if (error) {
                        throw std::runtime_error("unable to read parent commit snapshot");
                    }
                    continue;
                }
                const std::filesystem::path relative =
                    std::filesystem::relative(iterator->path(), parentFiles, error);
                if (error) {
                    throw std::runtime_error("unable to resolve parent commit file");
                }
                const std::string relativeString = relative.generic_string();
                const std::filesystem::path target = tempFolder / "files" / relative;
                fileSystem_.createDirectories(target.parent_path());
                fileSystem_.copy(iterator->path(), target);
            }
        }

        for (const std::string& relative : relativeFiles) {
            const std::filesystem::path target = tempFolder / "files" / relative;
            fileSystem_.createDirectories(target.parent_path());
            fileSystem_.copy(paths_.stageFile(relative), target);
        }

        fileSystem_.writeBytes(tempFolder / "message.txt", textBytes(message));
        fileSystem_.writeBytes(tempFolder / "parent.txt",
                               textBytes(parent.value_or(std::string())));
        fileSystem_.writeBytes(tempFolder / "time.txt", textBytes(timestampNow()));
        fileSystem_.copy(paths_.indexFile(), tempFolder / "index.txt");

        std::error_code renameError;
        std::filesystem::rename(tempFolder, finalFolder, renameError);
        if (renameError) {
            throw std::runtime_error("unable to finalize commit " + id);
        }
    } catch (...) {
        std::error_code cleanupError;
        std::filesystem::remove_all(tempFolder, cleanupError);
        throw;
    }
}

} // namespace minigit

