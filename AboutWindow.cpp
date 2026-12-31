#include "AboutWindow.h"

#include <AppFileInfo.h>
#include <Application.h>
#include <Button.h>
#include <File.h>
#include <Font.h>
#include <LayoutBuilder.h>
#include <Roster.h>
#include <String.h>
#include <StringView.h>

#include <math.h>

#include "AnimatedIconView.h"
#include "AppInfo.h"


// The side of the moving icon, for the standard font size.
static const int32 kIconSize = 128;


// Reads the version from the program file, where FolderHop.rdef puts it. That
// way the number is written down in only one place.
static BString
VersionText()
{
	app_info info;
	BFile file;
	BAppFileInfo fileInfo;
	version_info version;
	if (be_app->GetAppInfo(&info) != B_OK
		|| file.SetTo(&info.ref, B_READ_ONLY) != B_OK
		|| fileInfo.SetTo(&file) != B_OK
		|| fileInfo.GetVersionInfo(&version, B_APP_VERSION_KIND) != B_OK) {
		return "Unknown version";
	}

	BString text;
	text.SetToFormat("Version %" B_PRIu32 ".%" B_PRIu32 ".%" B_PRIu32,
		version.major, version.middle, version.minor);
	return text;
}


// Creates a line of text in the middle of the window.
static BStringView*
CreateCentredText(const char* name, const char* text)
{
	BStringView* view = new BStringView(name, text);
	view->SetAlignment(B_ALIGN_CENTER);
	view->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
	return view;
}


AboutWindow::AboutWindow()
	:
	BWindow(BRect(0, 0, 300, 100), "About FolderHop", B_TITLED_WINDOW,
		B_NOT_RESIZABLE | B_NOT_ZOOMABLE | B_NOT_MINIMIZABLE
			| B_ASYNCHRONOUS_CONTROLS | B_AUTO_UPDATE_SIZE_LIMITS
			| B_CLOSE_ON_ESCAPE)
{
	// Show the name in larger, bold letters.
	BStringView* nameView = CreateCentredText("name", kAppFullName);
	BFont nameFont(be_bold_font);
	nameFont.SetSize(roundf(nameFont.Size() * 1.4f));
	nameView->SetFont(&nameFont);

	BButton* okButton = new BButton("ok", "OK", new BMessage(B_QUIT_REQUESTED));

	// The icon on top, then the texts, then the button.
	BLayoutBuilder::Group<>(this, B_VERTICAL, B_USE_DEFAULT_SPACING)
		.SetInsets(B_USE_WINDOW_INSETS)
		.AddGroup(B_HORIZONTAL, 0)
			.AddGlue()
			.Add(new AnimatedIconView(kIconSize))
			.AddGlue()
		.End()
		.AddGroup(B_VERTICAL, B_USE_SMALL_SPACING)
			.Add(nameView)
			.Add(CreateCentredText("version", VersionText()))
			.Add(CreateCentredText("description",
				"Shows how much space folders and files use."))
			.Add(CreateCentredText("author", "Created by Adin Aronson"))
		.End()
		.AddGroup(B_HORIZONTAL, 0)
			.AddGlue()
			.Add(okButton)
			.AddGlue()
		.End();

	SetDefaultButton(okButton);
	CenterOnScreen();
}
