#include "IndexTable.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

namespace {

std::filesystem::path makeTestRoot()
{
    return std::filesystem::temp_directory_path() /
           ("minigit-index-table-test-" +
            std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
}

bool checkConstruction(const std::filesystem::path& indexFile)
{
    try
    {
        const minigit::IndexTable table(indexFile);
    }
    catch (const std::exception& error)
    {
        std::cerr << "IndexTable construction failed for " << indexFile << ": " << error.what() << '\n';
        return false;
    }

    return true;
}

} 

int main()
{
    const auto testRoot = makeTestRoot();
    const auto existingFile = testRoot / "existing-index.txt";
    const std::string originalContents = "tracked.txt\n";

    try
    {
        std::filesystem::create_directories(testRoot);
        {
            std::ofstream output(existingFile, std::ios::binary);
            output << originalContents;
        }

        const auto missingFile = testRoot / "missing-index.txt";
        const auto nestedFile = testRoot / "missing" / "nested" / "index.txt";

        if (!checkConstruction(existingFile) ||
            !checkConstruction(missingFile) ||
            !checkConstruction(nestedFile) ||
            !checkConstruction(std::filesystem::path("relative-index.txt")))
        {
            std::filesystem::remove_all(testRoot);
            return 1;
        }

        if (!std::filesystem::exists(existingFile) ||
            std::filesystem::exists(missingFile) ||
            std::filesystem::exists(nestedFile.parent_path()))
        {
            std::cerr << "IndexTable construction changed disk state\n";
            std::filesystem::remove_all(testRoot);
            return 1;
        }

        std::ifstream input(existingFile, std::ios::binary);
        const std::string contents((std::istreambuf_iterator<char>(input)),
                                   std::istreambuf_iterator<char>());
        if (contents != originalContents)
        {
            std::cerr << "IndexTable construction modified an existing index file\n";
            std::filesystem::remove_all(testRoot);
            return 1;
        }
    }
    catch (const std::exception& error)
    {
        std::filesystem::remove_all(testRoot);
        std::cerr << "IndexTable constructor test failed: " << error.what() << '\n';
        return 1;
    }

    std::filesystem::remove_all(testRoot);
    std::cout << "IndexTable constructor tests passed\n";
    return 0;
}