#include "App.h"

#include <Entry.h>
#include <Message.h>
#include <Messenger.h>
#include <Window.h>

#include "AboutWindow.h"
#include "AppInfo.h"
#include "MainWindow.h"
#include "Messages.h"


App::App()
	:
	BApplication(kAppSignature),
	fWindow(NULL)
{
	// The window is created here, before ReadyToRun(), because dropped folders
	// and command line arguments can arrive before ReadyToRun() is called.
	fWindow = new MainWindow();
}


void
App::ReadyToRun()
{
	fWindow->Show();
}


void
App::RefsReceived(BMessage* message)
{
	// Pass on the first dropped item. The window checks that it is a folder.
	entry_ref ref;
	if (message->FindRef("refs", &ref) == B_OK) {
		BMessage folderChosen(kMsgFolderChosen);
		folderChosen.AddRef("refs", &ref);
		BMessenger(fWindow).SendMessage(&folderChosen);
	}
}


void
App::ArgvReceived(int32 argc, char** argv)
{
	// The first argument after the program name is the folder to scan.
	if (argc < 2)
		return;

	entry_ref ref;
	if (get_ref_for_path(argv[1], &ref) == B_OK) {
		BMessage folderChosen(kMsgFolderChosen);
		folderChosen.AddRef("refs", &ref);
		BMessenger(fWindow).SendMessage(&folderChosen);
	}
}


void
App::AboutRequested()
{
	// If the About window is already open, bring it to the front.
	if (fAboutWindow.LockTarget()) {
		BLooper* looper = NULL;
		fAboutWindow.Target(&looper);
		static_cast<BWindow*>(looper)->Activate();
		looper->Unlock();
		return;
	}

	// Otherwise open it. The window deletes itself when it is closed.
	AboutWindow* window = new AboutWindow();
	fAboutWindow = BMessenger(window);
	window->Show();
}


int
main()
{
	App app;
	app.Run();
	return 0;
}
