# MiniGit Storage Format

This document describes the layout of `.minigit/`, what each file and folder stores, and which commands create or modify each item.

## 1. `.minigit/` Directory & File Layout

When `minigit init` runs in a fresh directory, MiniGit creates a `.minigit/` directory inside the project root (`<project-root>/.minigit`):

```text
<project-root>/
├── .minigit/
│   ├── HEAD
│   ├── index.txt
│   ├── stage/
│   └── commits/
└── <project files...>
```

## 2. Contents & Command Responsibilities

| Path inside `.minigit/` | What It Holds | Created / Changed By |
| :--- | :--- | :--- |
| `.minigit/` | Metadata root directory for the repository (`metadataRoot()`). Checked by `isInitialized()` to verify whether the repository exists. | Created by `init`; skipped by `WorkingTree` when scanning project files. |
| `HEAD` | Stores the reference/ID of the latest commit. Initialized as an empty (0-byte) file before the first commit. | Created as an empty file by `init`; updated after a commit completes (`commit` / `HeadRef`). |
| `index.txt` | Lists tracked/staged file paths (one relative path per line). Initialized as an empty (0-byte) file with 0 tracked paths. | Created as an empty file by `init`; updated when staging (`add`) or committing (`commit` / `IndexTable`). |
| `stage/` | Staging area holding copies of staged files prior to committing. | Created empty by `init`; populated by `add` and cleared/updated during `commit`. |
| `commits/` | Stores saved commit snapshots and metadata. | Created empty by `init`; written to by `commit` and read by `log` / `status`. |

## 3. What `minigit init` does in each case

| Case | Output | Exit code | Changes on disk |
| :--- | :--- | :--- | :--- |
| Empty folder (no `.minigit/`) | `Initialized empty MiniGit repository in <root>/.minigit` | 0 | Creates `.minigit/`, `stage/`, `commits/`, and empty `HEAD` and `index.txt` |
| Valid repository already there (`.minigit/`, `HEAD` and `index.txt` all present) | `MiniGit repository already exists in <root>/.minigit (nothing changed)` | 0 | None |
| Damaged `.minigit/` (exists, but `HEAD` or `index.txt` is missing) | `Error: damaged repository: ...` | 1 | None. MiniGit never overwrites or repairs existing repository data |

`MiniGitRepository::isInitialized()` is true only in the "valid repository" case. `MiniGitRepository::init()` throws `std::runtime_error` whenever `.minigit/` already exists, so it can never overwrite data. `CommandLineApp::run()` checks `isInitialized()` first to print the friendly message, and turns any exception into `Error: <message>` with exit code 1.

Any other command (for example `minigit status`) prints `Error: unknown command ...` and exits with 1 until its milestone is built. Running `minigit` with no command prints `Error: no command given ...` and exits with 1.

## 4. Commit storage format

One commit is stored in `.minigit/commits/<id>/`:

```text
.minigit/
├── HEAD
├── index.txt
├── stage/
└── commits/
    └── <id>/
        ├── files/
        │   └── <path>
        ├── message.txt
        ├── time.txt
        ├── parent.txt
        └── index.txt
```

- `files/<path>` is a complete snapshot entry for every tracked file. Paths use `/` separators even on Windows.
- `message.txt` contains the commit message.
- `time.txt` contains the local commit time in `YYYY-MM-DD HH:MM:SS` format.
- `parent.txt` contains the previous commit ID. It is a zero-length/empty file for the first commit.
- `index.txt` is a copy of `.minigit/index.txt` at commit time.

After a commit succeeds, `HEAD` contains the new commit ID. `nextId()` counts folders in `.minigit/commits/` and adds `1`; it does not store a separate next-ID value. The `stage/` directory is emptied after a commit.

For every file in `index.txt`, the commit snapshot follows this rule:

1. Copy the file from `.minigit/stage/<path>` if it exists in the stage.
2. Otherwise, copy it from the parent commit's `files/<path>`.

This makes unchanged tracked files remain in each new snapshot.

## 5. `minigit commit -m "<message>"` cases

| Case | Output | Exit code | Disk behavior |
| :--- | :--- | :--- | :--- |
| First commit | `Committed 1: <message>` | `0` | Creates `commits/1/`, snapshots every tracked file, writes the message, time, empty parent, and index copy, sets `HEAD` to `1`, and empties `stage/`. |
| Later commit | `Committed <id>: <message>` | `0` | Gets the next ID, sets `parent.txt` to the previous `HEAD`, creates the snapshot, updates `HEAD`, and empties `stage/`. |
| File not changed since the previous commit | No extra output is required | `0` | Copies the file from the parent commit's `files/<path>` into the new snapshot. |
| Nothing staged | `Error: nothing to commit` | `1` | Nothing is created or changed. |
| No message (`commit` or `-m` with empty text) | `Error: <message>` | `1` | Nothing is created or changed. |
| Not an initialized repository | `Error: not an initialized MiniGit repository` | `1` | Nothing is created or changed. |

The commit folder is staged as a temporary folder and renamed only after snapshot and metadata writes succeed. A failed commit must not leave a partial commit folder.

## 6. `minigit log` storage and cases

Log reads `HEAD`, then follows the commit chain:

```text
HEAD -> CommitStore::history() -> CommitStore::info() -> parent
```

`CommitStore::history()` starts at the commit ID in `HEAD` and walks newest to oldest. `CommitStore::info()` reads `message.txt`, `time.txt`, and `parent.txt`. Walking stops when `parent.txt` is empty.

Each displayed commit includes its ID, time, and message, with the newest commit printed first:

```text
commit <id>
Time: <YYYY-MM-DD HH:MM:SS>

    <message>
```

| Case | Output | Exit code |
| :--- | :--- | :--- |
| One or more commits | Commits newest first, each with ID, time, and message | `0` |
| No commits yet | `No commits yet` | `0` |
| Not an initialized repository | `Error: not an initialized MiniGit repository` | `1` |

