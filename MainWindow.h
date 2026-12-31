#ifndef MAIN_WINDOW_H
#define MAIN_WINDOW_H

#include <String.h>
#include <VolumeRoster.h>
#include <Window.h>

#include <memory>
#include <vector>

#include "SizeListViews.h"

class BButton;
class BFilePanel;
class BMenuBar;
class BMenuField;
class BMenuItem;
class BPopUpMenu;
class BStatusBar;
class BStringView;
class BTabView;
class PercentBar;
class Scanner;
class SizeNode;

// The program's only window. It owns the scan results and the scanner.
class MainWindow : public BWindow {
public:
								MainWindow();
	virtual						~MainWindow();

	virtual	void				MessageReceived(BMessage* message);

private:
	// Building the window
			BMenuBar*			_CreateMenuBar();
			void				_BuildLayout(BMenuBar* menuBar);

	// Choosing what to scan
			void				_RebuildDriveMenu();
			void				_SelectDrive(dev_t device);
			void				_FolderChosen(const BMessage* message);
			void				_UpdateVolumeInfo();

	// Scanning
			void				_StartScan();
			void				_StopScan();
			void				_SetScanning(bool scanning);
			void				_ShowProgress(const BMessage* message);
			void				_ScanDone(const BMessage* message);
			void				_ScanFailed(const BMessage* message);

	// Actions on the selected item
			SizeListView*		_ActiveList() const;
			void				_ItemInvoked();
			void				_ShowContextMenu(const BMessage* message);
			void				_ShowInTracker();
			void				_MoveToTrash();

	// Showing only a part of the scan
			SizeNode*			_ShownRoot() const;
			void				_ZoomIn();
			void				_ZoomOut();
			void				_ShownRootChanged();

	// CSV export
			void				_ChooseCsvFile();
			void				_ExportCsv(const BMessage* message);

			void				_SetStatus(const char* text);
			void				_ShowError(const char* text);

private:
	// Controls
			BMenuItem*			fExportItem;
			BPopUpMenu*			fDriveMenu;
			BMenuField*			fDriveField;
			BButton*			fFolderButton;
			BButton*			fZoomOutButton;
			BButton*			fScanButton;
			BStringView*		fTargetView;
			BStringView*		fVolumeView;
			PercentBar*			fUsedSpaceBar;
			BStatusBar*			fStatusBar;
			BTabView*			fTabView;
			SizeTreeView*		fTreeView;
			LargestFilesView*	fFilesView;

	// File panels, created when first needed
			BFilePanel*			fFolderPanel;
			BFilePanel*			fCsvPanel;

	// What will be scanned next
			BVolumeRoster		fVolumeRoster;
			BString				fTargetPath;
			dev_t				fTargetDevice;
			bool				fTargetIsDrive;

	// The scanner and its latest result
			Scanner*			fScanner;
			bool				fIsScanning;
			std::unique_ptr<SizeNode> fRoot;

	// The folders that were zoomed into, the latest one last. Each one also
	// holds the state of the tree from before, for zooming out again.
			struct ZoomLevel {
				SizeNode*		folder;
				TreeState		previousState;
			};
			std::vector<ZoomLevel> fZoomLevels;
};

#endif	// MAIN_WINDOW_H
