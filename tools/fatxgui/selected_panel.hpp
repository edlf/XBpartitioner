#ifndef FATXGUI_SELECTED_PANEL_HPP_
#define FATXGUI_SELECTED_PANEL_HPP_

// The selected partition: what it is, and what can be done to it

#include <windows.h>

#include <string>

#include "partition_actions.hpp"
#include "tone.hpp"
#include "win_controls.hpp"

namespace fatxgui
{

class SelectedPanel
{
  public:
    SelectedPanel(const Workspace &workspace, PartitionActions &actions) : m_workspace(workspace), m_actions(actions)
    {
    }
    SelectedPanel(const SelectedPanel &) = delete;
    SelectedPanel &operator=(const SelectedPanel &) = delete;

    // The controls are the parent's children
    void Create(HWND parent);
    void SetFont(const UiFont &font) const;
    int Height() const;
    void Place(const RECT &where);
    void Update();
    // A click on the Change... button
    void ChangeClusterSize();
    // The cluster size combo changed
    void UpdateClusterButton();
    // For WM_CTLCOLORSTATIC; null if it isn't the status line
    HBRUSH OnStaticColor(HWND control, HDC dc) const;

  private:
    // What's wrong or can't be done, and how bad that is
    struct Status
    {
        std::string text;
        Tone tone;
    };

    std::string Summary(const Part &part) const;
    Status StatusOf(const Part &part) const;
    void ShowControls(bool visible) const;
    void ShowUsage(const Part &part) const;
    void PlaceButtons(const RECT &row) const;
    uint32_t ChosenClusterBytes() const;
    HWND Item(int id) const
    {
        return GetDlgItem(m_parent, id);
    }

    const Workspace &m_workspace;
    PartitionActions &m_actions;
    HWND m_parent = nullptr;
    Tone m_status_tone = TONE_DIM;
};

} // namespace fatxgui

#endif // FATXGUI_SELECTED_PANEL_HPP_
