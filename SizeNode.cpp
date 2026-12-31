#include "SizeNode.h"

#include <stdio.h>


SizeNode::SizeNode(const std::string& nodeName, bool folder)
	:
	name(nodeName),
	isFolder(folder),
	isRepeatedHardLink(false),
	size(0),
	allocated(0),
	fileCount(0),
	folderCount(0),
	modified(0),
	parent(NULL)
{
}


SizeNode*
SizeNode::AddChild(std::unique_ptr<SizeNode> child)
{
	// Add the child's totals to this folder.
	size += child->size;
	allocated += child->allocated;
	fileCount += child->FilesIncludingSelf();
	folderCount += child->FoldersIncludingSelf();

	// Take ownership of the child.
	child->parent = this;
	children.push_back(std::move(child));
	return children.back().get();
}


std::unique_ptr<SizeNode>
SizeNode::Detach()
{
	std::unique_ptr<SizeNode> detached;
	if (parent == NULL)
		return detached;

	// Subtract this item from every folder above it.
	for (SizeNode* ancestor = parent; ancestor != NULL;
			ancestor = ancestor->parent) {
		ancestor->size -= size;
		ancestor->allocated -= allocated;
		ancestor->fileCount -= FilesIncludingSelf();
		ancestor->folderCount -= FoldersIncludingSelf();
	}

	// Take this item out of its parent's list of children.
	std::vector<std::unique_ptr<SizeNode>>& siblings = parent->children;
	for (size_t i = 0; i < siblings.size(); i++) {
		if (siblings[i].get() == this) {
			detached = std::move(siblings[i]);
			siblings.erase(siblings.begin() + i);
			break;
		}
	}

	parent = NULL;
	return detached;
}


std::string
SizeNode::FullPath() const
{
	// The root already holds its full path.
	if (parent == NULL)
		return name;

	return JoinPath(parent->FullPath(), name);
}


int64_t
SizeNode::ItemCount() const
{
	return fileCount + folderCount;
}


float
SizeNode::PercentOfParent() const
{
	// The root has no parent and always shows as 100 %.
	if (parent == NULL)
		return 100.0f;

	// Avoid dividing by zero when the parent only holds empty files.
	if (parent->allocated <= 0)
		return 0.0f;

	return (float)(100.0 * (double)allocated / (double)parent->allocated);
}


int64_t
SizeNode::FilesIncludingSelf() const
{
	return isFolder ? fileCount : 1;
}


int64_t
SizeNode::FoldersIncludingSelf() const
{
	return isFolder ? folderCount + 1 : 0;
}


std::string
JoinPath(const std::string& folder, const std::string& name)
{
	if (!folder.empty() && folder[folder.size() - 1] == '/')
		return folder + name;

	return folder + "/" + name;
}


std::string
FormatByteSize(int64_t bytes)
{
	static const char* const kUnits[] = {"bytes", "KiB", "MiB", "GiB", "TiB"};
	static const int kUnitCount = sizeof(kUnits) / sizeof(kUnits[0]);

	// Divide by 1024 until the value fits the largest suitable unit.
	double value = (double)bytes;
	int unit = 0;
	while (value >= 1024.0 && unit < kUnitCount - 1) {
		value /= 1024.0;
		unit++;
	}

	// Whole bytes need no decimals.
	char text[64];
	if (unit == 0)
		snprintf(text, sizeof(text), "%.0f %s", value, kUnits[unit]);
	else
		snprintf(text, sizeof(text), "%.1f %s", value, kUnits[unit]);

	return text;
}
