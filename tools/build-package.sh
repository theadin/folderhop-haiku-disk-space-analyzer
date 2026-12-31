#!/bin/sh
# Builds the installable package (.hpkg). It runs on the Haiku PC, through tools/package.sh:
#
#   sh tools/build-package.sh BUILD_FOLDER REVISION
#
# The build folder has to contain a finished build. The package is written there. Nothing is installed.
set -e
project=$(cd "$(dirname "$0")/.." && pwd)
build=$(cd "$1" && pwd)
revision=$2

# The version is only in the resource file, as three numbers: major, middle and minor
number() { sed -n "s/^[[:space:]]*$1 = \([0-9]*\),.*/\1/p" "$project/FolderHop.rdef"; }
version=$(number major).$(number middle).$(number minor)

# A clean folder with the files at their places
stage=$build/package
rm -rf "$stage"
mkdir -p "$stage/apps" "$stage/data/licenses" "$stage/data/deskbar/menu/Applications" "$stage/documentation/packages/folderhop"
cp "$build/FolderHop" "$stage/apps/FolderHop"
cp "$project/package/LICENSE-FolderHop" "$stage/data/licenses/FolderHop"
cp "$project/README.md" "$stage/documentation/packages/folderhop/"
ln -s ../../../../apps/FolderHop "$stage/data/deskbar/menu/Applications/FolderHop"
sed "s/@VERSION@/$version/g; s/@REVISION@/$revision/g" "$project/package/PackageInfo.in" > "$stage/.PackageInfo"

# Without debug information the program is much smaller. "strip" drops the resources that are attached behind the program, so
# they are added again.
strip --strip-debug "$stage/apps/FolderHop"
xres -o "$stage/apps/FolderHop" "$build/FolderHop.rsrc"
mimeset -f "$stage/apps/FolderHop"

file=$build/folderhop-$version-$revision-x86_64.hpkg
rm -f "$file"
package create -q -C "$stage" "$file"
package list "$file" | head -40
ls -l "$file"
sha256sum "$file"
