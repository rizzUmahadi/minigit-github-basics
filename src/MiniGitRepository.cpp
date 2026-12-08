#include "MiniGitRepository.hpp"
#include "IndexTable.hpp"

#include <iostream>
#include <stdexcept>
#include <system_error>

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

    std::cout << "Staged " << relativePath << '\n';
}

} // namespace minigit