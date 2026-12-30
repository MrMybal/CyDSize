#include "platform.hpp"
#include <cydsize/scanner.hpp>
#include <shlobj.h>
#include <shlwapi.h>
#include <commdlg.h>
#include <shellapi.h>
#include <cydoc_link.hpp>
#include <vector>
#include <stdexcept>
namespace platform {
namespace {
const wchar_t* shell_keys[]={L"Software\\Classes\\Directory\\shell\\CyDSize.get",L"Software\\Classes\\Drive\\shell\\CyDSize.get",L"Software\\Classes\\Directory\\Background\\shell\\CyDSize.get"};
std::wstring scan_command(bool background) {
    // A final dot avoids a quoted drive root ending in a backslash.
    return L"\""+(executable_directory()/L"CyDSize.exe").wstring()+L"\" --scan \""+(background?L"%V":L"%1")+L"\\.\"";
}
void registry_string(const std::wstring& key,const wchar_t* name,const std::wstring& value) {
    HKEY handle=nullptr;
    const auto opened=RegCreateKeyExW(HKEY_CURRENT_USER,key.c_str(),0,nullptr,0,KEY_SET_VALUE,nullptr,&handle,nullptr);
    if(opened!=ERROR_SUCCESS)throw std::runtime_error("Cannot update Explorer context menu");
    const auto written=RegSetValueExW(handle,name,0,REG_SZ,reinterpret_cast<const BYTE*>(value.c_str()),static_cast<DWORD>((value.size()+1)*sizeof(wchar_t)));
    RegCloseKey(handle);
    if(written!=ERROR_SUCCESS)throw std::runtime_error("Cannot update Explorer context menu");
}
}
bool explorer_menu_installed() {
    for(std::size_t i=0;i<3;++i){
        const auto key=std::wstring(shell_keys[i])+L"\\command";
        wchar_t value[32768];DWORD size=sizeof(value),type=0;
        if(RegGetValueW(HKEY_CURRENT_USER,key.c_str(),nullptr,RRF_RT_REG_SZ,&type,value,&size)!=ERROR_SUCCESS||std::wstring(value)!=scan_command(i==2))return false;
    }
    return true;
}
void set_explorer_menu(bool enabled) {
    for(std::size_t i=0;i<3;++i){
        if(enabled){
            registry_string(shell_keys[i],nullptr,L"CyDSize get");
            registry_string(shell_keys[i],L"Icon",L"\""+(executable_directory()/L"CyDSize.exe").wstring()+L"\",0");
            registry_string(shell_keys[i],L"MultiSelectModel",L"Single");
            registry_string(std::wstring(shell_keys[i])+L"\\command",nullptr,scan_command(i==2));
        }else{
            const auto result=RegDeleteTreeW(HKEY_CURRENT_USER,shell_keys[i]);
            if(result!=ERROR_SUCCESS&&result!=ERROR_FILE_NOT_FOUND)throw std::runtime_error("Cannot update Explorer context menu");
        }
    }
    SHChangeNotify(SHCNE_ASSOCCHANGED,SHCNF_IDLIST,nullptr,nullptr);
}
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
bool bin_properties(HWND owner) {
    PIDLIST_ABSOLUTE bin=nullptr;
    if(FAILED(SHGetKnownFolderIDList(FOLDERID_RecycleBinFolder,0,nullptr,&bin)))return false;
    SHELLEXECUTEINFOW info{sizeof(info)};
    info.hwnd=owner;
    info.fMask=SEE_MASK_INVOKEIDLIST|SEE_MASK_IDLIST|SEE_MASK_FLAG_NO_UI;
    info.lpVerb=L"properties";info.lpIDList=bin;info.nShow=SW_SHOWNORMAL;
    const bool shown=ShellExecuteExW(&info)!=FALSE;
    CoTaskMemFree(bin);
    return shown;
}
bool properties(HWND owner,const std::filesystem::path& path) {
    SHELLEXECUTEINFOW info{sizeof(info)};info.hwnd=owner;info.fMask=SEE_MASK_INVOKEIDLIST|SEE_MASK_FLAG_NO_UI;
    info.lpVerb=L"properties";info.lpFile=path.c_str();info.nShow=SW_SHOWNORMAL;
    return ShellExecuteExW(&info)!=FALSE;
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
