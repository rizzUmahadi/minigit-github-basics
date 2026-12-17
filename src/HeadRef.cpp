#include "HeadRef.hpp"

namespace minigit {

    HeadRef::HeadRef(const std::filesystem::path& headFile)
    : headFile_(headFile), fileSystem_() {}
    
}