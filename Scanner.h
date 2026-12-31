#ifndef SCANNER_H
#define SCANNER_H

#include <Looper.h>
#include <Messenger.h>

#include <sys/stat.h>

#include <atomic>
#include <map>
#include <set>
#include <string>
#include <utility>

class SizeNode;

// Scans a folder in its own thread and builds a tree of SizeNodes.
//
// Send it kMsgRunScan with:
//   "path"       (string) the folder to scan
//   "used_bytes" (int64)  used space on the drive, or 0 if unknown
//
// It sends the window kMsgScanProgress while working, then exactly one of
// kMsgScanDone, kMsgScanStopped or kMsgScanFailed.
class Scanner : public BLooper {
public:
								Scanner(const BMessenger& target);

	virtual	void				MessageReceived(BMessage* message);

	// Clears an earlier stop request. Call before sending kMsgRunScan.
			void				PrepareForScan();

	// Asks a running scan to stop. Can be called from any thread.
			void				RequestStop();

	// Whether the volume is packagefs, which presents the contents of
	// installed packages as if they were normal files.
	static	bool				IsPackageVolume(dev_t device);

private:
			void				_RunScan(const BMessage* request);
			bool				_ScanFolder(SizeNode* folder,
									const std::string& path);

			bool				_ShouldEnterVolume(dev_t device);
			bool				_ShouldCountFilesOn(dev_t device) const;
			bool				_IsPackageVolumeCached(dev_t device);
			bool				_IsRepeatedHardLink(const struct stat& info);

			void				_ReportProgress();

private:
			BMessenger			fTarget;
			std::atomic<bool>	fStopRequested;

	// The volume being scanned, and how to treat the volumes inside it.
			dev_t				fRootDevice;
			dev_t				fBootDevice;
			bool				fRootIsPackageVolume;
			std::map<dev_t, bool> fPackageVolumes;

	// Files with several names that were already counted once.
			std::set<std::pair<dev_t, ino_t>> fSeenHardLinks;

	// Progress details
			int64				fUsedBytes;
			int64				fScannedBytes;
			int64				fScannedItems;
			int64				fUnreadableItems;
			bigtime_t			fLastReport;
};

#endif	// SCANNER_H
