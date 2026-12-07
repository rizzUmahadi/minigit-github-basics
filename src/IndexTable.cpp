#include "IndexTable.hpp"

namespace minigit {

IndexTable::IndexTable(const std::filesystem::path& indexFile)
    : indexFile_(indexFile), entries_(), fileSystem_() {}

} // namespace minigit