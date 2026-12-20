#include "CommandLineApp.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

namespace fs = std::filesystem;

namespace {

// Runs the app in `root` with fake arguments and captures what it prints to std::cerr.
int runWithArgs(const fs::path& root, int argc, char* argv[], std::string& errorOutput) {
    std::ostringstream captured;
    std::streambuf* original = std::cerr.rdbuf(captured.rdbuf());

    const minigit::CommandLineApp app(root);
    const int exitCode = app.run(argc, argv);

    std::cerr.rdbuf(original);
    errorOutput = captured.str();
    return exitCode;
}

bool startsWithError(const std::string& text) {
    return text.rfind("Error: ", 0) == 0;
}

} // namespace

int main() {
    char program[] = "minigit";

    // No command: just "minigit"
    {
        char* argv[] = {program};
        std::string errorOutput;
        if (runWithArgs(".", 1, argv, errorOutput) != 1 || !startsWithError(errorOutput)) {
            std::cerr << "no-command test failed\n";
            return 1;
        }
    }
    std::cout << "No-command test passed\n";

    // Unknown command: "minigit status" (not built yet)
    {
        char command[] = "status";
        char* argv[] = {program, command};
        std::string errorOutput;
        if (runWithArgs(".", 2, argv, errorOutput) != 1 || !startsWithError(errorOutput)) {
            std::cerr << "unknown-command test failed\n";
            return 1;
        }
    }
    std::cout << "Unknown-command test passed\n";

    // init in an empty folder, then again on a valid repository, then on a damaged one
    {
        const fs::path root = fs::temp_directory_path() /
            ("cla_test_init_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        fs::remove_all(root);
        fs::create_directories(root);

        char command[] = "init";
        char* argv[] = {program, command};
        std::string errorOutput;

        // Empty folder: returns 0 and creates the layout
        if (runWithArgs(root, 2, argv, errorOutput) != 0 || !errorOutput.empty()) {
            std::cerr << "init test failed: first init did not return 0 cleanly\n";
            fs::remove_all(root);
            return 1;
        }
        if (!fs::is_directory(root / ".minigit" / "stage") ||
            !fs::is_directory(root / ".minigit" / "commits") ||
            !fs::exists(root / ".minigit" / "HEAD") ||
            !fs::exists(root / ".minigit" / "index.txt")) {
            std::cerr << "init test failed: .minigit layout was not created\n";
            fs::remove_all(root);
            return 1;
        }

        // Valid repository already there: prints a message, returns 0, changes nothing
        {
            std::ofstream head(root / ".minigit" / "HEAD", std::ios::binary);
            head << "1";
        }
        if (runWithArgs(root, 2, argv, errorOutput) != 0 || !errorOutput.empty()) {
            std::cerr << "init test failed: init on a valid repository should return 0 without an error\n";
            fs::remove_all(root);
            return 1;
        }
        if (fs::file_size(root / ".minigit" / "HEAD") != 1) {
            std::cerr << "init test failed: init on a valid repository changed HEAD\n";
            fs::remove_all(root);
            return 1;
        }

        // Damaged .minigit (HEAD missing): prints Error:, returns 1, does not recreate HEAD
        fs::remove(root / ".minigit" / "HEAD");
        if (runWithArgs(root, 2, argv, errorOutput) != 1 || !startsWithError(errorOutput)) {
            std::cerr << "init test failed: damaged .minigit should print Error: and return 1\n";
            fs::remove_all(root);
            return 1;
        }
        if (fs::exists(root / ".minigit" / "HEAD")) {
            std::cerr << "init test failed: init recreated HEAD in a damaged .minigit\n";
            fs::remove_all(root);
            return 1;
        }
        fs::remove_all(root);
    }
    std::cout << "Init command test passed\n";

    // add command
    {
        const fs::path root = fs::temp_directory_path() /
            ("cla_test_add_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        fs::remove_all(root);
        fs::create_directories(root);

        char add[] = "add";
        char notes[] = "notes.txt";
        char other[] = "other.txt";
        char missing[] = "missing.txt";
        char init[] = "init";
        std::string errorOutput;

        // add before init fails with Error:
        {
            char* argv[] = {program, add, notes};
            if (runWithArgs(root, 3, argv, errorOutput) != 1 || !startsWithError(errorOutput)) {
                std::cerr << "add test failed: add before init should print Error: and return 1\n";
                fs::remove_all(root);
                return 1;
            }
        }

        // set up the repository and a file to stage
        {
            char* argv[] = {program, init};
            runWithArgs(root, 2, argv, errorOutput);
            std::ofstream out(root / "notes.txt", std::ios::binary);
            out << "hello";
        }

        // add with no file fails
        {
            char* argv[] = {program, add};
            if (runWithArgs(root, 2, argv, errorOutput) != 1 || !startsWithError(errorOutput)) {
                std::cerr << "add test failed: add with no file should print Error: and return 1\n";
                fs::remove_all(root);
                return 1;
            }
        }

        // add with two files fails
        {
            char* argv[] = {program, add, notes, other};
            if (runWithArgs(root, 4, argv, errorOutput) != 1 || !startsWithError(errorOutput)) {
                std::cerr << "add test failed: add with two files should print Error: and return 1\n";
                fs::remove_all(root);
                return 1;
            }
        }

        // add of a missing file fails
        {
            char* argv[] = {program, add, missing};
            if (runWithArgs(root, 3, argv, errorOutput) != 1 || !startsWithError(errorOutput)) {
                std::cerr << "add test failed: add of a missing file should print Error: and return 1\n";
                fs::remove_all(root);
                return 1;
            }
        }

        // successful add returns 0 and stages the file
        {
            char* argv[] = {program, add, notes};
            if (runWithArgs(root, 3, argv, errorOutput) != 0) {
                std::cerr << "add test failed: add after init should return 0\n";
                fs::remove_all(root);
                return 1;
            }
            if (!fs::exists(root / ".minigit" / "stage" / "notes.txt")) {
                std::cerr << "add test failed: notes.txt was not staged\n";
                fs::remove_all(root);
                return 1;
            }
        }

        fs::remove_all(root);
    }
    std::cout << "Add command test passed\n";
    // commit command
    {
        const fs::path root = fs::temp_directory_path() /
            ("cla_test_commit_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        fs::remove_all(root);
        fs::create_directories(root);

        char commit[] = "commit";
        char dashM[] = "-m";
        char dashX[] = "-x";
        char message[] = "first message";
        char extra[] = "extra";
        char add[] = "add";
        char notes[] = "notes.txt";
        char init[] = "init";
        const std::string usage = "Error: usage is minigit commit -m <message>\n";
        std::string errorOutput;

        // commit with no -m fails with the usage message
        {
            char* argv[] = {program, commit};
            if (runWithArgs(root, 2, argv, errorOutput) != 1 || errorOutput != usage) {
                std::cerr << "commit test failed: commit with no -m should print the usage error and return 1\n";
                fs::remove_all(root);
                return 1;
            }
        }

        // commit -m with no message fails with the usage message
        {
            char* argv[] = {program, commit, dashM};
            if (runWithArgs(root, 3, argv, errorOutput) != 1 || errorOutput != usage) {
                std::cerr << "commit test failed: commit -m with no message should print the usage error and return 1\n";
                fs::remove_all(root);
                return 1;
            }
        }

        // a wrong flag fails with the usage message
        {
            char* argv[] = {program, commit, dashX, message};
            if (runWithArgs(root, 4, argv, errorOutput) != 1 || errorOutput != usage) {
                std::cerr << "commit test failed: commit with a wrong flag should print the usage error and return 1\n";
                fs::remove_all(root);
                return 1;
            }
        }

        // extra arguments fail with the usage message
        {
            char* argv[] = {program, commit, dashM, message, extra};
            if (runWithArgs(root, 5, argv, errorOutput) != 1 || errorOutput != usage) {
                std::cerr << "commit test failed: commit with extra arguments should print the usage error and return 1\n";
                fs::remove_all(root);
                return 1;
            }
        }

        // commit before init reaches the repository and fails with Error:
        {
            char* argv[] = {program, commit, dashM, message};
            if (runWithArgs(root, 4, argv, errorOutput) != 1 || !startsWithError(errorOutput)) {
                std::cerr << "commit test failed: commit before init should print Error: and return 1\n";
                fs::remove_all(root);
                return 1;
            }
        }

        // set up the repository and a file to stage
        {
            char* argv[] = {program, init};
            runWithArgs(root, 2, argv, errorOutput);
            std::ofstream out(root / "notes.txt", std::ios::binary);
            out << "hello";
        }

        // commit with nothing staged fails with Error:
        {
            char* argv[] = {program, commit, dashM, message};
            if (runWithArgs(root, 4, argv, errorOutput) != 1 || !startsWithError(errorOutput)) {
                std::cerr << "commit test failed: commit with nothing staged should print Error: and return 1\n";
                fs::remove_all(root);
                return 1;
            }
        }

        // successful commit returns 0 and prints "Committed <id>: <message>" to stdout
        {
            char* addArgv[] = {program, add, notes};
            runWithArgs(root, 3, addArgv, errorOutput);

            std::ostringstream capturedOut;
            std::streambuf* originalOut = std::cout.rdbuf(capturedOut.rdbuf());
            char* argv[] = {program, commit, dashM, message};
            const int exitCode = runWithArgs(root, 4, argv, errorOutput);
            std::cout.rdbuf(originalOut);

            if (exitCode != 0 || !errorOutput.empty()) {
                std::cerr << "commit test failed: commit after add should return 0 without an error\n";
                fs::remove_all(root);
                return 1;
            }
            if (capturedOut.str().find("Committed 1: first message\n") == std::string::npos) {
                std::cerr << "commit test failed: commit should print \"Committed 1: first message\" to stdout\n";
                fs::remove_all(root);
                return 1;
            }
        }

        fs::remove_all(root);
    }
    std::cout << "Commit command test passed\n";
        // log command
    {
        const fs::path root = fs::temp_directory_path() /
            ("cla_test_log_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        fs::remove_all(root);
        fs::create_directories(root);

        char log[] = "log";
        char extra[] = "extra";
        char init[] = "init";
        char add[] = "add";
        char notes[] = "notes.txt";
        char commit[] = "commit";
        char dashM[] = "-m";
        char message[] = "first message";
        std::string errorOutput;

        // log with an extra argument fails with the usage message
        {
            char* argv[] = {program, log, extra};
            if (runWithArgs(root, 3, argv, errorOutput) != 1 ||
                errorOutput != "Error: usage is minigit log\n") {
                std::cerr << "log test failed: log with extra arguments should print the usage error and return 1\n";
                fs::remove_all(root);
                return 1;
            }
        }

        // log before init reaches the repository and fails with Error:
        {
            char* argv[] = {program, log};
            if (runWithArgs(root, 2, argv, errorOutput) != 1 || !startsWithError(errorOutput)) {
                std::cerr << "log test failed: log before init should print Error: and return 1\n";
                fs::remove_all(root);
                return 1;
            }
        }

        // log after init (no commits yet) returns 0
        {
            char* initArgv[] = {program, init};
            runWithArgs(root, 2, initArgv, errorOutput);
            char* argv[] = {program, log};
            if (runWithArgs(root, 2, argv, errorOutput) != 0 || !errorOutput.empty()) {
                std::cerr << "log test failed: log after init should return 0 without an error\n";
                fs::remove_all(root);
                return 1;
            }
        }

        // log after a commit returns 0 and prints the commit to stdout
        {
            {
                std::ofstream out(root / "notes.txt", std::ios::binary);
                out << "hello";
            }
            char* addArgv[] = {program, add, notes};
            runWithArgs(root, 3, addArgv, errorOutput);
            char* commitArgv[] = {program, commit, dashM, message};
            runWithArgs(root, 4, commitArgv, errorOutput);

            std::ostringstream capturedOut;
            std::streambuf* originalOut = std::cout.rdbuf(capturedOut.rdbuf());
            char* argv[] = {program, log};
            const int exitCode = runWithArgs(root, 2, argv, errorOutput);
            std::cout.rdbuf(originalOut);

            if (exitCode != 0 || !errorOutput.empty()) {
                std::cerr << "log test failed: log after a commit should return 0 without an error\n";
                fs::remove_all(root);
                return 1;
            }
            if (capturedOut.str().find("commit 1\n") == std::string::npos ||
                capturedOut.str().find("    first message\n") == std::string::npos) {
                std::cerr << "log test failed: log after a commit should print the commit ID and message to stdout\n";
                fs::remove_all(root);
                return 1;
            }
        }

        fs::remove_all(root);
    }
    std::cout << "Log command test passed\n";
    return 0;
}