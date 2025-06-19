#define NOMINMAX
#include "windows_shell.hpp"

#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shobjidl.h>

#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")

namespace fatxgui
{

namespace
{

// How Explorer hands over dropped files, as Windows asks for it when the
// window runs with more rights than Explorer
const UINT COPY_GLOBAL_DATA = 0x0049;

LRESULT CALLBACK drops_to_parent(HWND control, UINT message, WPARAM wparam, LPARAM lparam, UINT_PTR, DWORD_PTR)
{
    if (message == WM_DROPFILES)
    {
        return SendMessageW(GetParent(control), WM_DROPFILES, wparam, lparam);
    }
    if (message == WM_NCDESTROY)
    {
        RemoveWindowSubclass(control, drops_to_parent, 0);
    }
    return DefSubclassProc(control, message, wparam, lparam);
}

} // namespace

void accept_dropped_files(HWND window)
{
    for (const UINT message : {(UINT)WM_DROPFILES, (UINT)WM_COPYDATA, COPY_GLOBAL_DATA})
    {
        ChangeWindowMessageFilterEx(window, message, MSGFLT_ALLOW, nullptr);
    }
    DragAcceptFiles(window, TRUE);
}

void forward_dropped_files(HWND control)
{
    SetWindowSubclass(control, drops_to_parent, 0, 0);
    accept_dropped_files(control);
}

std::vector<std::filesystem::path> dropped_files(HDROP drop)
{
    std::vector<std::filesystem::path> paths;
    const UINT count = DragQueryFileW(drop, 0xFFFFFFFF, nullptr, 0);
    for (UINT i = 0; i < count; i++)
    {
        std::wstring path(DragQueryFileW(drop, i, nullptr, 0) + 1, L'\0');
        path.resize(DragQueryFileW(drop, i, path.data(), (UINT)path.size()));
        if (!path.empty())
        {
            paths.push_back(path);
        }
    }
    DragFinish(drop);
    return paths;
}

bool pick_file(HWND owner, bool save, std::wstring *path)
{
    wchar_t buffer[MAX_PATH * 4] = L"";
    if (!path->empty())
    {
        wcsncpy_s(buffer, path->c_str(), _TRUNCATE);
    }
    OPENFILENAMEW ofn = {sizeof(ofn)};
    ofn.hwndOwner = owner;
    ofn.lpstrFilter = L"Images (*.img, *.bin, *.raw)\0*.img;*.bin;*.raw\0All files\0*.*\0";
    ofn.lpstrFile = buffer;
    ofn.nMaxFile = ARRAYSIZE(buffer);
    ofn.lpstrDefExt = save ? L"img" : nullptr;
    ofn.Flags = OFN_NOCHANGEDIR | OFN_EXPLORER | (save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
    const BOOL ok = save ? GetSaveFileNameW(&ofn) : GetOpenFileNameW(&ofn);
    if (ok)
    {
        *path = buffer;
    }
    return ok != FALSE;
}

bool pick_folder(HWND owner, std::wstring *path)
{
    IFileOpenDialog *dialog = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog))))
    {
        return false;
    }
    DWORD options = 0;
    dialog->GetOptions(&options);
    dialog->SetOptions(options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
    bool ok = false;
    if (SUCCEEDED(dialog->Show(owner)))
    {
        IShellItem *item = nullptr;
        if (SUCCEEDED(dialog->GetResult(&item)))
        {
            PWSTR name = nullptr;
            if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &name)))
            {
                *path = name;
                CoTaskMemFree(name);
                ok = true;
            }
            item->Release();
        }
    }
    dialog->Release();
    return ok;
}

bool recycle_files(HWND owner, const std::vector<std::filesystem::path> &paths)
{
    IFileOperation *operation = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOperation, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&operation))))
    {
        return false;
    }
    operation->SetOwnerWindow(owner);
    operation->SetOperationFlags(FOFX_RECYCLEONDELETE | FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_WANTNUKEWARNING);
    bool all = true;
    for (const std::filesystem::path &path : paths)
    {
        IShellItem *item = nullptr;
        if (FAILED(SHCreateItemFromParsingName(path.c_str(), nullptr, IID_PPV_ARGS(&item))))
        {
            all = false;
            continue;
        }
        all = SUCCEEDED(operation->DeleteItem(item, nullptr)) && all;
        item->Release();
    }
    BOOL aborted = FALSE;
    all = SUCCEEDED(operation->PerformOperations()) && all;
    operation->GetAnyOperationsAborted(&aborted);
    operation->Release();
    return all && !aborted;
}

void open_file(HWND owner, const std::filesystem::path &path)
{
    ShellExecuteW(owner, nullptr, path.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

void edit_in_notepad(HWND owner, const std::filesystem::path &path)
{
    const std::wstring quoted = L"\"" + path.wstring() + L"\"";
    ShellExecuteW(owner, nullptr, L"notepad.exe", quoted.c_str(), nullptr, SW_SHOWNORMAL);
}

void show_properties(HWND owner, const std::filesystem::path &path)
{
    SHELLEXECUTEINFOW info = {sizeof(info)};
    info.fMask = SEE_MASK_INVOKEIDLIST;
    info.hwnd = owner;
    info.lpVerb = L"properties";
    info.lpFile = path.c_str();
    info.nShow = SW_SHOWNORMAL;
    ShellExecuteExW(&info);
}

bool is_elevated()
{
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token))
    {
        return false;
    }
    TOKEN_ELEVATION elevation = {};
    DWORD size = 0;
    const bool elevated = GetTokenInformation(token, TokenElevation, &elevation, sizeof(elevation), &size) && elevation.TokenIsElevated;
    CloseHandle(token);
    return elevated;
}

void restart_elevated(HWND window)
{
    wchar_t exe[MAX_PATH];
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    if ((INT_PTR)ShellExecuteW(nullptr, L"runas", exe, nullptr, nullptr, SW_SHOWNORMAL) > 32)
    {
        PostMessageW(window, WM_CLOSE, 0, 0);
    }
}

} // namespace fatxgui
