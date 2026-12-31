#!/bin/sh
# Copies this project to the Haiku PC over SSH and builds it there. It does not start the app.
# Run it from Git Bash on Windows, or from any Unix shell.
#
# On the Haiku PC, ~/src/FolderHop is a plain copy that every run updates: never edit files there.
# The build output is kept in ~/build/FolderHop, so later builds only compile what changed.
set -e

# Work from the project folder, whatever folder the script was called from
cd "$(dirname "$0")/.."

# Which PC to use
if [ ! -f tools/haiku.local.env ]; then
	echo "Create tools/haiku.local.env first (see tools/haiku.env.example)." >&2
	exit 1
fi
. tools/haiku.local.env

# Send the files to a temporary folder first, then copy only the ones whose content differs. Unchanged files keep their
# time, so make compiles only what really changed, even when the clocks of the two PCs differ.
echo "Copying to $HAIKU_SSH..."
tar --exclude=.git --exclude=./build --exclude=./dist --exclude='*.local.env' -cf - . \
	| ssh -o BatchMode=yes -o ConnectTimeout=10 "$HAIKU_SSH" '
		set -e
		rm -rf ~/src/FolderHop.new
		mkdir -p ~/src/FolderHop.new ~/src/FolderHop
		tar -xf - -C ~/src/FolderHop.new

		# New and changed files
		cd ~/src/FolderHop.new
		find . -type f | while read -r file; do
			if ! cmp -s "$file" ~/src/FolderHop/"$file"; then
				mkdir -p ~/src/FolderHop/"$(dirname "$file")"
				cp "$file" ~/src/FolderHop/"$file"
			fi
		done

		# Files that were deleted here
		cd ~/src/FolderHop
		find . -type f | while read -r file; do
			[ -e ~/src/FolderHop.new/"$file" ] || rm "$file"
		done
		rm -rf ~/src/FolderHop.new'

# Build. After an error the other files are still compiled, so one run shows every error.
echo "Building..."
ssh -n -o BatchMode=yes -o ConnectTimeout=10 "$HAIKU_SSH" \
	'make -C ~/src/FolderHop BUILD_DIR=/boot/home/build/FolderHop -k -j7'
