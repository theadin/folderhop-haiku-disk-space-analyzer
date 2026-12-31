#include "FileActions.h"

#include <Entry.h>
#include <FindDirectory.h>
#include <Message.h>
#include <Messenger.h>
#include <Node.h>
#include <Path.h>
#include <Volume.h>

#include <errno.h>
#include <stdio.h>
#include <sys/stat.h>

#include "SizeNode.h"


static const char* const kTrackerSignature = "application/x-vnd.Be-TRAK";

// Tracker reads this attribute to restore an item from the Trash.
static const char* const kOriginalPathAttribute = "_trk/original_path";


// Whether "path" is the given folder or somewhere inside it.
static bool
IsSameOrInside(const std::string& path, const std::string& folder)
{
	if (path == folder)
		return true;

	const std::string prefix = JoinPath(folder, "");
	return path.compare(0, prefix.size(), prefix) == 0;
}


// Finds the Trash folder of the drive that holds the given item.
static status_t
FindTrashFolder(const std::string& path, bool create, BPath& trashPath)
{
	struct stat info;
	if (lstat(path.c_str(), &info) != 0)
		return errno;

	BVolume volume(info.st_dev);
	return find_directory(B_TRASH_DIRECTORY, &trashPath, create, &volume);
}


status_t
ShowInTracker(const std::string& path)
{
	// Get the item and the folder that contains it.
	BEntry entry(path.c_str());
	BEntry parent;
	entry_ref itemRef;
	entry_ref parentRef;
	node_ref itemNode;
	node_ref parentNode;
	status_t error = entry.GetRef(&itemRef);
	if (error == B_OK)
		error = entry.GetNodeRef(&itemNode);
	if (error == B_OK)
		error = entry.GetParent(&parent);
	if (error == B_OK)
		error = parent.GetRef(&parentRef);
	if (error == B_OK)
		error = parent.GetNodeRef(&parentNode);
	if (error != B_OK)
		return error;

	BMessage message(B_REFS_RECEIVED);
	if (itemNode.device != parentNode.device) {
		// This is the top folder of a drive. Open the folder itself, because
		// the folder above it is not useful to the user.
		message.AddRef("refs", &itemRef);
	} else {
		// Open the containing folder and select the item in it.
		message.AddRef("refs", &parentRef);
		message.AddData("nodeRefToSelect", B_RAW_TYPE, &itemNode,
			sizeof(node_ref));
	}
	return BMessenger(kTrackerSignature).SendMessage(&message);
}


bool
CanMoveToTrash(const std::string& path, std::string& reason)
{
	// The item may have been moved or deleted since the scan.
	struct stat info;
	struct stat parentInfo;
	const std::string parentPath = path.substr(0, path.rfind('/') + 1);
	if (lstat(path.c_str(), &info) != 0
		|| lstat(parentPath.c_str(), &parentInfo) != 0) {
		reason = "This item no longer exists. Please scan again.";
		return false;
	}

	// Protect the system folder and everything in it.
	if (IsSameOrInside(path, "/boot/system")) {
		reason = "Haiku needs the files in /boot/system, so they cannot be "
			"moved to the Trash from here.";
		return false;
	}

	// The top folder of a drive is on a different volume than its parent.
	if (info.st_dev != parentInfo.st_dev) {
		reason = "This is the top folder of a drive or a system volume, so it "
			"cannot be moved to the Trash.";
		return false;
	}

	// Protect the home folder and any folder that contains it.
	BPath homePath;
	if (find_directory(B_USER_DIRECTORY, &homePath) == B_OK
		&& IsSameOrInside(homePath.Path(), path)) {
		reason = "Your home folder cannot be moved to the Trash.";
		return false;
	}

	// The Trash cannot be moved into itself.
	BPath trashPath;
	if (FindTrashFolder(path, false, trashPath) == B_OK) {
		if (IsSameOrInside(path, trashPath.Path())) {
			reason = "This item is already in the Trash.";
			return false;
		}
		if (IsSameOrInside(trashPath.Path(), path)) {
			reason = "This folder contains the Trash, so it cannot be moved "
				"there.";
			return false;
		}
	}

	return true;
}


status_t
MoveToTrash(const std::string& path, bool& canRestore)
{
	canRestore = false;

	// Use the Trash of the same drive, so that nothing has to be copied.
	BPath trashPath;
	const status_t error = FindTrashFolder(path, true, trashPath);
	if (error != B_OK)
		return error;

	// Find a name that is not used in the Trash yet: "name", "name 1", ...
	// This matters because rename() would replace an existing file.
	const std::string name = path.substr(path.rfind('/') + 1);
	std::string trashedPath = JoinPath(trashPath.Path(), name);
	struct stat info;
	for (int number = 1; lstat(trashedPath.c_str(), &info) == 0; number++) {
		trashedPath = JoinPath(trashPath.Path(),
			name + " " + std::to_string(number));
	}

	// Only continue if the name is really free, not if the check failed.
	if (errno != ENOENT)
		return errno;

	if (rename(path.c_str(), trashedPath.c_str()) != 0)
		return errno;

	// Store the original location for Tracker's Restore command. Some file
	// systems cannot store attributes. The item is still safe in the Trash.
	BNode node(trashedPath.c_str());
	const ssize_t length = path.size() + 1;
	canRestore = node.InitCheck() == B_OK
		&& node.WriteAttr(kOriginalPathAttribute, B_STRING_TYPE, 0,
			path.c_str(), length) == length;
	return B_OK;
}
