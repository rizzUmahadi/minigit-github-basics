// Tests for IndexTable::add(), contains() and files() (M3).
// These work only on the in-memory list, so no files are touched.
#include "IndexTable.hpp"

#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

bool throwsInvalidArgument(minigit::IndexTable& table, const std::string& path) {
    try {
        table.add(path);
    } catch (const std::invalid_argument&) {
        return true;
    }
    return false;
}

} // namespace

int main() {
    // A new table has no entries
    {
        const minigit::IndexTable table("index.txt");
        if (!table.files().empty() || table.contains("notes.txt")) {
            std::cerr << "a new IndexTable should be empty\n";
            return 1;
        }
    }
    std::cout << "empty table test passed\n";

    // add() keeps the list sorted, whatever order paths are added in
    {
        minigit::IndexTable table("index.txt");
        table.add("notes.txt");
        table.add("docs/plan.txt");
        table.add("a.txt");
        const std::vector<std::string> expected = {"a.txt", "docs/plan.txt", "notes.txt"};
        if (table.files() != expected) {
            std::cerr << "add() should keep entries sorted\n";
            return 1;
        }
    }
    std::cout << "sorted order test passed\n";

    // Adding the same path again does not create a duplicate
    {
        minigit::IndexTable table("index.txt");
        table.add("notes.txt");
        table.add("notes.txt");
        if (table.files() != std::vector<std::string>{"notes.txt"}) {
            std::cerr << "add() should not add a duplicate\n";
            return 1;
        }
    }
    std::cout << "no duplicate test passed\n";

    // contains() finds listed paths, including subfolder paths, and nothing else
    {
        minigit::IndexTable table("index.txt");
        table.add("docs/plan.txt");
        table.add("notes.txt");
        if (!table.contains("docs/plan.txt") || !table.contains("notes.txt")) {
            std::cerr << "contains() missed a listed path\n";
            return 1;
        }
        if (table.contains("missing.txt") || table.contains("docs") || table.contains("plan.txt")) {
            std::cerr << "contains() matched a path that is not listed\n";
            return 1;
        }
    }
    std::cout << "contains test passed\n";

    // Error cases: an empty path or a path with backslashes is rejected and nothing changes
    {
        minigit::IndexTable table("index.txt");
        table.add("notes.txt");
        if (!throwsInvalidArgument(table, "") || !throwsInvalidArgument(table, "docs\\plan.txt")) {
            std::cerr << "add() should reject an empty path and a path with backslashes\n";
            return 1;
        }
        if (table.files() != std::vector<std::string>{"notes.txt"}) {
            std::cerr << "a rejected add() changed the list\n";
            return 1;
        }
    }
    std::cout << "rejected path test passed\n";

    return 0;
}
