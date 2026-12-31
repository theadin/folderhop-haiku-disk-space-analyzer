#include "Scanner.h"

#include <Message.h>
#include <OS.h>
#include <fs_info.h>

#include <dirent.h>
#include <errno.h>
#include <string.h>

#include <algorithm>
#include <memory>
#include <vector>

#include "Messages.h"
#include "SizeNode.h"


// Progress is sent to the window at most this often (in microseconds).
static const bigtime_t kReportInterval = 100000;

// st_blocks is always counted in units of 512 bytes.
static const int64 kStatBlockSize = 512;


// A subfolder that was found but not scanned yet.
struct PendingFolder {
	std::unique_ptr<SizeNode>	node;
	dev_t						device;
};


// The name of an item in a folder, and where its details are stored.
struct FolderEntry {
	ino_t						inode;
	std::string					name;
};


// Sorts the items of a folder by their position on the drive.
static bool
IsStoredEarlier(const FolderEntry& first, const FolderEntry& second)
{
	return first.inode < second.inode;
}


Scanner::Scanner(const BMessenger& target)
	:
	BLooper("folder scanner", B_LOW_PRIORITY),
	fTarget(target),
	fStopRequested(false),
	fRootDevice(-1),
	fBootDevice(-1),
	fRootIsPackageVolume(false),
	fUsedBytes(0),
	fScannedBytes(0),
	fScannedItems(0),
	fUnreadableItems(0),
	fLastReport(0)
{
}


void
Scanner::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgRunScan:
			_RunScan(message);
			break;

		default:
			BLooper::MessageReceived(message);
			break;
	}
}


void
Scanner::PrepareForScan()
{
	fStopRequested = false;
}


void
Scanner::RequestStop()
{
	fStopRequested = true;
}


bool
Scanner::IsPackageVolume(dev_t device)
{
	fs_info info;
	if (fs_stat_dev(device, &info) != B_OK)
		return false;

	return strcmp(info.fsh_name, "packagefs") == 0;
}


void
Scanner::_RunScan(const BMessage* request)
{
	const char* path = NULL;
	if (request->FindString("path", &path) != B_OK)
		return;

	// Reset everything left over from an earlier scan.
	fPackageVolumes.clear();
	fSeenHardLinks.clear();
	fUsedBytes = request->GetInt64("used_bytes", 0);
	fScannedBytes = 0;
	fScannedItems = 0;
	fUnreadableItems = 0;
	fLastReport = 0;

	// Check that the starting folder exists and really is a folder.
	struct stat rootInfo;
	status_t error = B_OK;
	if (lstat(path, &rootInfo) != 0)
		error = errno;
	else if (!S_ISDIR(rootInfo.st_mode))
		error = B_NOT_A_DIRECTORY;

	if (error != B_OK) {
		BMessage failed(kMsgScanFailed);
		failed.AddInt32("error", error);
		fTarget.SendMessage(&failed);
		return;
	}

	// Remember which volume is being scanned.
	fRootDevice = rootInfo.st_dev;
	fBootDevice = dev_for_path("/boot");
	fRootIsPackageVolume = _IsPackageVolumeCached(fRootDevice);

	// Scan everything below the starting folder.
	const bigtime_t startTime = system_time();
	std::unique_ptr<SizeNode> root(new SizeNode(path, true));
	root->modified = rootInfo.st_mtime;

	if (!_ScanFolder(root.get(), path)) {
		// The user pressed Stop. The partial tree is deleted automatically.
		BMessage stopped(kMsgScanStopped);
		fTarget.SendMessage(&stopped);
		return;
	}

	// Hand the finished tree to the window, which becomes its owner.
	BMessage done(kMsgScanDone);
	done.AddPointer("root", root.get());
	done.AddInt64("unreadable", fUnreadableItems);
	done.AddInt64("duration", system_time() - startTime);
	done.AddBool("package_volume", fRootIsPackageVolume);
	if (fTarget.SendMessage(&done) == B_OK)
		root.release();
}


// Scans one folder and everything inside it, and fills in its totals.
// Returns false if the scan was stopped.
bool
Scanner::_ScanFolder(SizeNode* folder, const std::string& path)
{
	DIR* directory = opendir(path.c_str());
	if (directory == NULL) {
		// Skip folders that cannot be opened, but count them for the user.
		fUnreadableItems++;
		return true;
	}

	// First read only the names, and close the folder again. That way only one
	// folder is open at a time, however deep the tree is.
	std::vector<FolderEntry> entries;
	while (struct dirent* entry = readdir(directory)) {
		if (fStopRequested) {
			closedir(directory);
			return false;
		}

		// Skip the entries for this folder itself and its parent.
		if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
			continue;

		FolderEntry found;
		found.inode = entry->d_ino;
		found.name = entry->d_name;
		entries.push_back(std::move(found));
	}
	closedir(directory);

	// Look the items up in the order in which they are stored. On Haiku's file
	// system the inode number is the position on the drive, so a hard disk does
	// not have to jump back and forth. This makes the first scan much faster.
	std::sort(entries.begin(), entries.end(), IsStoredEarlier);

	std::vector<PendingFolder> subfolders;
	for (size_t i = 0; i < entries.size(); i++) {
		if (fStopRequested)
			return false;

		// Read the item's details without following symbolic links.
		const std::string& name = entries[i].name;
		const std::string childPath = JoinPath(path, name);
		struct stat info;
		if (lstat(childPath.c_str(), &info) != 0) {
			fUnreadableItems++;
			continue;
		}

		// Count every item that was looked at, including the ones left out
		// below. Otherwise the count seems stuck in large package folders.
		fScannedItems++;
		_ReportProgress();

		if (S_ISDIR(info.st_mode)) {
			// Leave out other mounted drives.
			if (!_ShouldEnterVolume(info.st_dev))
				continue;

			// Remember the subfolder. It is scanned after this loop.
			PendingFolder pending;
			pending.node.reset(new SizeNode(name, true));
			pending.node->modified = info.st_mtime;
			pending.device = info.st_dev;
			subfolders.push_back(std::move(pending));
		} else if (S_ISREG(info.st_mode)) {
			// Leave out files that take no space on the scanned drive.
			if (!_ShouldCountFilesOn(info.st_dev))
				continue;

			std::unique_ptr<SizeNode> file(new SizeNode(name, false));
			file->modified = info.st_mtime;

			// Count a file with several names only the first time.
			if (_IsRepeatedHardLink(info)) {
				file->isRepeatedHardLink = true;
			} else {
				file->size = info.st_size;
				file->allocated = (int64)info.st_blocks * kStatBlockSize;

				// Packaged files have no disk blocks of their own, so show
				// their uncompressed size instead.
				if (_IsPackageVolumeCached(info.st_dev))
					file->allocated = info.st_size;
			}

			fScannedBytes += file->allocated;
			folder->AddChild(std::move(file));
		}

		// Anything else is left out: symbolic links, sockets and pipes take
		// practically no space.
	}

	// Now scan the subfolders. Each one is added to this folder only after
	// its own totals are known.
	for (size_t i = 0; i < subfolders.size(); i++) {
		PendingFolder& pending = subfolders[i];
		const std::string childPath = JoinPath(path, pending.node->name);
		if (!_ScanFolder(pending.node.get(), childPath))
			return false;

		// Hide package folders in which nothing belongs to the scanned drive.
		const bool isOnOtherVolume = !_ShouldCountFilesOn(pending.device);
		if (isOnOtherVolume && pending.node->fileCount == 0)
			continue;

		folder->AddChild(std::move(pending.node));
	}

	return !fStopRequested;
}


// Whether to look inside a folder that is on the given volume.
bool
Scanner::_ShouldEnterVolume(dev_t device)
{
	if (_ShouldCountFilesOn(device))
		return true;

	// /boot/system is a packagefs volume, but some folders inside it (such as
	// "packages" and "settings") are really stored on the boot drive. So
	// packagefs has to be entered to find them.
	return _IsPackageVolumeCached(device);
}


// Whether files on the given volume belong in the results.
bool
Scanner::_ShouldCountFilesOn(dev_t device) const
{
	if (device == fRootDevice)
		return true;

	// When the user scans a package folder such as /boot/system, also include
	// the folders inside it that are stored on the boot drive.
	return fRootIsPackageVolume && device == fBootDevice;
}


// Same as IsPackageVolume(), but asks the system only once per volume.
bool
Scanner::_IsPackageVolumeCached(dev_t device)
{
	std::map<dev_t, bool>::const_iterator found = fPackageVolumes.find(device);
	if (found != fPackageVolumes.end())
		return found->second;

	const bool isPackageVolume = IsPackageVolume(device);
	fPackageVolumes[device] = isPackageVolume;
	return isPackageVolume;
}


// Whether this file was already counted under another name.
bool
Scanner::_IsRepeatedHardLink(const struct stat& info)
{
	if (info.st_nlink <= 1)
		return false;

	// insert() reports whether the file was new.
	return !fSeenHardLinks.insert(
		std::make_pair(info.st_dev, info.st_ino)).second;
}


void
Scanner::_ReportProgress()
{
	// Limit how often the window is updated.
	const bigtime_t now = system_time();
	if (now - fLastReport < kReportInterval)
		return;
	fLastReport = now;

	// Work out the percentage if the drive's used space is known. Without it,
	// a negative value tells the window to show only the item count.
	float percent = -1.0f;
	if (fUsedBytes > 0) {
		percent = (float)(100.0 * (double)fScannedBytes / (double)fUsedBytes);
		if (percent > 100.0f)
			percent = 100.0f;
	}

	// The zero timeout means a busy window never slows down the scan.
	BMessage progress(kMsgScanProgress);
	progress.AddInt64("items", fScannedItems);
	progress.AddFloat("percent", percent);
	fTarget.SendMessage(&progress, (BHandler*)NULL, 0);
}
