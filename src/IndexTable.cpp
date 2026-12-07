#include "IndexTable.hpp"

#include <algorithm>
#include <stdexcept>

namespace minigit {

IndexTable::IndexTable(const std::filesystem::path& indexFile)
    : indexFile_(indexFile), entries_(), fileSystem_() {}

std::vector<std::string> IndexTable::files() const {
    return entries_;
}

bool IndexTable::contains(const std::string& path) const {
    // entries_ is always kept sorted, so a binary search is enough.
    return std::binary_search(entries_.begin(), entries_.end(), path);
}

void IndexTable::add(const std::string& path) {
    if (path.empty()) {
        throw std::invalid_argument("cannot add an empty path to the index");
    }
    if (path.find('\\') != std::string::npos) {
        throw std::invalid_argument("index paths must use '/': " + path);
    }

    // Insert at the sorted position, and only if the path is not already listed.
    const auto position = std::lower_bound(entries_.begin(), entries_.end(), path);
    if (position != entries_.end() && *position == path) {
        return;
    }
    entries_.insert(position, path);
}
void IndexTable::load() {
    entries_.clear();

    // A missing index.txt just means nothing is tracked yet.
    if (!std::filesystem::exists(indexFile_)) {
        return;
    }

    if (std::filesystem::is_directory(indexFile_)) {
        throw std::runtime_error("index path is a folder: " + indexFile_.string());
    }

    const std::vector<char> bytes = fileSystem_.readBytes(indexFile_);
    std::string line;
    for (char c : bytes) {
        if (c == '\n') {
            if (!line.empty() && line.back() == '\r') {
                line.pop_back();
            }
            if (!line.empty()) {
                add(line);
            }
            line.clear();
        } else {
            line += c;
        }
    }
    // Last line with no newline at the end
    if (!line.empty() && line.back() == '\r') {
        line.pop_back();
    }
    if (!line.empty()) {
        add(line);
    }
}


} // namespace minigit
