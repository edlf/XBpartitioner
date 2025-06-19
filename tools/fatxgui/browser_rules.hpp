#ifndef FATXGUI_BROWSER_RULES_HPP_
#define FATXGUI_BROWSER_RULES_HPP_

// Which of the file browser's commands (ID_FILE_*, ID_MARK_*, ID_GO_* and
// ID_VOLUME_LABEL in resource.h) can be run, for every window that has one

namespace fatxgui
{

// What the browser shows, as far as the commands care
struct BrowserState
{
    bool on_pc;              // The PC's pane is the active one
    bool at_drives;          // The PC's pane lists the drives, not a folder
    int selected;            // Selected rows in the active pane
    bool one_file;           // Exactly one row selected, and it's a file
    bool partition_ready;    // The partition's folder could be read
    bool partition_writable; // ...and may be changed
};

bool browser_action_enabled(const BrowserState &state, int id);

} // namespace fatxgui

#endif // FATXGUI_BROWSER_RULES_HPP_
