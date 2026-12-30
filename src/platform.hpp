#pragma once
#include <filesystem>
#include <string>
#include <windows.h>
namespace platform {
std::filesystem::path executable_directory();
std::filesystem::path choose_folder(HWND owner);
std::filesystem::path choose_file(HWND owner, bool save, const wchar_t* filter, const wchar_t* extension);
bool reveal(const std::filesystem::path& path);
bool bin_properties(HWND owner);
bool properties(HWND owner,const std::filesystem::path& path);
bool open_help(const std::string& locale, const std::string& page = "overview");
bool explorer_menu_installed();
void set_explorer_menu(bool enabled);
}
