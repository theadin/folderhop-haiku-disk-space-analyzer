#ifndef FILE_ACTIONS_H
#define FILE_ACTIONS_H

#include <SupportDefs.h>

#include <string>

// Opens the folder that contains the item in Tracker, and selects the item.
status_t ShowInTracker(const std::string& path);

// Checks whether an item may be moved to the Trash. If not, "reason" is set to
// an explanation for the user.
bool CanMoveToTrash(const std::string& path, std::string& reason);

// Moves an item to the Trash of its own drive. It is never deleted.
// "canRestore" tells whether Tracker will be able to restore it.
status_t MoveToTrash(const std::string& path, bool& canRestore);

#endif	// FILE_ACTIONS_H
