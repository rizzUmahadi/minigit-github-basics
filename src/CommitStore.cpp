#include "CommitStore.hpp"

#include <filesystem>
#include <stdexcept>
#include <string>

namespace minigit {

CommitStore::CommitStore(const RepositoryPaths& paths)
    : paths_(paths) {}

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

} // namespace minigit
