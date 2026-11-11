#include "platform.hpp"
#include <cydsize/scanner.hpp>
#include <shlobj.h>
#include <shlwapi.h>
#include <commdlg.h>
#include <shellapi.h>
#include <cydoc_link.hpp>
#include <vector>
namespace platform {
std::filesystem::path executable_directory() {
    std::vector<wchar_t> buffer(32768);
    const auto n = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
    return std::filesystem::path(std::wstring(buffer.data(), n)).parent_path();
}
std::filesystem::path choose_folder(HWND owner) {
    IFileOpenDialog* dialog = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog)))) return {};
    DWORD options = 0; dialog->GetOptions(&options); dialog->SetOptions(options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
    std::filesystem::path result;
    if (SUCCEEDED(dialog->Show(owner))) {
        IShellItem* item = nullptr;
        if (SUCCEEDED(dialog->GetResult(&item))) {
            PWSTR path = nullptr;
            if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path))) { result = path; CoTaskMemFree(path); }
            item->Release();
        }
    }
    dialog->Release(); return result;
}
std::filesystem::path choose_file(HWND owner, bool save, const wchar_t* filter, const wchar_t* extension) {
    std::vector<wchar_t> path(32768);
    OPENFILENAMEW dialog{}; dialog.lStructSize = sizeof(dialog); dialog.hwndOwner = owner;
    dialog.lpstrFile = path.data(); dialog.nMaxFile = static_cast<DWORD>(path.size()); dialog.lpstrFilter = filter;
    dialog.lpstrDefExt = extension; dialog.Flags = OFN_EXPLORER | OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST | (save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
    return (save ? GetSaveFileNameW(&dialog) : GetOpenFileNameW(&dialog)) ? std::filesystem::path(path.data()) : std::filesystem::path{};
}
bool reveal(const std::filesystem::path& path) {
    PIDLIST_ABSOLUTE item = ILCreateFromPathW(path.c_str());
    if (!item) return false;
    const auto result = SHOpenFolderAndSelectItems(item, 0, nullptr, 0); ILFree(item); return SUCCEEDED(result);
}
bool open_help(const std::string& locale, const std::string& page) {
    const auto help = executable_directory() / L"Documentation" / L"Documentation.html";
    if (!std::filesystem::exists(help)) return false;
    std::vector<wchar_t> url(65536); DWORD size = static_cast<DWORD>(url.size());
    if (FAILED(UrlCreateFromPathW(help.c_str(), url.data(), &size, 0))) return false;
    const auto address = cydoc_native::link(cydsize::utf8(std::wstring(url.data())), locale, page);
    return reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr, L"open", cydsize::from_utf8(address).c_str(), nullptr, nullptr, SW_SHOWNORMAL)) > 32;
}
}
