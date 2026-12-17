#pragma once

#include <optional>
#include <string>

namespace minigit {

// One saved commit: its ID, message, the ID of the commit before it, and when it was made.
// The first commit has no parent. time is the commit's local time as "YYYY-MM-DD HH:MM:SS".
// Needed in M4 (commit, log).
struct CommitInfo {
    std::string id;
    std::string message;
    std::optional<std::string> parent;
    std::string time;
};

} // namespace minigit
