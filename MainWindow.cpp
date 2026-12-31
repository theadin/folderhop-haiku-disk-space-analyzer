#include "MainWindow.h"

#include <Alert.h>
#include <Application.h>
#include <Button.h>
#include <Directory.h>
#include <Entry.h>
#include <FilePanel.h>
#include <LayoutBuilder.h>
#include <Menu.h>
#include <MenuBar.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <Messenger.h>
#include <NodeMonitor.h>
#include <Path.h>
#include <PopUpMenu.h>
#include <StatusBar.h>
#include <StringView.h>
#include <TabView.h>
#include <Volume.h>
#include <fs_info.h>

#include <string.h>

#include <string>

#include "AppInfo.h"
#include "CsvExporter.h"
#include "FileActions.h"
#include "Messages.h"
#include "PercentBar.h"
#include "Scanner.h"
#include "SizeListViews.h"
#include "SizeNode.h"


MainWindow::MainWindow()
	:
	BWindow(BRect(0, 0, 1000, 650), kAppFullName, B_TITLED_WINDOW,
		B_QUIT_ON_WINDOW_CLOSE | B_AUTO_UPDATE_SIZE_LIMITS),
	fFolderPanel(NULL),
	fCsvPanel(NULL),
	fTargetDevice(-1),
	fTargetIsDrive(true),
	fScanner(NULL),
	fIsScanning(false)
{
	// Create the controls at the top of the window.
	BMenuBar* menuBar = _CreateMenuBar();
	fDriveMenu = new BPopUpMenu("Select a drive");
	fDriveField = new BMenuField("drive", "Drive:", fDriveMenu);
	fFolderButton = new BButton("folder", "Choose folder" B_UTF8_ELLIPSIS,
		new BMessage(kMsgChooseFolder));
	fZoomOutButton = new BButton("zoom out", "Zoom Out",
		new BMessage(kMsgZoomOut));
	fZoomOutButton->SetEnabled(false);
	fScanButton = new BButton("scan", "Scan", new BMessage(kMsgScanOrStop));
	fTargetView = new BStringView("target", "");
	fVolumeView = new BStringView("volume", "");
	fUsedSpaceBar = new PercentBar("used space");
	fStatusBar = new BStatusBar("status");
	fStatusBar->SetMaxValue(100.0f);

	// Create the two lists. BTabView uses the view names as tab labels.
	fTabView = new BTabView("tabs", B_WIDTH_FROM_LABEL);
	fTreeView = new SizeTreeView("Tree View");
	fFilesView = new LargestFilesView("File View");
	fTabView->AddTab(fTreeView);
	fTabView->AddTab(fFilesView);

	_BuildLayout(menuBar);
	CenterOnScreen();

	// Send the double-click messages of both lists to this window. This is set
	// here because the view of a hidden tab is not attached to the window.
	fTreeView->SetTarget(BMessenger(this));
	fFilesView->SetTarget(BMessenger(this));

	// Start the scanner thread. It waits until it is told to scan.
	fScanner = new Scanner(BMessenger(this));
	fScanner->Run();

	// Watch for drives being mounted or unmounted, and start with the boot
	// drive selected.
	fVolumeRoster.StartWatching(BMessenger(this));
	BVolume bootVolume;
	fVolumeRoster.GetBootVolume(&bootVolume);
	_SelectDrive(bootVolume.Device());
	_RebuildDriveMenu();
	_SetStatus("Ready");
}


MainWindow::~MainWindow()
{
	fVolumeRoster.StopWatching();

	// Stop the scanner. Lock() waits until it has left the current scan.
	fScanner->RequestStop();
	if (fScanner->Lock())
		fScanner->Quit();

	// The rows point into the scan results, so remove the rows first.
	fTreeView->Clear();
	fFilesView->Clear();
	fZoomLevels.clear();
	fRoot.reset();

	delete fFolderPanel;
	delete fCsvPanel;
}


void
MainWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		// Choosing what to scan
		case kMsgDriveSelected:
			_SelectDrive(message->GetInt32("device", -1));
			break;

		case kMsgChooseFolder:
			if (fFolderPanel == NULL) {
				BMessenger target(this);
				fFolderPanel = new BFilePanel(B_OPEN_PANEL, &target, NULL,
					B_DIRECTORY_NODE, false, new BMessage(kMsgFolderChosen));
			}
			fFolderPanel->Show();
			break;

		case kMsgFolderChosen:
			_FolderChosen(message);
			break;

		case B_NODE_MONITOR:
			// A drive was mounted or unmounted.
			_RebuildDriveMenu();
			break;

		// Scanning
		case kMsgScanOrStop:
			if (fIsScanning)
				_StopScan();
			else
				_StartScan();
			break;

		case kMsgScanProgress:
			_ShowProgress(message);
			break;

		case kMsgScanDone:
			_ScanDone(message);
			break;

		case kMsgScanStopped:
			_SetScanning(false);
			_SetStatus("Scan stopped");
			break;

		case kMsgScanFailed:
			_ScanFailed(message);
			break;

		// Actions on the selected item
		case kMsgItemInvoked:
			_ItemInvoked();
			break;

		case kMsgShowContextMenu:
			_ShowContextMenu(message);
			break;

		case kMsgShowInTracker:
			_ShowInTracker();
			break;

		case kMsgMoveToTrash:
			_MoveToTrash();
			break;

		case kMsgZoomIn:
			_ZoomIn();
			break;

		case kMsgZoomOut:
			_ZoomOut();
			break;

		// CSV export
		case kMsgExportCsv:
			_ChooseCsvFile();
			break;

		case kMsgCsvFileChosen:
			_ExportCsv(message);
			break;

		default:
			BWindow::MessageReceived(message);
			break;
	}
}


// #pragma mark - Building the window


BMenuBar*
MainWindow::_CreateMenuBar()
{
	BMenu* fileMenu = new BMenu("File");
	fileMenu->AddItem(new BMenuItem("Choose folder" B_UTF8_ELLIPSIS,
		new BMessage(kMsgChooseFolder), 'O'));

	// Exporting is possible only after the first scan.
	fExportItem = new BMenuItem("Export to CSV" B_UTF8_ELLIPSIS,
		new BMessage(kMsgExportCsv), 'S');
	fExportItem->SetEnabled(false);
	fileMenu->AddItem(fExportItem);

	fileMenu->AddSeparatorItem();
	fileMenu->AddItem(new BMenuItem("Quit",
		new BMessage(B_QUIT_REQUESTED), 'Q'));

	BMenuBar* menuBar = new BMenuBar("menu");
	menuBar->AddItem(fileMenu);

	// The application opens the About window, not this window.
	BMenu* helpMenu = new BMenu("Help");
	BMenuItem* aboutItem = new BMenuItem("About FolderHop",
		new BMessage(B_ABOUT_REQUESTED));
	aboutItem->SetTarget(be_app);
	helpMenu->AddItem(aboutItem);
	menuBar->AddItem(helpMenu);

	return menuBar;
}


void
MainWindow::_BuildLayout(BMenuBar* menuBar)
{
	// Let the text line shorten long paths instead of widening the window. The
	// drive totals are never shortened: the bar next to them shrinks instead.
	fTargetView->SetTruncation(B_TRUNCATE_MIDDLE);
	fTargetView->SetExplicitMinSize(BSize(100, B_SIZE_UNSET));
	fTargetView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));

	// Menu bar on top, then the controls, then the tabs filling the rest.
	BLayoutBuilder::Group<>(this, B_VERTICAL, 0)
		.Add(menuBar)
		.AddGroup(B_VERTICAL, B_USE_SMALL_SPACING)
			.SetInsets(B_USE_WINDOW_SPACING)
			.AddGroup(B_HORIZONTAL)
				.Add(fDriveField)
				.Add(fFolderButton)
				.Add(fZoomOutButton)
				.AddGlue()
				.Add(fScanButton)
			.End()
			.Add(fTargetView)
			.AddGroup(B_HORIZONTAL)
				.Add(fVolumeView)
				// The high weight gives the bar its full width before any
				// space is left empty.
				.Add(fUsedSpaceBar, 100.0f)
				.AddGlue()
			.End()
			.Add(fStatusBar)
		.End()
		.Add(fTabView);
}


// #pragma mark - Choosing what to scan


void
MainWindow::_RebuildDriveMenu()
{
	// Remove the old entries.
	while (BMenuItem* item = fDriveMenu->RemoveItem((int32)0))
		delete item;

	// Add every drive that holds real data. This leaves out system volumes
	// that exist only in memory, and packagefs.
	bool isTargetMounted = false;
	BVolume volume;
	fVolumeRoster.Rewind();
	while (fVolumeRoster.GetNextVolume(&volume) == B_OK) {
		if (volume.Device() == fTargetDevice)
			isTargetMounted = true;

		if (!volume.IsPersistent() || volume.Capacity() <= 0
			|| Scanner::IsPackageVolume(volume.Device())) {
			continue;
		}

		// Show the name and size, for example "Haiku (64.0 GiB)".
		char name[B_FILE_NAME_LENGTH];
		if (volume.GetName(name) != B_OK)
			strlcpy(name, "Unnamed drive", sizeof(name));
		BString label(name);
		label << " (" << FormatByteSize(volume.Capacity()).c_str() << ")";

		BMessage* selected = new BMessage(kMsgDriveSelected);
		selected->AddInt32("device", volume.Device());
		BMenuItem* item = new BMenuItem(label.String(), selected);
		item->SetTarget(this);
		fDriveMenu->AddItem(item);

		// Keep the current choice marked.
		if (fTargetIsDrive && volume.Device() == fTargetDevice)
			item->SetMarked(true);
	}

	// Do not keep showing a drive's name when a folder was chosen.
	if (!fTargetIsDrive && fDriveMenu->Superitem() != NULL)
		fDriveMenu->Superitem()->SetLabel("Select a drive");

	// If the chosen drive was unmounted, go back to the boot drive.
	if (!isTargetMounted) {
		BVolume bootVolume;
		fVolumeRoster.GetBootVolume(&bootVolume);
		_SelectDrive(bootVolume.Device());

		// Mark the boot drive in the menu.
		for (int32 i = 0; i < fDriveMenu->CountItems(); i++) {
			BMenuItem* item = fDriveMenu->ItemAt(i);
			if (item->Message()->GetInt32("device", -1) == fTargetDevice)
				item->SetMarked(true);
		}
	}
}


void
MainWindow::_SelectDrive(dev_t device)
{
	// Find the folder at which the drive is mounted, for example "/boot".
	BVolume volume(device);
	BDirectory rootDirectory;
	BEntry rootEntry;
	BPath rootPath;
	if (volume.InitCheck() != B_OK
		|| volume.GetRootDirectory(&rootDirectory) != B_OK
		|| rootDirectory.GetEntry(&rootEntry) != B_OK
		|| rootEntry.GetPath(&rootPath) != B_OK) {
		_SetStatus("The selected drive is not available");
		return;
	}

	fTargetPath = rootPath.Path();
	fTargetDevice = device;
	fTargetIsDrive = true;
	_UpdateVolumeInfo();
}


void
MainWindow::_FolderChosen(const BMessage* message)
{
	// A folder can be dropped on the program while it is scanning.
	if (fIsScanning) {
		_ShowError("Please stop the current scan before choosing another "
			"folder.");
		return;
	}

	// Accept folders, and links to folders.
	entry_ref ref;
	if (message->FindRef("refs", &ref) != B_OK)
		return;
	BEntry entry(&ref, true);
	BPath path;
	if (!entry.IsDirectory() || entry.GetPath(&path) != B_OK) {
		_ShowError("Please choose a folder, not a file.");
		return;
	}

	// Treat the top folder of a drive like choosing that drive.
	const dev_t device = dev_for_path(path.Path());
	BVolume volume(device);
	BDirectory rootDirectory;
	node_ref rootNode;
	node_ref chosenNode;
	const bool isDrive = volume.GetRootDirectory(&rootDirectory) == B_OK
		&& rootDirectory.GetNodeRef(&rootNode) == B_OK
		&& entry.GetNodeRef(&chosenNode) == B_OK
		&& rootNode == chosenNode
		&& !Scanner::IsPackageVolume(device);

	fTargetPath = path.Path();
	fTargetDevice = device;
	fTargetIsDrive = isDrive;

	// Update the drive menu and start right away.
	_RebuildDriveMenu();
	_UpdateVolumeInfo();
	_StartScan();
}


void
MainWindow::_UpdateVolumeInfo()
{
	// Show what will be scanned.
	BString target;
	target << (fTargetIsDrive ? "Drive to scan: " : "Folder to scan: ")
		<< fTargetPath;
	fTargetView->SetText(target);

	// Show the space on the drive that holds it.
	BVolume volume(fTargetDevice);
	const off_t total = volume.Capacity();
	const off_t free = volume.FreeBytes();
	if (volume.InitCheck() != B_OK || total <= 0) {
		fVolumeView->SetText("");
		fUsedSpaceBar->SetPercent(-1.0f);
		return;
	}

	const off_t used = total - free;
	const double usedPercent = 100.0 * (double)used / (double)total;
	BString text;
	text.SetToFormat("Total: %s    Used: %s (%.1f %%)    Free: %s (%.1f %%)",
		FormatByteSize(total).c_str(), FormatByteSize(used).c_str(),
		usedPercent, FormatByteSize(free).c_str(), 100.0 - usedPercent);
	fVolumeView->SetText(text);
	fUsedSpaceBar->SetPercent((float)usedPercent);
}


// #pragma mark - Scanning


void
MainWindow::_StartScan()
{
	if (fTargetPath.IsEmpty())
		return;

	BMessage request(kMsgRunScan);
	request.AddString("path", fTargetPath);

	// The used space is needed for the progress bar. It is only meaningful
	// when the whole drive is scanned.
	if (fTargetIsDrive) {
		BVolume volume(fTargetDevice);
		request.AddInt64("used_bytes", volume.Capacity() - volume.FreeBytes());
	}

	_UpdateVolumeInfo();
	_SetScanning(true);
	_SetStatus("Scanning" B_UTF8_ELLIPSIS);

	fScanner->PrepareForScan();
	fScanner->PostMessage(&request);
}


void
MainWindow::_StopScan()
{
	// The scanner confirms with kMsgScanStopped.
	fScanner->RequestStop();
	_SetStatus("Stopping" B_UTF8_ELLIPSIS);
}


void
MainWindow::_SetScanning(bool scanning)
{
	fIsScanning = scanning;

	// The target cannot be changed during a scan.
	fDriveField->SetEnabled(!scanning);
	fFolderButton->SetEnabled(!scanning);
	fScanButton->SetLabel(scanning ? "Stop" : "Scan");

	// Empty the progress bar. SetTo(0) alone leaves the old bar on screen, so
	// the whole bar is drawn again.
	fStatusBar->Reset();
	fStatusBar->Invalidate();
}


void
MainWindow::_ShowProgress(const BMessage* message)
{
	// Ignore late updates from a scan that has just ended.
	if (!fIsScanning)
		return;

	BString text("Scanning" B_UTF8_ELLIPSIS " ");
	text << message->GetInt64("items", 0) << " items checked";

	// The percentage is negative when only a folder is scanned.
	const float percent = message->GetFloat("percent", -1.0f);
	fStatusBar->SetTo(percent > 0.0f ? percent : 0.0f, text);
}


void
MainWindow::_ScanDone(const BMessage* message)
{
	SizeNode* newRoot = NULL;
	if (message->FindPointer("root", (void**)&newRoot) != B_OK)
		return;

	// Remove the rows of the old result before deleting it.
	fTreeView->Clear();
	fFilesView->Clear();
	fZoomLevels.clear();
	fZoomOutButton->SetEnabled(false);
	fRoot.reset(newRoot);
	fTreeView->SetRoot(fRoot.get());
	fFilesView->SetRoot(fRoot.get());

	_SetScanning(false);
	_UpdateVolumeInfo();
	fExportItem->SetEnabled(true);

	// Summarise the result. Include the path, because the lines above it can
	// change afterwards, for example when a scanned USB drive is removed.
	const double seconds = message->GetInt64("duration", 0) / 1000000.0;
	BString text;
	text.SetToFormat("Scan complete in %.1f seconds: ", seconds);
	text << fRoot->fileCount << " files, " << fRoot->folderCount
		<< " folders, " << FormatByteSize(fRoot->allocated).c_str()
		<< " allocated in " << fRoot->FullPath().c_str();

	const int64 unreadable = message->GetInt64("unreadable", 0);
	if (unreadable > 0)
		text << ". " << unreadable << " items could not be read";

	// Sizes inside installed packages differ from the space on the drive.
	if (message->GetBool("package_volume", false))
		text << ". Installed package files show their uncompressed size";

	_SetStatus(text);
}


void
MainWindow::_ScanFailed(const BMessage* message)
{
	_SetScanning(false);
	_SetStatus("Scan failed");

	BString text("The folder could not be scanned.\n\n");
	text << strerror(message->GetInt32("error", B_ERROR));
	_ShowError(text);
}


// #pragma mark - Actions on the selected item


SizeListView*
MainWindow::_ActiveList() const
{
	// The tree is the first tab.
	if (fTabView->Selection() == 0)
		return fTreeView;

	return fFilesView;
}


void
MainWindow::_ItemInvoked()
{
	// Double-clicking shows files in Tracker. Folders are opened in the tree
	// with their arrow instead.
	SizeNode* node = _ActiveList()->SelectedNode();
	if (node != NULL && !node->isFolder)
		_ShowInTracker();
}


void
MainWindow::_ShowContextMenu(const BMessage* message)
{
	SizeNode* node = _ActiveList()->SelectedNode();
	BPoint where;
	if (node == NULL || message->FindPoint("where", &where) != B_OK)
		return;

	BPopUpMenu* menu = new BPopUpMenu("context", false, false);

	// Folders can be zoomed into, except the one that is already on top.
	if (node->isFolder) {
		BMenuItem* zoomInItem = new BMenuItem("Zoom In",
			new BMessage(kMsgZoomIn));
		zoomInItem->SetEnabled(node != _ShownRoot() && !node->children.empty());
		menu->AddItem(zoomInItem);
	}
	if (!fZoomLevels.empty())
		menu->AddItem(new BMenuItem("Zoom Out", new BMessage(kMsgZoomOut)));
	if (menu->CountItems() > 0)
		menu->AddSeparatorItem();

	menu->AddItem(new BMenuItem("Open in Tracker",
		new BMessage(kMsgShowInTracker)));

	// The folder on top cannot be moved, and nothing can be moved while a scan
	// is running.
	BMenuItem* trashItem = new BMenuItem("Move to Trash" B_UTF8_ELLIPSIS,
		new BMessage(kMsgMoveToTrash));
	trashItem->SetEnabled(!fIsScanning && node != _ShownRoot());
	menu->AddItem(trashItem);

	// Open the menu without blocking the window. It deletes itself.
	menu->SetTargetForItems(this);
	menu->SetAsyncAutoDestruct(true);
	menu->Go(where, true, true, true);
}


void
MainWindow::_ShowInTracker()
{
	SizeNode* node = _ActiveList()->SelectedNode();
	if (node == NULL)
		return;

	const status_t error = ShowInTracker(node->FullPath());
	if (error != B_OK) {
		BString text("The item could not be shown in Tracker.\n\n");
		text << strerror(error);
		_ShowError(text);
	}
}


void
MainWindow::_MoveToTrash()
{
	SizeNode* node = _ActiveList()->SelectedNode();
	if (node == NULL || node == _ShownRoot() || fIsScanning)
		return;

	// Refuse items that the system needs.
	const std::string path = node->FullPath();
	std::string reason;
	if (!CanMoveToTrash(path, reason)) {
		_ShowError(reason.c_str());
		return;
	}

	// Always ask first.
	BString question;
	question << "Move this " << (node->isFolder ? "folder" : "file")
		<< " to the Trash?\n\n" << path.c_str() << "\n"
		<< FormatByteSize(node->allocated).c_str();
	if (node->isFolder)
		question << ", " << node->ItemCount() << " items inside";
	BAlert* alert = new BAlert("Move to Trash", question, "Cancel",
		"Move to Trash", NULL, B_WIDTH_AS_USUAL, B_WARNING_ALERT);
	alert->SetShortcut(0, B_ESCAPE);
	if (alert->Go() != 1)
		return;

	// Nothing in the results changes if this fails.
	bool canRestore = false;
	const status_t error = MoveToTrash(path, canRestore);
	if (error != B_OK) {
		BString text("The item could not be moved to the Trash.\n\n");
		text << strerror(error);
		_ShowError(text);
		return;
	}

	// Remove all rows that point to the item before deleting it.
	const std::string freed = FormatByteSize(node->allocated);
	fTreeView->RemoveNode(node);
	fFilesView->Clear();
	node->Detach().reset();

	// Show the new totals.
	fTreeView->RefreshAllRows();
	fFilesView->SetRoot(_ShownRoot());
	_UpdateVolumeInfo();

	BString text;
	text << "Moved to Trash. Empty the Trash to free " << freed.c_str();
	if (!canRestore)
		text << ". Tracker's Restore will not work for this item";
	_SetStatus(text);
}


// #pragma mark - Showing only a part of the scan


// The folder on top of the lists: the latest one that was zoomed into, or the
// whole scan. NULL before the first scan.
SizeNode*
MainWindow::_ShownRoot() const
{
	if (!fZoomLevels.empty())
		return fZoomLevels.back().folder;

	return fRoot.get();
}


void
MainWindow::_ZoomIn()
{
	SizeNode* node = _ActiveList()->SelectedNode();
	if (node == NULL || !node->isFolder || node->children.empty()
		|| node == _ShownRoot()) {
		return;
	}

	// Remember how the tree looks now, then show only this folder.
	ZoomLevel level;
	level.folder = node;
	level.previousState = fTreeView->GetState();
	fZoomLevels.push_back(level);
	_ShownRootChanged();
}


void
MainWindow::_ZoomOut()
{
	if (fZoomLevels.empty())
		return;

	// Go back one step, and open the same folders as before.
	const TreeState previousState = fZoomLevels.back().previousState;
	fZoomLevels.pop_back();
	_ShownRootChanged();
	fTreeView->RestoreState(previousState);
}


// Fills both lists after zooming in or out.
void
MainWindow::_ShownRootChanged()
{
	SizeNode* root = _ShownRoot();
	fTreeView->SetRoot(root);
	fFilesView->SetRoot(root);
	fZoomOutButton->SetEnabled(!fZoomLevels.empty());

	// Leave the progress text alone while a new scan is running.
	if (fIsScanning)
		return;

	BString text("Showing ");
	text << root->FullPath().c_str() << ": " << root->fileCount << " files, "
		<< root->folderCount << " folders, "
		<< FormatByteSize(root->allocated).c_str() << " allocated";
	_SetStatus(text);
}


// #pragma mark - CSV export


void
MainWindow::_ChooseCsvFile()
{
	if (!fRoot)
		return;

	if (fCsvPanel == NULL) {
		BMessenger target(this);
		fCsvPanel = new BFilePanel(B_SAVE_PANEL, &target, NULL, 0, false,
			new BMessage(kMsgCsvFileChosen));
		fCsvPanel->SetSaveText("FolderHop.csv");
	}
	fCsvPanel->Show();
}


void
MainWindow::_ExportCsv(const BMessage* message)
{
	entry_ref directory;
	const char* name = NULL;
	if (!fRoot || message->FindRef("directory", &directory) != B_OK
		|| message->FindString("name", &name) != B_OK) {
		return;
	}

	// Build the full path of the new file.
	BPath path(&directory);
	status_t error = path.InitCheck();
	if (error == B_OK)
		error = path.Append(name);
	if (error == B_OK)
		error = WriteCsv(*_ShownRoot(), path.Path());

	if (error != B_OK) {
		BString text("The CSV file could not be written.\n\n");
		text << strerror(error);
		_ShowError(text);
		return;
	}

	// Leave the progress text alone if a new scan is already running.
	if (!fIsScanning) {
		BString text("Exported to ");
		text << path.Path();
		_SetStatus(text);
	}
}


// #pragma mark - Messages to the user


void
MainWindow::_SetStatus(const char* text)
{
	fStatusBar->SetTo(fStatusBar->CurrentValue(), text);
}


void
MainWindow::_ShowError(const char* text)
{
	BAlert* alert = new BAlert(kAppFullName, text, "OK", NULL, NULL,
		B_WIDTH_AS_USUAL, B_STOP_ALERT);
	alert->SetFlags(alert->Flags() | B_CLOSE_ON_ESCAPE);

	// Do not block the window while the message is shown.
	alert->Go(NULL);
}
