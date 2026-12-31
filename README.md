# FolderHop: Disk Space Analyzer

A native disk space analyzer for [Haiku OS](https://www.haiku-os.org), written in C++. Scan a whole drive or a single folder, and see which folders and files use the space.

**Status:** an early version. 0.1.2 is the latest release. Tested on 64-bit Haiku R1/beta6.

![FolderHop on Haiku: the folder tree with sizes and percentages](docs/screenshots/tree-view.png)

## Installation

You need 64-bit Haiku R1/beta6 or newer.

- **With HaikuDepot:** add the repository `https://spritzdepot.desktoponfire.com/repo/x86_64/current`, then install FolderHop like any other package.
- **By hand:** download the `.hpkg` from the [Spritz Depot listing](https://spritzdepot.desktoponfire.com/app/io.github.theadin.folderhop) or from [GitHub releases](https://github.com/theadin/folderhop-haiku-disk-space-analyzer/releases), and open it.

FolderHop is then in Deskbar under Applications.

## Using it

- **Scan a drive:** pick it in the Drive menu and press Scan.
- **Scan a folder:** press Choose folder. The scan starts immediately. Dropping a folder on the program's icon also works.
- **Drive space:** total, used and free space of the drive, with a bar that shows how full it is.
- **Tree View:** folders with their contents. Click a column title to sort.
- **File View:** the 1,000 largest files.
- **Right-click an item:** Zoom In (folders only), Zoom Out, Open in Tracker, or Move to Trash.
- **Zoom In:** shows only that folder in both tabs. It uses the last scan, so it does not scan again. You can zoom in several times.
- **Zoom Out:** goes back one step, with the same folders open as before. It is also a button next to Choose folder. A new scan shows everything again.
- **Double-click a file:** shows it in Tracker.
- **File > Export to CSV:** saves every scanned file and folder. While zoomed in, it saves only the folder that is shown.
- **Help > About FolderHop:** the version, with a moving version of the icon.

The largest files:

![The File View of FolderHop with the largest files of a folder](docs/screenshots/file-view.png)

## How sizes are counted

- **Size** is the length of the files. **Allocated** is the space they take on the drive.
- Space used by the folders themselves is not counted, so `du` can show slightly more.
- Symbolic links are not followed. Other drives mounted inside the scanned folder are left out.
- Haiku shows installed packages as normal files in `/boot/system`. A drive scan counts the package files in `/boot/system/packages` instead, because those are what use the space.
- If you scan `/boot/system` itself, the installed files are shown with their uncompressed size.

## Good to know

- Nothing is ever deleted permanently. Moving something to the Trash frees space only once the Trash is emptied.
- The program refuses to trash drives, the home folder, anything in `/boot/system`, and the folder at the top of the list.
- The window does not respond while a CSV file is being written. This can take a while for very large scans.

## Tested

On 64-bit Haiku R1/beta6 (hrev60072), on 31 December 2026:

- **Scanning:** a test folder with known sizes, the boot drive, and `/boot/system`. The boot drive showed 18.4 GiB allocated, with 18.5 GiB in use.
- **Stopping:** Start and Stop 20 times in a row, and closing the program during a scan.
- **Lists:** expanding folders, sorting, File View, and the right-click menu in both tabs.
- **Zooming:** two levels in and out, and File View, CSV export, Move to Trash and a new scan while zoomed in.
- **Tracker:** the right folder opens with the file selected.
- **Trash:** cancelling, moving a file and an expanded folder, restoring both, and refusing the home folder and system folders.
- **CSV:** sizes, and a file name with a comma and quotes.

Not tested: choosing a folder or saving inside the file panels, dropping a folder on the icon, drives with millions of files, and hard links. Haiku's own file system has no hard links.

## Building

The compiler and `haiku_devel` are part of a normal Haiku installation. If `make` reports missing headers, run `pkgman install haiku_devel`.

```sh
make
build/FolderHop              # or with a folder to scan: build/FolderHop /boot/home
```

`make install` installs your own build without a package: the program in `~/config/non-packaged/apps`, with links on the desktop and in Deskbar. `make uninstall` removes them again.

The icon is drawn by `tools/make-icon.js`. After changing it, run `node tools/make-icon.js > Icon.rdef` and build again. The moving icon in the About window is drawn by `AnimatedIconView.cpp`, with the same shapes and colours, so change both together.

### Building from another PC

These scripts use a Haiku PC over SSH, signed in with your SSH key. Copy `tools/haiku.env.example` to `tools/haiku.local.env` and enter its address first.

```sh
sh tools/sync-build.sh       # copy the source to ~/src/FolderHop and build in ~/build/FolderHop
sh tools/package.sh          # make the installable package and copy it to dist
sh tools/shot.sh FILE.png    # save a screenshot of the Haiku screen
```

## License

FolderHop is under the [MIT license](LICENSE). The package also contains parts of Haiku's static libraries. Their notices are in [package/LICENSE-FolderHop](package/LICENSE-FolderHop).
