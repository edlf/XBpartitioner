#ifndef FATXGUI_BROWSER_PANE_HPP_
#define FATXGUI_BROWSER_PANE_HPP_

// What the browser's two panes have alike, for the view that shows them: a
// path, the rows of where it leads, and a selection

#include <stdint.h>
#include <string>
#include <vector>

namespace fatxgui
{

enum PaneRowKind
{
    PANE_ROW_DRIVE,
    PANE_ROW_FOLDER,
    PANE_ROW_FILE
};

// A row as shown, made once when the folder is read
struct PaneRow
{
    std::string label;
    PaneRowKind kind;
    std::string size;
    std::string modified;
    uint64_t bytes = 0;        // For sorting by size
    uint64_t modified_key = 0; // Later is bigger, for sorting
};

class BrowserPane
{
  public:
    virtual ~BrowserPane() = default;

    virtual std::vector<std::string> PathParts() const = 0;
    virtual const std::vector<PaneRow> &Rows() const = 0;
    // Why what's shown couldn't be read; empty if it was
    virtual const std::string &Error() const = 0;
    // A drive or folder row; nothing happens for a file
    virtual void Open(int row) = 0;
    // To a depth of the path
    virtual void GoBackTo(int depth) = 0;
    // Reads what's shown again, e.g. after a copy into it
    virtual void Refresh() = 0;
    // One flag per row
    virtual void SetSelected(const std::vector<bool> &selected) = 0;
    virtual const std::vector<bool> &Selection() const = 0;
    // What's shown and selected, and the free space
    virtual std::string Status() const = 0;
};

// "2 folders, 3 files, 1.20 MB", or what of it is selected
std::string pane_counts(const std::vector<PaneRow> &rows, const std::vector<bool> &selected);

} // namespace fatxgui

#endif // FATXGUI_BROWSER_PANE_HPP_
