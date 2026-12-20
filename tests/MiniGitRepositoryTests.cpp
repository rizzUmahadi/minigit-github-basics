#include "FileSystem.hpp"
#include "MiniGitRepository.hpp"

#include <filesystem>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <vector>
#include <string>

namespace fs = std::filesystem;

namespace
{

    fs::path freshTempDir(const char *name)
    {
        const fs::path dir = fs::temp_directory_path() / name;
        fs::remove_all(dir);
        fs::create_directories(dir);
        return dir;
    }

    int fail(const char *message, const fs::path &dir)
    {
        std::cerr << message << "\n";
        fs::remove_all(dir);
        return 1;
    }

} // namespace

int main()
{
    const minigit::FileSystem fileSystem;

    // Empty folder: not initialized
    {
        const fs::path root = freshTempDir("mgr_test_empty");
        const minigit::MiniGitRepository repo(root);
        if (repo.isInitialized())
            return fail("empty folder test failed: expected false", root);
        fs::remove_all(root);
    }
    std::cout << "Empty folder test passed\n";

    // Only .minigit, no HEAD or index.txt: not initialized
    {
        const fs::path root = freshTempDir("mgr_test_partial");
        fs::create_directories(root / ".minigit");
        const minigit::MiniGitRepository repo(root);
        if (repo.isInitialized())
            return fail("partial .minigit test failed: expected false", root);
        fs::remove_all(root);
    }
    std::cout << "Partial .minigit test passed\n";

    // Fresh init creates the full layout, with empty HEAD and index.txt
    {
        const fs::path root = freshTempDir("mgr_test_init");
        minigit::MiniGitRepository repo(root);
        repo.init();
        const fs::path meta = root / ".minigit";
        if (!fs::is_directory(meta))
            return fail("init test failed: .minigit missing", root);
        if (!fs::is_directory(meta / "stage"))
            return fail("init test failed: stage/ missing", root);
        if (!fs::is_directory(meta / "commits"))
            return fail("init test failed: commits/ missing", root);
        if (!fs::is_regular_file(meta / "HEAD"))
            return fail("init test failed: HEAD missing", root);
        if (!fs::is_regular_file(meta / "index.txt"))
            return fail("init test failed: index.txt missing", root);
        if (fs::file_size(meta / "HEAD") != 0)
            return fail("init test failed: HEAD not empty", root);
        if (fs::file_size(meta / "index.txt") != 0)
            return fail("init test failed: index.txt not empty", root);
        if (!repo.isInitialized())
            return fail("init test failed: isInitialized() false after init", root);
        fs::remove_all(root);
    }
    std::cout << "Fresh init test passed\n";

    // Init twice: throws and changes nothing
    {
        const fs::path root = freshTempDir("mgr_test_twice");
        minigit::MiniGitRepository repo(root);
        repo.init();
        const fs::path head = root / ".minigit" / "HEAD";
        const std::vector<char> marker = {'0', '0', '1'};
        fileSystem.writeBytes(head, marker);

        bool threw = false;
        try
        {
            repo.init();
        }
        catch (const std::runtime_error &)
        {
            threw = true;
        }
        if (!threw)
            return fail("init twice test failed: second init did not throw", root);
        if (fileSystem.readBytes(head) != marker)
            return fail("init twice test failed: HEAD was changed", root);
        fs::remove_all(root);
    }
    std::cout << "Init twice test passed\n";

    // Damaged .minigit (HEAD deleted): not initialized, init throws, index.txt kept
    {
        const fs::path root = freshTempDir("mgr_test_damaged");
        minigit::MiniGitRepository repo(root);
        repo.init();
        fs::remove(root / ".minigit" / "HEAD");

        if (repo.isInitialized())
            return fail("damaged test failed: expected false", root);
        bool threw = false;
        try
        {
            repo.init();
        }
        catch (const std::runtime_error &)
        {
            threw = true;
        }
        if (!threw)
            return fail("damaged test failed: init did not throw", root);
        if (fs::exists(root / ".minigit" / "HEAD"))
            return fail("damaged test failed: init recreated HEAD", root);
        if (!fs::exists(root / ".minigit" / "index.txt"))
            return fail("damaged test failed: index.txt removed", root);
        fs::remove_all(root);
    }
    std::cout << "Damaged .minigit test passed\n";

    // Add copies exact bytes, creates nested staging directories, and updates a
    // sorted, duplicate-free index when the same file is staged again.
    {
        const fs::path root = freshTempDir("mgr_test_add");
        minigit::MiniGitRepository repo(root);
        repo.init();
        fs::create_directories(root / "docs");

        const std::vector<char> initialBytes = {'a', '\0', 'b', '\r', '\n'};
        fileSystem.writeBytes(root / "docs" / "notes.txt", initialBytes);
        repo.add("docs/notes.txt");

        if (fileSystem.readBytes(root / ".minigit" / "stage" / "docs" / "notes.txt") != initialBytes)
        {
            return fail("add test failed: staged bytes differ from working file", root);
        }
        const std::vector<char> expectedIndex = {
            'd', 'o', 'c', 's', '/', 'n', 'o', 't', 'e', 's', '.', 't', 'x', 't', '\n'};
        if (fileSystem.readBytes(root / ".minigit" / "index.txt") != expectedIndex)
        {
            return fail("add test failed: index path was not normalized", root);
        }

        repo.add("docs/notes.txt");
        const std::vector<char> modifiedBytes = {'m', '\0', 'o', 'd'};
        fileSystem.writeBytes(root / "docs" / "notes.txt", modifiedBytes);
        repo.add("docs/notes.txt");
        fileSystem.writeBytes(root / "z.txt", {'z'});
        repo.add("z.txt");

        if (fileSystem.readBytes(root / ".minigit" / "stage" / "docs" / "notes.txt") != modifiedBytes)
        {
            return fail("add test failed: re-staging did not update staged bytes", root);
        }
        const std::vector<char> savedIndex = fileSystem.readBytes(root / ".minigit" / "index.txt");
        const std::string indexContents(savedIndex.begin(), savedIndex.end());
        if (indexContents != "docs/notes.txt\nz.txt\n")
        {
            return fail("add test failed: index is not sorted and duplicate-free", root);
        }
        fs::remove_all(root);
    }
    std::cout << "Add staging test passed\n";

    // Add rejects uninitialized repositories, invalid paths, and non-files.
    {
        const fs::path root = freshTempDir("mgr_test_add_errors");
        minigit::MiniGitRepository repo(root);
        bool uninitializedThrew = false;
        try
        {
            repo.add("notes.txt");
        }
        catch (const std::runtime_error &)
        {
            uninitializedThrew = true;
        }
        if (!uninitializedThrew)
            return fail("add error test failed: uninitialized repository was accepted", root);

        repo.init();
        fs::create_directories(root / "folder");
        fileSystem.writeBytes(root / "notes.txt", {'n'});
        const std::vector<std::string> invalidPaths = {
            "", "missing.txt", "folder", "../outside.txt",
            fs::absolute(root / "notes.txt").string(), ".minigit/index.txt", ".git/config"};
        for (const std::string &path : invalidPaths)
        {
            bool threw = false;
            try
            {
                repo.add(path);
            }
            catch (const std::exception &)
            {
                threw = true;
            }
            if (!threw)
                return fail("add error test failed: invalid path was accepted", root);
        }
        fs::remove_all(root);
    }
    std::cout << "Add error tests passed\n";

        // Log: throws when not initialized, prints "No commits yet" for an empty HEAD,
    // and prints commits newest first without changing any file.
    {
        const fs::path root = freshTempDir("mgr_test_log");
        minigit::MiniGitRepository repo(root);

        std::string errorMessage;
        // Runs log() with std::cout redirected, so the test can read what was printed.
        auto captureLog = [&repo, &errorMessage](bool &threw) {
            std::ostringstream captured;
            std::streambuf *oldBuffer = std::cout.rdbuf(captured.rdbuf());
            threw = false;
            try
            {
                repo.log();
            }
            catch (const std::runtime_error &error)
            {
                threw = true;
                errorMessage = error.what();
            }
            std::cout.rdbuf(oldBuffer);
            return captured.str();
        };
        // Writes .minigit/commits/<id>/ by hand, in the format from docs/storage-format.md.
        auto writeText = [&fileSystem](const fs::path &path, const std::string &text) {
            fileSystem.writeBytes(path, std::vector<char>(text.begin(), text.end()));
        };

        bool threw = false;
        std::string output = captureLog(threw);
        if (!threw)
            return fail("log test failed: uninitialized repository did not throw", root);
        if (errorMessage != "not an initialized MiniGit repository")
            return fail("log test failed: uninitialized repository threw the wrong message", root);
        if (!output.empty())
            return fail("log test failed: uninitialized repository printed output", root);

        repo.init();
        output = captureLog(threw);
        if (threw)
            return fail("log test failed: empty HEAD threw", root);
        if (output != "No commits yet\n")
            return fail("log test failed: empty HEAD did not print 'No commits yet'", root);

        const fs::path commits = root / ".minigit" / "commits";
        fs::create_directories(commits / "1");
        writeText(commits / "1" / "message.txt", "first");
        writeText(commits / "1" / "time.txt", "2026-12-19 10:00:00");
        writeText(commits / "1" / "parent.txt", "");
        writeText(root / ".minigit" / "HEAD", "1");
        output = captureLog(threw);
        if (threw)
            return fail("log test failed: one commit threw", root);
        if (output != "commit 1\nTime: 2026-12-19 10:00:00\n\n    first\n")
            return fail("log test failed: one commit printed the wrong text", root);

        fs::create_directories(commits / "2");
        writeText(commits / "2" / "message.txt", "second");
        writeText(commits / "2" / "time.txt", "2026-12-19 11:30:00");
        writeText(commits / "2" / "parent.txt", "1");
        writeText(root / ".minigit" / "HEAD", "2");
        const std::vector<char> headBefore = fileSystem.readBytes(root / ".minigit" / "HEAD");
        const std::vector<char> indexBefore = fileSystem.readBytes(root / ".minigit" / "index.txt");
        output = captureLog(threw);
        if (threw)
            return fail("log test failed: two commits threw", root);
        if (output != "commit 2\nTime: 2026-12-19 11:30:00\n\n    second\n"
                      "\n"
                      "commit 1\nTime: 2026-12-19 10:00:00\n\n    first\n")
            return fail("log test failed: two commits were not printed newest first", root);
        if (fileSystem.readBytes(root / ".minigit" / "HEAD") != headBefore)
            return fail("log test failed: HEAD was changed", root);
        if (fileSystem.readBytes(root / ".minigit" / "index.txt") != indexBefore)
            return fail("log test failed: index.txt was changed", root);
        fs::remove_all(root);
    }
    std::cout << "Log tests passed\n";
    
    return 0;
}