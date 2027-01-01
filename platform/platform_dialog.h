#pragma once

// The system's dialogs for choosing a file or a folder. One is open at a time and nothing waits for it: Show opens it, the
// program goes on with its frames, and TakeChosen gives what the player chose once they have. On Linux it is the desktop's
// (its portal, else zenity); a system with neither shows none, which is logged. On Android what is chosen is no path but an address
// only platform::File opens.

#include <filesystem>
#include <optional>
#include <string>

namespace detip::native::platform {

class Window;

// Whether this system has them.
bool HasFileDialog();
bool HasFolderDialog();

// Asks for a file whose name ends with `extension` ("iso"), which the dialog calls `kind`, or for any file.
void ShowFileDialog(const Window& parent, const std::string& kind, const std::string& extension);
// Asks for a folder.
void ShowFolderDialog(const Window& parent);

// What the player chose since the last call; none while a dialog is open, after one they closed, or with none shown.
std::optional<std::filesystem::path> TakeChosenPath();

}  // namespace detip::native::platform
