# FolderSizes: disk usage app for Haiku OS

## Context

The user wants a graphical Haiku app that shows folder and file sizes, like the Windows tree-size tool in their screenshot. It scans either a whole drive or a chosen folder. Haiku's bundled DiskUsage only shows a ring chart, with no sortable tree or columns.

**Decisions made by the user**
- Native C++ using Haiku's own API
- Target: 64-bit Haiku (x86_64) install or VM
- Extras in version 1: largest files view, Open in Tracker, Move to Trash, Export to CSV

**Main constraint:** Windows cannot compile this. The code is written here, then built and tested by the user on Haiku. Expect a round or two of fixing compiler errors from pasted output.

## What the user sees

- **Top bar:** drive menu, `Choose folder…`, `Scan` / `Stop`, progress bar and status text; total, used and free space for the selected volume.
- **Tree View tab:** Name, % of Parent (drawn bar), Size, Allocated, Items, Files, Folders, Modified. Sorted by Allocated, largest first.
- **File View tab:** the 1,000 largest files, with name, size, allocated, modified and folder.
- **Right-click menu on both tabs:** Open in Tracker, Move to Trash. Double-clicking a file, or any File View row, also shows it in Tracker.
- **File menu:** Export to CSV, Quit.

## Files

All go in a new `FolderSizes/` folder in the session's working directory.

| File | Purpose |
|---|---|
| `Makefile` | Haiku generic makefile: `NAME`, `SRCS`, `RDEFS`, `LIBS = be tracker columnlistview $(STDCPPLIBS)`, private `interface` and `shared` include paths; ends by including `makefile-engine` |
| `FolderSizes.rdef` | App signature and version |
| `App.cpp/.h` | `BApplication`; accepts a folder dropped on the app or passed as an argument |
| `MainWindow.cpp/.h` | Layout, menus, message handling, tabs |
| `SizeNode.cpp/.h` | In-memory tree: name, size, allocated, file and folder counts, modified time, parent, children |
| `Scanner.cpp/.h` | Background `BLooper` that builds the tree |
| `SizeTreeView.cpp/.h` | `BColumnListView` subclass, row class and columns |
| `FileActions.cpp/.h` | Show in Tracker, Move to Trash |
| `CsvExporter.cpp/.h` | CSV writing |
| `README.md` | Build and run steps |
| `Claude_Plan.md` | Summary of this plan (required by the user's global rules) |

Every code block gets an explanatory comment, and readability is preferred over brevity (global rules).

## Design points that matter

**Scanning**
- Runs off the window thread. It sends throttled progress messages, checks a stop flag on every entry, and hands the finished tree to the window. Stopping discards the partial tree and keeps the previous results.
- Uses `lstat`: size is `st_size`, allocated is `st_blocks * 512`. Symlinks are not followed.
- Hard-linked files are counted once, tracked by device and inode when `st_nlink > 1`.
- **Do not simply stop at device changes.** `/boot/system` is a separate packagefs mount, but some folders inside it (such as `packages`) should really live on the boot volume. Descend into packagefs, count only files on the scanned volume, and skip any other mounted volume.
- If the user picks a folder that is itself on packagefs, count its files too, and note in the status text that those sizes are uncompressed package contents.
- Unreadable folders are skipped and counted in the status text.
- Drive progress is bytes scanned / bytes used. Folder scans show an indeterminate status with a running item count.

**Tree view**
- Rows are created only when a folder is expanded, so large drives stay responsive. The row class overrides `HasLatch()`; the view overrides the virtual `ExpandOrCollapse()`, adds the children, then calls the base version. It must ignore rows without children, since the right-arrow key may call it on them.
- Clicks go to an internal child view, so right-click is handled in `BColumn::MouseDown`, with `SetWantsEvents(true)` set explicitly on every column (`BColumn` leaves it uninitialised).
- `% of Parent` is a custom column that overrides `DrawField`, `CompareFields` and `AcceptsField`.
- Rows own their fields, and `Clear()` deletes the rows. Rows only point to `SizeNode`s, so always clear both views before freeing the tree.

**Move to Trash**
- Always asks first, showing the path and size. Never deletes permanently.
- Follows Haiku's own `trash` command: find that volume's trash folder with `find_directory(B_TRASH_DIRECTORY, …)`, pick a free name, `rename`, then write the `_trk/original_path` attribute so Tracker can restore the item.
- Disabled during a scan, and refused for volume roots, `/boot/system`, the home folder and items already in Trash.
- On success, subtracts the item from its parent folders' totals and updates both views. On failure, shows the error and changes nothing.

**Show in Tracker:** open the parent folder by sending `B_REFS_RECEIVED` to `application/x-vnd.Be-TRAK`, and select the item if Tracker's messages allow it. Opening the folder alone is the fallback.

**CSV:** the full tree, one row per item, with path, type, exact byte sizes, counts and modified date. Quotes, commas and line breaks are escaped.

## Build order

1. Write `Claude_Plan.md`, `Makefile`, `.rdef`, `App`, and an empty `MainWindow`. This confirms the toolchain and that `libcolumnlistview.a` links.
2. `SizeNode`, `Scanner`, drive and folder selection, progress and Stop.
3. Tree View with all columns, sorting and expand-on-demand.
4. File View, Tracker, Trash and CSV.
5. `README.md`.

All the source is written in one pass. If the first build fails, fix the problems in the order above.

## To confirm on the first Haiku build

- `ColumnListView.h` is a private Haiku header. It comes with the `haiku_devel` package; the exact install path and library name still need checking.
- The mouse and expand behaviour above is partly from a summary of Haiku's source, not checked line by line.
- The packagefs behaviour of `/boot/system/packages` is from general knowledge, so test it directly.

## Verification (on Haiku)

1. Run `make` in `FolderSizes/`, then start the binary from the `objects.*` folder. Paste any errors back for fixing.
2. Create a test folder with known file sizes, a symlink, a hard link, an empty folder and a name containing a comma. Scan it and compare with `du` and `ls -l`.
3. Scan the boot drive. The allocated total should be close to, but below, the used space, `/boot/system/packages` must be included, and the window must stay responsive.
4. Press Stop mid-scan, then scan again. Close the window mid-scan. Neither should crash.
5. Sort by each column, expand nested folders, and right-click in both tabs.
6. Trash a test file, check that the totals drop, then restore it from Tracker.
7. Export to CSV and check the comma-named file in a spreadsheet.

No Git commands are part of this plan.

## Result (31 December 2026)

- Built and tested on the Haiku PC over SSH (`tools/sync-build.sh`), on Haiku R1/beta6 hrev60072 with gcc 15.3. It compiled without warnings. README.md lists what was tested.
- **Makefile:** does not use `makefile-engine`, because that package was not active on the Haiku PC. Output goes to `build/`.
- **Confirmed:** `libcolumnlistview.a` and its headers are in `haiku_devel`; folders such as `/boot/system/packages` are on the boot volume; clicks reach `BColumn::MouseDown`; clicking the expander arrow goes through `ExpandOrCollapse`. The keyboard arrows were not tested.
- **Changed after testing:** the item count includes everything that is checked, and the progress bar is reset with `Reset()`, because `SetTo(0)` left the old bar on screen.
- **Haiku behaviour, not a bug here:** quitting while the right-click menu is open waits until the menu is closed. A minimal test program does the same.

## Scan speed (31 December 2026)

- **Tried:** a query on the BFS `size` index instead of walking the folders. It found the same files, but was not used. The kernel reads every file's inode in order of size, so a hard disk jumps around. It also returns no sizes, works only on BFS drives, and leaves out empty folders.
- **Used instead:** each folder's items are looked up in order of their inode number, which on BFS is the position on the drive.
- **Measured** with uncached reads of the inodes on the Haiku PC's hard disk, in files per second (two rounds, drive cache flushed): query 286 to 390, folder order as before 260 to 1811, the same with 8 threads 286 to 1777, sorted per folder 3537 both times.
- **Complete first scan of the boot drive** (about 9750 files): 6.5 seconds right after a restart, against 23 seconds with the old order. Each was timed once. The old one was not timed right after a restart, so some of its data may already have been in memory. Repeat scans take 0.3 seconds.

## Zoom In and Zoom Out (31 December 2026)

- Zooming shows a part of the tree that is already in memory (`MainWindow::fZoomLevels`), so nothing is scanned again. Each level remembers which folders were open and what was selected, for zooming out.
- The scan target does not change: the Scan button still scans the drive or folder chosen before, and that clears the zoom.
- Move to Trash updates the totals of the whole scan, also while zoomed in. CSV export saves the folder that is shown.

## Publishing as FolderHop (31 December 2026)

- **Name:** the app is now "FolderHop: Disk Space Analyzer" (short name FolderHop), because FolderSizes is a commercial Windows program. The names are in `AppInfo.h`. Older sections of this file use the old name.
- **Process:** the same as spyhop_haiku. `tools/package.sh` builds the `.hpkg` on the Haiku PC. The package goes into a GitHub release with only one `.hpkg`, and the user publishes the Spritz Depot listing.
- **Version:** 0.1.0, only in `FolderHop.rdef`. Licence: MIT, with the notices of Haiku's code in `package/LICENSE-FolderHop`.
- **Prepared:** `dist/` (not in git) has the package (sha256 `34b61be37445d61447eae39f27f3a8c47df68d1926c5a12e7778cc1218ffa74e`), release notes, listing text, icon and screenshots with made-up files. The package is installed on the Haiku PC and starts from Deskbar.
- **Published (31 December 2026):** the public repository <https://github.com/theadin/folderhop-haiku-disk-space-analyzer> and its release `v0.1.0`. The public download has the right checksum.
- **Spritz Depot (31 December 2026):** the user published the listing, <https://spritzdepot.desktoponfire.com/app/io.github.theadin.folderhop>. Checked: its text, that the icon and screenshots load, that its download has the published checksum, and that Haiku's package manager finds the package in the repository. It follows the latest GitHub release with the pattern `folderhop-*-{arch}.hpkg`, so nothing has to be entered there for a new version.

### Release 0.1.1 (31 December 2026)

- **Contents:** only the package description changed ("disk usage"). A plain `pkgman search` looks at the name and summary; it needs `-s full` to look at the description.
- **Package:** `dist/folderhop-0.1.1-1-x86_64.hpkg` (sha256 `59f4511a2d3ac43d61cdd45c0ce58913ea170389e1619aec45f8c0c373474c0e`). Tested from an unpacked copy, because the user had FolderHop open; not installed.

### Release 0.1.2 (31 December 2026)

- **Contents:** only the package summary changed: "FolderHop: Disk Space Analyzer, shows disk usage by folder and file", because a plain `pkgman search` looks at the summary.
- **Package:** `dist/folderhop-0.1.2-1-x86_64.hpkg` (sha256 `05326007d319dbfc3519e5c3e9e43d96318ee94a2111e2fcd044a88ce239af3d`). Tested from an unpacked copy, because the user had FolderHop open; not installed.
- **Spritz Depot** picked up 0.1.1 by itself, so following the latest GitHub release works.
