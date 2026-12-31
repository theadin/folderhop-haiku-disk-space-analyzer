#ifndef ABOUT_WINDOW_H
#define ABOUT_WINDOW_H

#include <Window.h>

// The About window: the moving icon, and the name, version and author of the
// program. The other windows can still be used while it is open.
class AboutWindow : public BWindow {
public:
								AboutWindow();
};

#endif	// ABOUT_WINDOW_H
