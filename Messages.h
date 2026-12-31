#ifndef MESSAGES_H
#define MESSAGES_H

#include <SupportDefs.h>

// Message codes sent between the application, the window, the lists and the
// scanner.
enum {
	// Choosing what to scan
	kMsgDriveSelected		= 'drvs',
	kMsgChooseFolder		= 'chfd',
	kMsgFolderChosen		= 'fdch',
	kMsgScanOrStop			= 'scst',

	// Window to scanner
	kMsgRunScan				= 'rscn',

	// Scanner to window
	kMsgScanProgress		= 'scpr',
	kMsgScanDone			= 'scdn',
	kMsgScanStopped			= 'scsp',
	kMsgScanFailed			= 'scfl',

	// Actions on the selected item
	kMsgItemInvoked			= 'itiv',
	kMsgShowContextMenu		= 'ctxm',
	kMsgShowInTracker		= 'shtr',
	kMsgMoveToTrash			= 'mvtr',
	kMsgZoomIn				= 'zmin',
	kMsgZoomOut				= 'zmou',

	// CSV export
	kMsgExportCsv			= 'excs',
	kMsgCsvFileChosen		= 'csch'
};

#endif	// MESSAGES_H
