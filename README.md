# CSC350 MiniGit Project

MiniGit is a small version control tool written in C++. It copies the basic ideas of Git, letting you start a repository, stage files, save commits and view the history.

## Windows setup

Install Visual Studio 2022 with **Desktop development with C++** and the CMake tools. Clone with GitHub Desktop, then open the project folder in Visual Studio. Use the CMake configure/build buttons or a Developer PowerShell from the repository root.

## Build and run tests

From the repository root:

```powershell
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```
After building, the program is at `build/Release/minigit.exe` on Windows and `build/minigit` on Mac and Linux. Run it from inside the project folder you want to track.

## Commands

1. `minigit init` creates the `.minigit/` folder with an empty `HEAD`, `index.txt`, `stage/` and `commits/`. Running it again in a valid  changes nothing.
2. `minigit add <file>` copies the file's current contents into `.minigit/stage/` and lists its path in `index.txt`.
3. `minigit commit -m "<message>"` saves a snapshot of every tracked file in `.minigit/commits/<id>/`, updates `HEAD`, and empties the stage. 
4. `minigit log` prints every commit, newest first, with its ID, time and message. 

Any error prints `Error: <message>` and exits with code 1.

## Storage format

See [`docs/storage-format.md`](docs/storage-format.md) for how MiniGit lays out the `.minigit/` folder and what each command reads and writes.