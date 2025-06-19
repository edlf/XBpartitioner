#ifndef FATXGUI_DISK_MAP_HPP_
#define FATXGUI_DISK_MAP_HPP_

// A bar with the partitions along the disk; click to select, right-click for
// the partition's menu

#include <windows.h>

#include <vector>

#include "workspace.hpp"

namespace fatxgui
{

// Sent to the parent when a partition is clicked: wparam is its index in the
// source's parts, lparam true for a right-click
const UINT WM_FATXGUI_MAP_CLICK = WM_APP + 2;

class DiskMap
{
  public:
    explicit DiskMap(const Workspace &workspace) : m_workspace(workspace)
    {
    }
    DiskMap(const DiskMap &) = delete;
    DiskMap &operator=(const DiskMap &) = delete;

    void Create(HWND parent, int id);
    HWND Window() const
    {
        return m_window;
    }
    void SetFont(HFONT font)
    {
        m_font = font;
    }
    // After the partitions, the selection or the size changed
    void Update();

  private:
    static LRESULT CALLBACK Procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
    LRESULT Handle(UINT message, WPARAM wparam, LPARAM lparam);
    // Where each partition is, in the window
    std::vector<RECT> Segments() const;
    void Paint();
    void PaintSegment(HDC dc, const RECT &where, int part) const;
    void Click(LPARAM position, bool right);
    void UpdateTooltips();

    const Workspace &m_workspace;
    HWND m_window = nullptr;
    HWND m_tooltip = nullptr;
    HFONT m_font = nullptr;
    int m_tools = 0; // Tooltips added
};

} // namespace fatxgui

#endif // FATXGUI_DISK_MAP_HPP_
