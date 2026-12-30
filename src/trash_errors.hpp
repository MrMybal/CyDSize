#pragma once
#include <initializer_list>
#include <windows.h>
#include <sherrors.h>

namespace cydsize::detail {
enum class Problem { all, size, path, unavailable, locked, access, readonly, missing, disk, changed, other };
inline const char* trash_advice(HRESULT code,Problem* group=nullptr) {
    auto describe=[&](Problem value,const char* text){if(group)*group=value;return text;};
    switch(code){
    case E_ABORT:
    case COPYENGINE_E_CANCELLED:
        return describe(Problem::other,"Windows stopped the operation. Check the original path and the Recycle Bin before retrying.");
    case COPYENGINE_E_RECYCLE_SIZE_TOO_BIG:
        return describe(Problem::size,"Too large for the Recycle Bin. Increase the maximum size for this drive in Recycle Bin Properties, or recycle smaller groups.");
    case COPYENGINE_E_RECYCLE_FORCE_NUKE:
    case COPYENGINE_E_RECYCLE_BIN_NOT_FOUND:
        return describe(Problem::unavailable,"The Recycle Bin is unavailable on this drive. Check its settings in Recycle Bin Properties.");
    case COPYENGINE_E_RECYCLE_PATH_TOO_LONG:
    case COPYENGINE_E_PATH_TOO_DEEP_SRC:
    case COPYENGINE_E_PATH_TOO_DEEP_DEST:
    case COPYENGINE_E_NEWFILE_NAME_TOO_LONG:
    case COPYENGINE_E_NEWFOLDER_NAME_TOO_LONG:
    case __HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE):
    case __HRESULT_FROM_WIN32(ERROR_BUFFER_OVERFLOW):
        return describe(Problem::path,"The path is too long for Windows. Shorten the name or move a parent folder closer to the drive root, then scan again.");
    case COPYENGINE_E_REQUIRES_ELEVATION:
    case COPYENGINE_E_ACCESS_DENIED_SRC:
    case COPYENGINE_E_ACCESS_DENIED_DEST:
    case E_ACCESSDENIED:
    case __HRESULT_FROM_WIN32(ERROR_PRIVILEGE_NOT_HELD):
        return describe(Problem::access,"Access denied. Check your permissions on the item and its parent folder.");
    case COPYENGINE_E_ACCESSDENIED_READONLY:
    case __HRESULT_FROM_WIN32(ERROR_WRITE_PROTECT):
        return describe(Problem::readonly,"The item or drive is read-only. Check write protection before retrying.");
    case COPYENGINE_E_SHARING_VIOLATION_SRC:
    case COPYENGINE_E_SHARING_VIOLATION_DEST:
    case __HRESULT_FROM_WIN32(ERROR_SHARING_VIOLATION):
    case __HRESULT_FROM_WIN32(ERROR_LOCK_VIOLATION):
    case __HRESULT_FROM_WIN32(ERROR_USER_MAPPED_FILE):
        return describe(Problem::locked,"An application is using the file or folder. Close it and retry.");
    case COPYENGINE_E_PATH_NOT_FOUND_SRC:
    case COPYENGINE_E_PATH_NOT_FOUND_DEST:
    case __HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND):
    case __HRESULT_FROM_WIN32(ERROR_PATH_NOT_FOUND):
        return describe(Problem::missing,"Windows cannot find the item. Check the drive and refresh the scan with F5.");
    case COPYENGINE_E_DISK_FULL:
    case COPYENGINE_E_DISK_FULL_CLEAN:
    case __HRESULT_FROM_WIN32(ERROR_DISK_FULL):
    case __HRESULT_FROM_WIN32(ERROR_HANDLE_DISK_FULL):
        return describe(Problem::disk,"The drive is full. Free up space and retry.");
    case COPYENGINE_E_FILE_TOO_LARGE:
    case __HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE):
        return describe(Problem::size,"The file exceeds the size limit of the destination file system.");
    case __HRESULT_FROM_WIN32(ERROR_NOT_READY):
    case __HRESULT_FROM_WIN32(ERROR_DEVICE_NOT_CONNECTED):
        return describe(Problem::disk,"The drive is unavailable. Reconnect it and retry.");
    default:return describe(Problem::other,nullptr);
    }
}
inline bool cancelled(HRESULT code) {
    return code==COPYENGINE_E_USER_CANCELLED || code==HRESULT_FROM_WIN32(ERROR_CANCELLED);
}
inline bool generic_failure(HRESULT code) {
    return code==E_FAIL || code==E_ABORT || code==COPYENGINE_E_CANCELLED || cancelled(code);
}
// A per-item error is often followed by a generic abort from PerformOperations.
inline HRESULT operation_error(HRESULT item, HRESULT finish, HRESULT perform) {
    for(auto code:{item,finish,perform})if(FAILED(code)&&!generic_failure(code))return code;
    for(auto code:{item,finish,perform})if(cancelled(code))return code;
    for(auto code:{item,finish,perform})if(FAILED(code))return code;
    return S_OK;
}
}
