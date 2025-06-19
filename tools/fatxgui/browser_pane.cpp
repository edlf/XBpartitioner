#include "browser_pane.hpp"

#include "text.hpp"

namespace fatxgui
{

std::string pane_counts(const std::vector<PaneRow> &rows, const std::vector<bool> &selected)
{
    unsigned int folders = 0;
    unsigned int files = 0;
    unsigned int chosen = 0;
    uint64_t bytes = 0;
    uint64_t chosen_bytes = 0;
    for (size_t i = 0; i < rows.size(); i++)
    {
        const bool is_chosen = i < selected.size() && selected[i];
        folders += rows[i].kind == PANE_ROW_FOLDER ? 1 : 0;
        files += rows[i].kind == PANE_ROW_FILE ? 1 : 0;
        chosen += is_chosen ? 1 : 0;
        bytes += rows[i].bytes;
        chosen_bytes += is_chosen ? rows[i].bytes : 0;
    }
    if (chosen > 0)
    {
        return format("%u selected, %s", chosen, size_text(chosen_bytes).c_str());
    }
    return format("%u folder%s, %u file%s, %s", folders, folders == 1 ? "" : "s", files, files == 1 ? "" : "s", size_text(bytes).c_str());
}

} // namespace fatxgui
