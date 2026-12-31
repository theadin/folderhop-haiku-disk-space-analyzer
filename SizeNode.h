#ifndef SIZE_NODE_H
#define SIZE_NODE_H

#include <stdint.h>
#include <time.h>

#include <memory>
#include <string>
#include <vector>

// One file or folder found by a scan. Folders own their children, so deleting
// the root deletes the whole tree.
//
// This class uses only standard C++, so it can be tested outside Haiku.
class SizeNode {
public:
								SizeNode(const std::string& name,
									bool isFolder);

	// Adds a child and includes it in this folder's totals. The child must
	// already have its final totals. Parents further up are not changed.
			SizeNode*			AddChild(std::unique_ptr<SizeNode> child);

	// Removes this item from its parent, subtracts it from the totals of all
	// folders above it, and returns ownership. Returns NULL for the root.
			std::unique_ptr<SizeNode> Detach();

	// The full path, built from the names of the folders above.
			std::string			FullPath() const;

	// Files plus folders inside this folder.
			int64_t				ItemCount() const;

	// This item's share of its parent's allocated space, from 0 to 100.
			float				PercentOfParent() const;

	// How many files and folders this item adds to its parent's totals.
			int64_t				FilesIncludingSelf() const;
			int64_t				FoldersIncludingSelf() const;

public:
	// The root holds its full path here. All others hold only their own name.
			std::string			name;
			bool				isFolder;

	// True for further names of a file that was already counted.
			bool				isRepeatedHardLink;

	// Sizes in bytes. For folders these are the totals of everything inside.
			int64_t				size;
			int64_t				allocated;

	// For folders, the totals of everything inside. Zero for files.
			int64_t				fileCount;
			int64_t				folderCount;

			time_t				modified;
			SizeNode*			parent;
			std::vector<std::unique_ptr<SizeNode>> children;
};

// Joins a folder path and a name, avoiding a double slash after "/".
std::string JoinPath(const std::string& folder, const std::string& name);

// Formats a number of bytes for display, for example "12.3 GiB".
std::string FormatByteSize(int64_t bytes);

#endif	// SIZE_NODE_H
