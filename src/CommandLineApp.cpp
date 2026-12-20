#include "CommandLineApp.hpp"
#include "MiniGitRepository.hpp"
#include "HeadRef.hpp"
#include "RepositoryPaths.hpp"
#include <iostream>
#include <exception>
#include <string>
#include <utility>

namespace minigit {

CommandLineApp::CommandLineApp(const std::filesystem::path& root)
    : root_(root) {}

int CommandLineApp::run(int argc, char* argv[]) const {
    try {
        if (argc < 2) {
            std::cerr << "Error: no command given. Usage: minigit <command>\n";
            return 1;
        }

        const std::string command = argv[1];

        if (command == "init") {
            MiniGitRepository repository(root_);
            const std::string metadataDir = (root_ / ".minigit").string();
            if (repository.isInitialized()) {
                // A valid repository is already here: say so and change nothing.
                std::cout << "MiniGit repository already exists in " << metadataDir
                          << " (nothing changed)\n";
                return 0;
            }
            // Empty folder: creates .minigit. Damaged .minigit: init() throws and
            // the catch below prints "Error: ..." and returns 1.
            repository.init();
            std::cout << "Initialized empty MiniGit repository in " << metadataDir << "\n";
            return 0;
        }
        // minigit add <file>
        if (command == "add") {
            if (argc != 3) {
                std::cerr << "Error: usage is minigit add <file>\n";
                return 1;
            }
            MiniGitRepository repository(root_);
            repository.add(argv[2]);
            std::cout << "Staged " << argv[2] << "\n";
            return 0;
        }
                // minigit log
        if (command == "log") {
            if (argc != 2) {
                std::cerr << "Error: usage is minigit log\n";
                return 1;
            }
            MiniGitRepository repository(root_);
            repository.log();
            return 0;
        }
                // minigit commit -m <message>
        if (command == "commit") {
            if (argc != 4 || std::string(argv[2]) != "-m") {
                std::cerr << "Error: usage is minigit commit -m <message>\n";
                return 1;
            }
            MiniGitRepository repository(root_);
            repository.commit(argv[3]);
            // commit() returns nothing, so read the new ID from HEAD.
            const HeadRef head(RepositoryPaths(root_).headFile());
            std::cout << "Committed " << head.read().value() << ": " << argv[3] << "\n";
            return 0;
        }
        std::cerr << "Error: unknown command '" << command << "'\n";
        return 1;
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << "\n";
        return 1;
    }
}

} // namespace minigit