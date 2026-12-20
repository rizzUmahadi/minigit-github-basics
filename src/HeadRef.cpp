#include "HeadRef.hpp"
#include <stdexcept>

namespace minigit {

    HeadRef::HeadRef(const std::filesystem::path& headFile)
    : headFile_(headFile), fileSystem_() {}

    std::optional<std::string> HeadRef::read() const {
    if (!std::filesystem::exists(headFile_)) {
        throw std::runtime_error("HEAD is missing: " + headFile_.string());
    }
    if (std::filesystem::is_directory(headFile_)) {
        throw std::runtime_error("HEAD is a folder: " + headFile_.string());
    }

    const std::vector<char> bytes = fileSystem_.readBytes(headFile_);
    std::string id(bytes.begin(), bytes.end());

    // Drop a trailing newline or \r\n, so "1", "1\n" and "1\r\n" all read as "1".
    while (!id.empty() && (id.back() == '\n' || id.back() == '\r')) {
        id.pop_back();
    }

    if (id.empty()) {
        return std::nullopt;   // empty HEAD means no commits yet
    }

    return id;
}
    
    
    void HeadRef::update(const std::string& id) const {
    if (id.empty()) {
        throw std::invalid_argument("commit id is empty");
    }
    // writeBytes replaces the whole file, so nothing from the old ID is left over.
    fileSystem_.writeBytes(headFile_, std::vector<char>(id.begin(), id.end()));
    }
}