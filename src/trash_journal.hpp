#pragma once
#include <windows.h>
#include <objbase.h>
#include <array>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <string>
#include <stdexcept>

namespace cydsize::detail {
struct JournalError : std::runtime_error {
    DWORD code;
    JournalError(const char* context, DWORD error) : std::runtime_error(context), code(error) {}
};
// Byte zero serializes journal updates. Each worker holds a separate byte
// throughout its lifetime, so a crash releases ownership without a timeout.
class TrashJournal {
    struct File {
        HANDLE value = INVALID_HANDLE_VALUE;
        ~File() { if (value != INVALID_HANDLE_VALUE) CloseHandle(value); }
    } locks_, data_;
    std::uint64_t cursor_ = 0, owner_ = 0;

    [[noreturn]] static void fail(const char* operation, DWORD code = GetLastError()) {
        throw JournalError(operation,code);
    }
    bool lock(std::uint64_t offset, bool wait) {
        OVERLAPPED range{};
        range.Offset = static_cast<DWORD>(offset);
        range.OffsetHigh = static_cast<DWORD>(offset >> 32);
        if (LockFileEx(locks_.value, LOCKFILE_EXCLUSIVE_LOCK | (wait ? 0 : LOCKFILE_FAIL_IMMEDIATELY),
                       0, 1, 0, &range)) return true;
        const auto error = GetLastError();
        if (!wait && error == ERROR_LOCK_VIOLATION) return false;
        fail("Cannot lock Recycle Bin history", error);
    }
    void unlock(std::uint64_t offset) {
        UnlockFile(locks_.value, static_cast<DWORD>(offset), static_cast<DWORD>(offset >> 32), 1, 0);
    }
    void seek() {
        LARGE_INTEGER pos{};
        pos.QuadPart = static_cast<LONGLONG>(cursor_);
        if (!SetFilePointerEx(data_.value, pos, nullptr, FILE_BEGIN)) fail("Cannot seek history");
    }
public:
    struct Transaction {
        TrashJournal& journal;
        explicit Transaction(TrashJournal& value) : journal(value) { journal.lock(0, true); }
        ~Transaction() { journal.unlock(0); }
        Transaction(const Transaction&) = delete;
    };
    explicit TrashJournal(const std::filesystem::path& directory) {
        constexpr DWORD share = FILE_SHARE_READ | FILE_SHARE_WRITE;
        locks_.value = CreateFileW((directory / L"owner.lock").c_str(), GENERIC_READ | GENERIC_WRITE,
                                   share, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (locks_.value == INVALID_HANDLE_VALUE) fail("Cannot open Recycle Bin lock");
        do {
            GUID id{};
            if (FAILED(CoCreateGuid(&id))) fail("Cannot create task ID", ERROR_GEN_FAILURE);
            std::memcpy(&owner_, &id, sizeof(owner_));
        } while (!owner_ || !lock(owner_, false));
        data_.value = CreateFileW((directory / L"history.jsonl").c_str(), GENERIC_READ | GENERIC_WRITE,
                                  share, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (data_.value == INVALID_HANDLE_VALUE) fail("Cannot write Recycle Bin history");
    }
    TrashJournal(const TrashJournal&) = delete;
    std::uint64_t owner() const { return owner_; }
    bool active(std::uint64_t id) {
        if (!id) return false;
        if (id == owner_ || !lock(id, false)) return true;
        unlock(id);
        return false;
    }
    // Called only inside a Transaction. Read just the records appended by
    // other instances since our last write. Only a torn final line is dropped.
    template<class Receive> void read(Receive receive) {
        LARGE_INTEGER size{};
        if (!GetFileSizeEx(data_.value, &size)) fail("Cannot read Recycle Bin history");
        if (size.QuadPart < static_cast<LONGLONG>(cursor_)) fail("Cannot read Recycle Bin history", ERROR_INVALID_DATA);
        if (size.QuadPart == static_cast<LONGLONG>(cursor_)) return;
        seek();
        std::array<char, 65536> buffer;
        std::string line;
        for (;;) {
            DWORD count = 0;
            if (!ReadFile(data_.value, buffer.data(), static_cast<DWORD>(buffer.size()), &count, nullptr))
                fail("Cannot read Recycle Bin history");
            if (!count) break;
            const char* start = buffer.data();
            const char* end = start + count;
            while (const auto* nl = static_cast<const char*>(std::memchr(start, '\n', end - start))) {
                line.append(start, nl);
                receive(line);
                cursor_ += line.size() + 1;
                line.clear();
                start = nl + 1;
            }
            line.append(start, end);
        }
        if (!line.empty()) {
            seek();
            if (!SetEndOfFile(data_.value)) fail("Cannot recover interrupted history append");
        }
    }
    void append(const std::string& line) {
        DWORD written = 0;
        if (line.size() > MAXDWORD || !WriteFile(data_.value, line.data(), static_cast<DWORD>(line.size()), &written, nullptr)
            || written != line.size()) fail("Cannot write Recycle Bin history", ERROR_WRITE_FAULT);
        cursor_ += written;
    }
    void commit() {
        if (!FlushFileBuffers(data_.value)) fail("Cannot write Recycle Bin history");
    }
};
}
