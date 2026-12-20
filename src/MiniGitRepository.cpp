#include "MiniGitRepository.hpp"
#include "CommitStore.hpp"
#include "HeadRef.hpp"
#include "IndexTable.hpp"

#include <iostream>
#include <optional>
#include <stdexcept>
#include <system_error>
#include <vector>

namespace minigit {

MiniGitRepository::MiniGitRepository(const std::filesystem::path& root)
    : paths_(root) {}

bool MiniGitRepository::isInitialized() const {
    std::error_code error;
    const bool hasMetadataDir = std::filesystem::is_directory(paths_.metadataRoot(), error);
    return hasMetadataDir
        && fileSystem_.fileExists(paths_.headFile())
        && fileSystem_.fileExists(paths_.indexFile());
}

void MiniGitRepository::init() {
    if (isInitialized()) {
        throw std::runtime_error("repository already initialized");
    }

    std::error_code error;
    if (std::filesystem::exists(paths_.metadataRoot(), error)) {
        throw std::runtime_error("damaged repository: .minigit exists but HEAD or index.txt is missing; nothing was changed");
    }

    fileSystem_.createDirectories(paths_.metadataRoot());
    fileSystem_.createDirectories(paths_.stageDir());
    fileSystem_.createDirectories(paths_.commitsDir());
    fileSystem_.createFile(paths_.headFile());
    fileSystem_.createFile(paths_.indexFile());
}

void MiniGitRepository::add(const std::string& file) {
    if (!isInitialized()) {
        throw std::runtime_error("not an initialized MiniGit repository");
    }

    const std::string relativePath = paths_.safeRelativeFile(file);
    const std::filesystem::path source = paths_.projectRoot() / relativePath;
    if (!fileSystem_.fileExists(source)) {
        throw std::runtime_error("file does not exist or is not a regular file: " + relativePath);
    }

    const std::filesystem::path stagedFile = paths_.stageFile(relativePath);
    fileSystem_.createDirectories(stagedFile.parent_path());
    fileSystem_.copy(source, stagedFile);

    IndexTable index(paths_.indexFile());
    index.load();
    if (!index.contains(relativePath)) {
        index.add(relativePath);
    }
    index.save();
}

void MiniGitRepository::log() const {
    if (!isInitialized()) {
        throw std::runtime_error("not an initialized MiniGit repository");
    }

    const HeadRef head(paths_.headFile());
    const std::optional<std::string> headId = head.read();
    if (!headId.has_value()) {
        std::cout << "No commits yet\n";
        return;
    }

    const CommitStore store(paths_);
    const std::vector<CommitInfo> commits = store.history(*headId);
    for (std::size_t i = 0; i < commits.size(); ++i) {
        if (i > 0) {
            std::cout << "\n";
        }
        std::cout << "commit " << commits[i].id << "\n"
                  << "Time: " << commits[i].time << "\n"
                  << "\n"
                  << "    " << commits[i].message << "\n";
    }
    
}

namespace {

// True if the folder holds at least one file, in any subfolder.
bool hasAnyFile(const std::filesystem::path& folder) {
    std::error_code error;
    if (!std::filesystem::is_directory(folder, error)) {
        return false;
    }
    for (const auto& entry : std::filesystem::recursive_directory_iterator(folder)) {
        if (entry.is_regular_file()) {
            return true;
        }
    }
    return false;
}

// Deletes everything inside the folder but keeps the folder itself.
void emptyFolder(const std::filesystem::path& folder) {
    for (const auto& entry : std::filesystem::directory_iterator(folder)) {
        std::filesystem::remove_all(entry.path());
    }
}

} // namespace

void MiniGitRepository::commit(const std::string& message) {
    // 1. Every check comes first, so an error changes nothing.
    if (!isInitialized()) {
        throw std::runtime_error("not an initialized MiniGit repository");
    }
    if (message.empty()) {
        throw std::runtime_error("commit message is empty");
    }
    if (!hasAnyFile(paths_.stageDir())) {
        throw std::runtime_error("nothing to commit (no files staged)");
    }

    IndexTable index(paths_.indexFile());
    index.load();
    const std::vector<std::string> files = index.files();

    HeadRef head(paths_.headFile());
    const std::optional<std::string> parent = head.read();

    // 2. Every tracked file must be in the snapshot. A file that was not added again
    //    since the last commit is not in the stage (the stage is emptied after each
    //    commit), so it is copied back from the parent commit unchanged.
    for (const std::string& file : files) {
        const std::filesystem::path staged = paths_.stageFile(file);
        if (fileSystem_.fileExists(staged)) {
            continue;
        }
        if (!parent.has_value()) {
            throw std::runtime_error("tracked file is missing from the stage: " + file);
        }
        fileSystem_.createDirectories(staged.parent_path());
        fileSystem_.copy(paths_.committedFile(*parent, file), staged);
    }

    // 3. Save the commit, point HEAD at it, then empty the stage.
    const CommitStore store(paths_);
    const std::string id = store.nextId();
    store.create(id, files, message, parent);
    head.update(id);
    emptyFolder(paths_.stageDir());
}

} // namespace minigit
