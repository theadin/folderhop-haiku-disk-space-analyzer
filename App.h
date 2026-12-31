#ifndef APP_H
#define APP_H

#include <Application.h>
#include <Messenger.h>

class MainWindow;

// The application object. It owns the main window and passes on any folder
// that was dropped on the program or given on the command line.
class App : public BApplication {
public:
								App();

	virtual	void				ReadyToRun();
	virtual	void				RefsReceived(BMessage* message);
	virtual	void				ArgvReceived(int32 argc, char** argv);
	virtual	void				AboutRequested();

private:
			MainWindow*			fWindow;
			BMessenger			fAboutWindow;
};

#endif	// APP_H
