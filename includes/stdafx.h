#pragma once
#include "targetver.h"
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#define _USE_MATH_DEFINES
#pragma warning(push)
#pragma warning(disable: 4178 4244 4305 4309 4510 4996)
#include <windows.h>
#include <stdint.h>
#include <array>
#include <math.h>
#include <subauth.h>
#include <thread>
#include <mutex>
#include <set>
#include <map>
#include <iomanip>
#include <future>
#include <shlobj.h>
#include "IniReader.h"
#include "injector\injector.hpp"
#include "injector\calling.hpp"
#include "injector\hooking.hpp"
#include "injector\assembly.hpp"
#include "injector\utility.hpp"
#include "Hooking.Patterns.h"
#include "callbacks.h"
#include "log.h"
#include "ModuleList.hpp"
#include "Trampoline.h"
#include "windowed.hpp"
#include "rawinput.hpp"
#include "iathook.hpp"
#include "gameref.hpp"
#include <filesystem>
#include <stacktrace>
#include <source_location>
#include <atomic>
#include <cstdio>
#include <shellapi.h>
#include <ranges>
#include <format>
#pragma warning(pop)

#ifndef CEXP
#define CEXP extern "C" __declspec(dllexport)
#endif

#define force_return_address(addr) (*(uintptr_t*)(regs.esp - 4) = (addr))
#define return_to(addr) do { force_return_address(addr); return; } while (0)

float GetFOV(float f, float ar);
float GetFOV2(float f, float ar);
float AdjustFOV(float f, float ar, float base_ar = (4.0f / 3.0f));
float CalculateWidescreenOffset(float fWidth, float fHeight, float fScaleToWidth = 640.0f, float fScaleToHeight = 480.0f, float fOffset = 0.0f, bool bScaleToActualRes = false);
std::optional<float> ParseWidescreenHudOffset(std::string_view input);
float ClampHudAspectRatio(float value, float screenAspect, float minAspect = 4.0f / 3.0f, float maxAspect = 32.0f / 9.0f);

bool IsModuleUAL(HMODULE mod);
bool IsUALPresent();
void CreateThreadAutoClose(LPSECURITY_ATTRIBUTES lpThreadAttributes, SIZE_T dwStackSize, LPTHREAD_START_ROUTINE lpStartAddress, LPVOID lpParameter, DWORD dwCreationFlags, LPDWORD lpThreadId);
std::tuple<int32_t, int32_t> GetDesktopRes();
std::tuple<int32_t, int32_t> GetDesktopDisplayMode();
std::vector<std::tuple<int, int, int>> GetResolutionsList(bool uniqueByRefresh = true);
void GetResolutionsList(std::vector<std::string>& list, bool includeRefreshRate = false);
[[nodiscard]] uint32_t GetDesktopRefreshRate() noexcept;
uint32_t crc32(uint32_t crc, const void* buf, size_t size);

HICON CreateIconFromBMP(UCHAR* data);
HICON CreateIconFromResourceICO(UINT nID, int32_t cx, int32_t cy);

BOOL CreateProcessInJob(
    HANDLE hJob,
    LPCTSTR lpApplicationName,
    LPTSTR lpCommandLine,
    LPSECURITY_ATTRIBUTES lpProcessAttributes,
    LPSECURITY_ATTRIBUTES lpThreadAttributes,
    BOOL bInheritHandles,
    DWORD dwCreationFlags,
    LPVOID lpEnvironment,
    LPCTSTR lpCurrentDirectory,
    LPSTARTUPINFO lpStartupInfo,
    LPPROCESS_INFORMATION ppi);

template<typename T>
std::array<uint8_t, sizeof(T)> to_bytes(const T& object)
{
    std::array<uint8_t, sizeof(T)> bytes;
    const uint8_t* begin = reinterpret_cast<const uint8_t*>(std::addressof(object));
    const uint8_t* end = begin + sizeof(T);
    std::copy(begin, end, std::begin(bytes));
    return bytes;
}

template<typename T, size_t N>
auto to_bytes(const T(&arr)[N]) -> std::array<uint8_t, N - 1>
{
    std::array<uint8_t, N - 1> bytes;
    const uint8_t* begin = reinterpret_cast<const uint8_t*>(arr);
    std::copy(begin, begin + N - 1, std::begin(bytes));
    return bytes;
}

template<typename T>
T& from_bytes(const std::array<uint8_t, sizeof(T)>& bytes, T& object)
{
    static_assert(std::is_trivially_copyable<T>::value, "not a TriviallyCopyable type");
    uint8_t* begin_object = reinterpret_cast<uint8_t*>(std::addressof(object));
    std::copy(std::begin(bytes), std::end(bytes), begin_object);
    return object;
}

template<class T, class T1>
T from_bytes(const T1& bytes)
{
    static_assert(std::is_trivially_copyable<T>::value, "not a TriviallyCopyable type");
    T object;
    uint8_t* begin_object = reinterpret_cast<uint8_t*>(std::addressof(object));
    std::copy(std::begin(bytes), std::end(bytes) - (sizeof(T1) - sizeof(T)), begin_object);
    return object;
}

template <size_t n>
std::string pattern_str(const std::array<uint8_t, n> bytes)
{
    std::string result;
    result.reserve(n * 3);
    for (size_t i = 0; i < n; i++)
    {
        result += std::format("{:02X} ", bytes[i]);
    }
    return result;
}

template <typename T>
std::string pattern_str(T t)
{
    if constexpr (std::is_same<T, char>::value)
        return std::format("{} ", t);
    else
        return std::format("{:02X} ", t);
}

template <typename T, typename... Rest>
std::string pattern_str(T t, Rest... rest)
{
    std::string prefix;
    if constexpr (std::is_same<T, char>::value)
        prefix = std::format("{} ", t);
    else
        prefix = std::format("{:02X} ", t);
    return prefix + pattern_str(rest...);
}

template <size_t count = 1, typename... Args>
hook::pattern find_pattern(Args... args)
{
    hook::pattern pattern;
    ((pattern = hook::pattern(args), !pattern.count_hint(count).empty()) || ...);
    return pattern;
}

template <size_t count = 1, typename... Args>
hook::pattern find_module_pattern(HMODULE hModule, Args... args)
{
    hook::pattern pattern;
    ((pattern = hook::module_pattern(hModule, args), !pattern.count_hint(count).empty()) || ...);
    return pattern;
}

template <size_t count = 1, typename... Args>
hook::pattern find_range_pattern(uintptr_t range_start, size_t range_size, Args... args)
{
    hook::pattern pattern;
    ((pattern = hook::range_pattern(range_start, range_size, args), !pattern.count_hint(count).empty()) || ...);
    return pattern;
}

template<size_t N>
constexpr size_t length(char const (&)[N])
{
    return N - 1;
}

inline bool iequals(const std::string_view s1, const std::string_view s2)
{
    std::string str1(s1); std::string str2(s2);
    std::transform(str1.begin(), str1.end(), str1.begin(), ::tolower);
    std::transform(str2.begin(), str2.end(), str2.begin(), ::tolower);
    return (str1 == str2);
}

inline bool iequals(const std::wstring_view s1, const std::wstring_view s2)
{
    std::wstring str1(s1); std::wstring str2(s2);
    std::transform(str1.begin(), str1.end(), str1.begin(), ::towlower);
    std::transform(str2.begin(), str2.end(), str2.begin(), ::towlower);
    return (str1 == str2);
}

inline bool starts_with(const std::string_view str, const std::string_view prefix, bool case_sensitive)
{
    if (!case_sensitive)
    {
        std::string str1(str); std::string str2(prefix);
        std::transform(str1.begin(), str1.end(), str1.begin(), ::tolower);
        std::transform(str2.begin(), str2.end(), str2.begin(), ::tolower);
        return str1.starts_with(str2);
    }
    return str.starts_with(prefix);
}

inline bool starts_with(const std::wstring_view str, const std::wstring_view prefix, bool case_sensitive)
{
    if (!case_sensitive)
    {
        std::wstring str1(str); std::wstring str2(prefix);
        std::transform(str1.begin(), str1.end(), str1.begin(), ::towlower);
        std::transform(str2.begin(), str2.end(), str2.begin(), ::towlower);
        return str1.starts_with(str2);
    }
    return str.starts_with(prefix);
}

namespace module_path_detail
{
    // Text from a Win32 call that fills a buffer and returns the length it wrote. The buffer grows while the call says it
    // was too small: a returned length that reaches the capacity (a cut path) or exceeds it (the size it needs).
    template<typename Char, typename Call>
    std::basic_string<Char> ReadText(Call&& call)
    {
        constexpr size_t limit = 32768; // the longest path Windows has
        std::basic_string<Char> text(MAX_PATH, Char{});
        while (text.size() <= limit)
        {
            const auto capacity = static_cast<DWORD>(text.size());
            const DWORD length = call(text.data(), capacity);
            if (length == 0)
                return {};
            if (length < capacity)
            {
                text.resize(length);
                return text;
            }
            text.resize((std::max)(text.size() * 2, size_t(length) + 1));
        }
        return {};
    }

    template<typename Char>
    constexpr Char Separators[] = { Char('/'), Char('\\'), Char(0) };

    // A file's path with its name in the case it has on disk. GetModuleFileName returns the name in the case the loader
    // asked for (some lowercase it), and files named after a plugin should match the plugin's name.
    template<typename Char>
    std::basic_string<Char> OnDiskName(std::basic_string<Char> file)
    {
        const auto slash = file.find_last_of(Separators<Char>);
        if (slash == std::basic_string<Char>::npos)
            return file;
        if constexpr (std::same_as<Char, char>)
        {
            WIN32_FIND_DATAA found{};
            if (const HANDLE search = ::FindFirstFileExA(file.c_str(), FindExInfoBasic, &found, FindExSearchNameMatch, nullptr, 0); search != INVALID_HANDLE_VALUE)
            {
                ::FindClose(search);
                file.replace(slash + 1, std::string::npos, found.cFileName);
            }
        }
        else
        {
            WIN32_FIND_DATAW found{};
            if (const HANDLE search = ::FindFirstFileExW(file.c_str(), FindExInfoBasic, &found, FindExSearchNameMatch, nullptr, 0); search != INVALID_HANDLE_VALUE)
            {
                ::FindClose(search);
                file.replace(slash + 1, std::wstring::npos, found.cFileName);
            }
        }
        return file;
    }

    // std::string is the ANSI text Windows gives; std::wstring and std::filesystem::path are Unicode
    template<typename T>
    T ModuleFile(HMODULE module)
    {
        if constexpr (std::same_as<T, std::string>)
            return OnDiskName(ReadText<char>([module](char* buffer, DWORD size) { return ::GetModuleFileNameA(module, buffer, size); }));
        else
            return T(OnDiskName(ReadText<wchar_t>([module](wchar_t* buffer, DWORD size) { return ::GetModuleFileNameW(module, buffer, size); })));
    }

    template<typename T>
    T CurrentDirectory()
    {
        if constexpr (std::is_same_v<T, std::string>)
            return ReadText<char>([](char* buffer, DWORD size) { return ::GetCurrentDirectoryA(size, buffer); });
        else
            return T(ReadText<wchar_t>([](wchar_t* buffer, DWORD size) { return ::GetCurrentDirectoryW(size, buffer); }));
    }

    // A path's folder, and a string's folder with its trailing separator
    template<typename T>
    T FolderOf(const T& file)
    {
        if constexpr (std::same_as<T, std::filesystem::path>)
            return file.parent_path();
        else
        {
            const auto end = file.find_last_of(Separators<typename T::value_type>);
            return end == T::npos ? T() : file.substr(0, end + 1);
        }
    }

    template<typename T>
    T NameOf(const T& file)
    {
        if constexpr (std::same_as<T, std::filesystem::path>)
            return file.filename();
        else
        {
            const auto end = file.find_last_of(Separators<typename T::value_type>);
            return end == T::npos ? file : file.substr(end + 1);
        }
    }

    // The module this code is linked into: every plugin has its own copy of this function
    inline HMODULE ThisModule()
    {
        HMODULE module = nullptr;
        ::GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&ThisModule), &module);
        return module;
    }
}

template<class T = std::filesystem::path>
T GetModulePath(HMODULE hModule)
{
    return module_path_detail::ModuleFile<T>(hModule);
}

template<class T = std::filesystem::path>
T GetThisModulePath()
{
    return module_path_detail::FolderOf(module_path_detail::ModuleFile<T>(module_path_detail::ThisModule()));
}

template<class T = std::filesystem::path>
T GetThisModuleName()
{
    return module_path_detail::NameOf(module_path_detail::ModuleFile<T>(module_path_detail::ThisModule()));
}

template<class T = std::filesystem::path>
T GetExeModulePath()
{
    return module_path_detail::FolderOf(module_path_detail::ModuleFile<T>(nullptr));
}

template<class T = std::filesystem::path>
T GetExeModuleName()
{
    return module_path_detail::NameOf(module_path_detail::ModuleFile<T>(nullptr));
}

template<class T = std::filesystem::path>
T GetCurrentDirectoryW()
{
    return module_path_detail::CurrentDirectory<T>();
}

template <typename T>
inline std::wstring int_to_hex(T val, size_t width = sizeof(T) * 2)
{
    std::wstringstream ss;
    ss << std::uppercase << std::setfill(L'0') << std::setw(width) << std::hex << (val | 0);
    return ss.str();
}

template <typename T>
inline std::string int_to_hex_str(T val, size_t width = sizeof(T) * 2)
{
    std::stringstream ss;
    ss << std::uppercase << std::setfill('0') << std::setw(width) << std::hex << (val | 0);
    return ss.str();
}

template <typename T>
bool fileExists(T fileName)
{
    std::ifstream infile(fileName);
    return infile.good();
}

inline std::filesystem::path GetKnownFolderPath(REFKNOWNFOLDERID rfid, DWORD dwFlags, HANDLE hToken)
{
    std::filesystem::path r;
    WCHAR* szSystemPath = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(rfid, dwFlags, hToken, &szSystemPath)))
    {
        r = szSystemPath;
    }
    CoTaskMemFree(szSystemPath);
    return r;
};

template<typename... Ts>
FARPROC FindProcAddress(HMODULE hModule, Ts... procNames)
{
    FARPROC result = nullptr;
    ((result = ::GetProcAddress(hModule, procNames)) || ...);
    return result;
}

class RegistryWrapper
{
private:
    static std::string filter;
    static CIniReader RegistryReader;
    static std::map<std::string, std::string> DefaultStrings;
    static std::set<std::string> PathStrings;

    // Thread-local state so concurrent registry calls on different threads don't corrupt each other
    static thread_local std::string section;

public:
    static inline DWORD OverrideTypeREG_NONE = REG_NONE;

    // Registry values whose key contains the search text are read from and written to the ini instead; its folder is made
    RegistryWrapper(std::string_view searchString, const std::filesystem::path& iniFile)
    {
        filter.assign(searchString);
        RegistryReader.SetIniPath(iniFile);
        std::error_code ignored;
        if (const auto folder = iniFile.parent_path(); !folder.empty())
            std::filesystem::create_directories(folder, ignored);
    }

    static void AddDefault(std::string_view key, std::string_view value)
    {
        DefaultStrings.emplace(key, value);
    }

    template<typename... Args>
    static void AddPathWriter(Args... args)
    {
        PathStrings = { std::string(args)... };  // explicit std::string for safety with string_view
        for (const auto& key : PathStrings)
        {
            AddDefault(key, GetExeModulePath<std::string>());
        }
    }

    static void AddPathWriterWithPath(std::string_view key, std::string_view merge)
    {
        PathStrings.emplace(key);
        AddDefault(key, GetExeModulePath<std::string>() + std::string(merge) + "\\");
    }

    static LSTATUS WINAPI RegCloseKey(HKEY hKey)
    {
        if (hKey == NULL)
            return ERROR_SUCCESS;
        return ::RegCloseKey(hKey);
    }

    static LSTATUS WINAPI RegCreateKeyA(HKEY hKey, LPCSTR lpSubKey, PHKEY phkResult)
    {
        if (hKey == NULL)
        {
            *phkResult = NULL;
            return ERROR_SUCCESS;
        }
        if (strstr(lpSubKey, filter.c_str()) != NULL)
        {
            *phkResult = NULL;
            section = lpSubKey;
            auto pos = section.find_last_of('\\');
            section = (pos == std::string::npos) ? section : section.substr(pos + 1);
            return ERROR_SUCCESS;
        }
        return ::RegCreateKeyA(hKey, lpSubKey, phkResult);
    }

    static LSTATUS WINAPI RegOpenKeyA(HKEY hKey, LPCSTR lpSubKey, PHKEY phkResult)
    {
        if (strstr(lpSubKey, filter.c_str()) != NULL)
        {
            *phkResult = NULL;
            section = lpSubKey;
            auto pos = section.find_last_of('\\');
            section = (pos == std::string::npos) ? section : section.substr(pos + 1);
            return ERROR_SUCCESS;
        }
        return ::RegOpenKeyA(hKey, lpSubKey, phkResult);
    }

    static LSTATUS WINAPI RegOpenKeyExA(HKEY hKey, LPCSTR lpSubKey, DWORD ulOptions, REGSAM samDesired, PHKEY phkResult)
    {
        if (strstr(lpSubKey, filter.c_str()) != NULL)
        {
            *phkResult = NULL;
            section = lpSubKey;
            auto pos = section.find_last_of('\\');
            section = (pos == std::string::npos) ? section : section.substr(pos + 1);
            return ERROR_SUCCESS;
        }
        return ::RegOpenKeyExA(hKey, lpSubKey, ulOptions, samDesired, phkResult);
    }

    static LSTATUS WINAPI RegCreateKeyExA(HKEY hKey, LPCSTR lpSubKey, DWORD Reserved, LPSTR lpClass,
                                          DWORD dwOptions, REGSAM samDesired,
                                          CONST LPSECURITY_ATTRIBUTES lpSecurityAttributes,
                                          PHKEY phkResult, LPDWORD lpdwDisposition)
    {
        if (strstr(lpSubKey, filter.c_str()) != NULL)
        {
            *phkResult = NULL;
            section = lpSubKey;
            auto pos = section.find_last_of('\\');
            section = (pos == std::string::npos) ? section : section.substr(pos + 1);
            if (lpdwDisposition) *lpdwDisposition = REG_OPENED_EXISTING_KEY;  // reasonable default
            return ERROR_SUCCESS;
        }
        return ::RegCreateKeyExA(hKey, lpSubKey, Reserved, lpClass, dwOptions, samDesired,
                                 lpSecurityAttributes, phkResult, lpdwDisposition);
    }

    static LSTATUS WINAPI RegQueryValueExA(HKEY hKey, LPCSTR lpValueName, LPDWORD lpReserved,
                                           LPDWORD lpType, LPBYTE lpData, LPDWORD lpcbData)
    {
        if (hKey != NULL)
            return ::RegQueryValueExA(hKey, lpValueName, lpReserved, lpType, lpData, lpcbData);

        // === INTERCEPTED KEY ===
        std::string ValueName = lpValueName ? lpValueName : "@";

        // Determine type hint (what the caller expects)
        DWORD regType = REG_SZ;
        if (lpType != nullptr)
            regType = *lpType;

        if (OverrideTypeREG_NONE)
            regType = OverrideTypeREG_NONE;

        // Fetch value from INI (uses DefaultStrings if key not present)
        auto it = DefaultStrings.find(ValueName);
        std::string defaultValue = (it != DefaultStrings.end()) ? it->second : std::string{};
        std::string readValue = RegistryReader.ReadString(section, ValueName, defaultValue);

        // Placeholder logic (original behavior): if value is still at default, write a marker
        // (skipped for PathStrings keys)
        bool isDefaultOrEmpty = readValue.empty() || readValue == defaultValue;
        bool shouldWritePlaceholder = isDefaultOrEmpty && (PathStrings.find(ValueName) == PathStrings.end());

        switch (regType)
        {
            case REG_BINARY:
            {
                std::vector<BYTE> bytes;
                if (!readValue.empty())
                {
                    std::istringstream input(readValue);
                    std::string token;
                    while (std::getline(input, token, ','))
                    {
                        if (!token.empty())
                        {
                            try
                            {
                                auto val = std::stoul(token, nullptr, 16);
                                bytes.push_back(static_cast<BYTE>(val & 0xFF));
                            } catch (...) {}
                        }
                    }
                }

                DWORD required = static_cast<DWORD>(bytes.size());
                if (lpType) *lpType = REG_BINARY;

                if (lpData == nullptr)
                {
                    if (lpcbData) *lpcbData = required;
                    return ERROR_SUCCESS;
                }

                if (*lpcbData < required)
                {
                    *lpcbData = required;
                    return ERROR_MORE_DATA;
                }

                if (required > 0)
                    std::memcpy(lpData, bytes.data(), required);

                *lpcbData = required;

                if (shouldWritePlaceholder && !defaultValue.empty())
                    RegistryReader.WriteString(section, ValueName, defaultValue);

                return ERROR_SUCCESS;
            }

            case REG_DWORD:
            {
                DWORD value = 0;
                if (!readValue.empty())
                {
                    try { value = static_cast<DWORD>(std::stoul(readValue)); } catch (...) { value = 0; }
                }
                else if (!defaultValue.empty())
                {
                    try { value = static_cast<DWORD>(std::stoul(defaultValue)); } catch (...) { value = 0; }
                }

                // Original special case for UINT_MAX
                if (value == UINT_MAX)
                {
                    value = 0;
                    RegistryReader.WriteString(section, ValueName,
                        defaultValue.empty() ? "INSERTDWORDHERE" : defaultValue);
                }

                if (lpType) *lpType = REG_DWORD;

                constexpr DWORD required = sizeof(DWORD);

                if (lpData == nullptr)
                {
                    if (lpcbData) *lpcbData = required;
                    return ERROR_SUCCESS;
                }

                if (*lpcbData < required)
                {
                    *lpcbData = required;
                    return ERROR_MORE_DATA;
                }

                *reinterpret_cast<DWORD*>(lpData) = value;
                *lpcbData = required;

                if (shouldWritePlaceholder)
                    RegistryReader.WriteString(section, ValueName,
                        defaultValue.empty() ? "INSERTDWORDHERE" : defaultValue);

                return ERROR_SUCCESS;
            }

            case REG_MULTI_SZ:
            {
                // Convert comma-separated INI value back to proper double-null-terminated multi-sz
                std::vector<std::string> parts;
                if (!readValue.empty())
                {
                    std::istringstream iss(readValue);
                    std::string part;
                    while (std::getline(iss, part, ','))
                        parts.push_back(std::move(part));
                }

                DWORD required = 0;
                for (const auto& p : parts)
                    required += static_cast<DWORD>(p.length() + 1);
                required += 1; // final null terminator

                if (lpType) *lpType = REG_MULTI_SZ;

                if (lpData == nullptr)
                {
                    if (lpcbData) *lpcbData = required;
                    return ERROR_SUCCESS;
                }

                if (*lpcbData < required)
                {
                    *lpcbData = required;
                    return ERROR_MORE_DATA;
                }

                BYTE* dst = lpData;
                for (const auto& p : parts)
                {
                    if (!p.empty())
                        std::memcpy(dst, p.data(), p.length());
                    dst += p.length();
                    *dst++ = '\0';
                }
                *dst = '\0'; // final terminator

                *lpcbData = required;

                if (shouldWritePlaceholder && !defaultValue.empty())
                    RegistryReader.WriteString(section, ValueName, defaultValue);

                return ERROR_SUCCESS;
            }

            case REG_NONE:
            {
                if (lpData != nullptr)
                {
                    // Special original behavior: read boolean from "MAIN" section
                    bool val = RegistryReader.ReadBoolean("MAIN", ValueName, false);
                    *reinterpret_cast<bool*>(lpData) = val;
                    if (lpcbData) *lpcbData = sizeof(bool);
                    if (lpType) *lpType = REG_NONE;
                    return ERROR_SUCCESS;
                }

                // Size-only query (original behavior)
                auto s = DefaultStrings.find(ValueName);
                if (s != DefaultStrings.end())
                {
                    if (lpcbData) *lpcbData = static_cast<DWORD>(s->second.size()); // original did NOT add +1
                    if (lpType) *lpType = 1; // REG_SZ
                    return ERROR_SUCCESS;
                }
                return ERROR_FILE_NOT_FOUND;
            }

            case REG_SZ:
            case REG_EXPAND_SZ:
            default:  // treat unknown types as REG_SZ (safest)
            {
                if (lpType) *lpType = (regType == REG_EXPAND_SZ) ? REG_EXPAND_SZ : REG_SZ;

                DWORD required = static_cast<DWORD>(readValue.length() + 1); // + null terminator

                if (lpData == nullptr)
                {
                    if (lpcbData) *lpcbData = required;
                    return ERROR_SUCCESS;
                }

                if (*lpcbData < required)
                {
                    *lpcbData = required;
                    return ERROR_MORE_DATA;
                }

                if (!readValue.empty())
                    std::memcpy(lpData, readValue.data(), readValue.length());
                lpData[readValue.length()] = '\0';

                *lpcbData = required;

                if (shouldWritePlaceholder)
                    RegistryReader.WriteString(section, ValueName,
                        defaultValue.empty() ? "INSERTSTRINGDATAHERE" : defaultValue);

                return ERROR_SUCCESS;
            }
        }
    }

    static LSTATUS WINAPI RegSetValueExA(HKEY hKey, LPCSTR lpValueName, DWORD Reserved,
                                         DWORD dwType, const BYTE* lpData, DWORD cbData)
    {
        if (hKey != NULL)
            return ::RegSetValueExA(hKey, lpValueName, Reserved, dwType, lpData, cbData);

        if (lpValueName == nullptr)
            return ERROR_INVALID_PARAMETER;

        std::string ValueName = lpValueName;

        if (OverrideTypeREG_NONE)
            dwType = OverrideTypeREG_NONE;

        switch (dwType)
        {
            case REG_BINARY:
            {
                std::string str;
                if (cbData > 0 && lpData != nullptr)
                {
                    for (DWORD i = 0; i < cbData; ++i)
                    {
                        str += std::format("{:02x}", lpData[i]);
                        if (i != cbData - 1)
                            str += ',';
                    }
                }
                RegistryReader.WriteString(section, ValueName, str);
                break;
            }

            case REG_DWORD:
            {
                DWORD val = (cbData >= sizeof(DWORD) && lpData != nullptr)
                    ? *reinterpret_cast<const DWORD*>(lpData)
                    : 0;
                RegistryReader.WriteInteger(section, ValueName, val);
                break;
            }

            case REG_MULTI_SZ:
            {
                std::string str;
                if (lpData != nullptr && cbData > 2)  // at least one empty string + double null
                {
                    const char* p = reinterpret_cast<const char*>(lpData);
                    const char* end = p + cbData;
                    while (p < end && *p != '\0')
                    {
                        if (!str.empty())
                            str += ',';
                        str.append(p);
                        p += std::strlen(p) + 1;
                    }
                }
                RegistryReader.WriteString(section, ValueName, str);
                break;
            }

            case REG_NONE:
            {
                // Original special behavior
                RegistryReader.WriteBoolean("MAIN", ValueName, true);
                break;
            }

            case REG_SZ:
            case REG_EXPAND_SZ:
            default:
            {
                std::string val;
                if (lpData != nullptr && cbData > 0)
                {
                    val.assign(reinterpret_cast<const char*>(lpData), cbData);
                    // Remove trailing null if present (registry usually includes it)
                    if (!val.empty() && val.back() == '\0')
                        val.pop_back();
                }
                RegistryReader.WriteString(section, ValueName, val);
                break;
            }
        }
        return ERROR_SUCCESS;
    }

    static LSTATUS WINAPI RegQueryValueA(HKEY hKey, LPCSTR lpSubKey, LPSTR lpData, PLONG lpcbData)
    {
        if (hKey != NULL)
        {
            return ::RegQueryValueA(hKey, lpSubKey, lpData, lpcbData);
        }

        DWORD dwType = REG_SZ;
        DWORD cbData = (lpcbData != nullptr) ? static_cast<DWORD>(*lpcbData) : 0;

        LSTATUS status = RegQueryValueExA(
            NULL,           // our magic intercepted key
            NULL,           // lpValueName = NULL becomes "@" inside RegQueryValueExA
            nullptr,        // lpReserved
            &dwType,        // we force REG_SZ (what RegQueryValueA expects)
            reinterpret_cast<LPBYTE>(lpData),
            &cbData
        );

        // Convert back to the PLONG size that the caller expects
        if (lpcbData != nullptr)
            *lpcbData = static_cast<LONG>(cbData);

        return status;
    }

    // Unimplemented stubs
    static LSTATUS WINAPI RegDeleteKeyA(HKEY hKey, LPCSTR lpSubKey)
    {
        if (hKey == NULL) return ERROR_SUCCESS;
        return ::RegDeleteKeyA(hKey, lpSubKey);
    }

    static LSTATUS WINAPI RegEnumKeyA(HKEY hKey, DWORD dwIndex, LPSTR lpName, DWORD cchName)
    {
        if (hKey == NULL) return ERROR_SUCCESS;
        return ::RegEnumKeyA(hKey, dwIndex, lpName, cchName);
    }
};

class RegistryFallback
{
private:
    static std::string s_MainPath;
    static std::string s_FallbackPath;
    static std::map<std::string, std::string> s_Defaults;

public:
    static void Init(std::string_view mainPath, std::string_view fallbackPath = {})
    {
        s_MainPath = mainPath;
        s_FallbackPath = fallbackPath;
        s_Defaults.clear();
    }

    static void AddDefault(std::string_view key, std::string_view value)
    {
        if (!key.empty())
            s_Defaults.emplace(key, value);
    }

    static void EnsureDefaults()
    {
        if (s_MainPath.empty())
            return;

        std::vector<std::string> paths = { s_MainPath };
        if (!s_FallbackPath.empty())
            paths.push_back(s_FallbackPath);

        for (const auto& path : paths)
        {
            HKEY hKey = nullptr;
            DWORD dwDisposition = 0;

            LSTATUS status = ::RegCreateKeyExA(
                HKEY_CURRENT_USER,
                path.c_str(),
                0, nullptr,
                REG_OPTION_NON_VOLATILE,
                KEY_READ | KEY_WRITE,
                nullptr,
                &hKey,
                &dwDisposition);

            if (status != ERROR_SUCCESS)
                continue;

            for (const auto& [key, valueStr] : s_Defaults)
            {
                char* end = nullptr;
                DWORD dwordVal = strtoul(valueStr.c_str(), &end, 10);
                if (end && *end == '\0')
                    SetDwordIfMissing(hKey, key.c_str(), dwordVal);
                else
                    SetStringIfMissing(hKey, key.c_str(), valueStr);
            }

            ::RegCloseKey(hKey);
        }
    }

    static LSTATUS WINAPI RegCreateKeyA(HKEY hKey, LPCSTR lpSubKey, PHKEY phkResult)
    {
        if (hKey == HKEY_LOCAL_MACHINE)
            hKey = HKEY_CURRENT_USER;

        return ::RegCreateKeyA(hKey, lpSubKey, phkResult);
    }

    static LSTATUS WINAPI RegQueryValueA(HKEY hKey, LPCSTR lpSubKey, LPSTR lpData, PLONG lpcbData)
    {
        if (hKey == HKEY_LOCAL_MACHINE)
            hKey = HKEY_CURRENT_USER;

        return ::RegQueryValueA(hKey, lpSubKey, lpData, lpcbData);
    }

    static LSTATUS WINAPI RegDeleteKeyA(HKEY hKey, LPCSTR lpSubKey)
    {
        if (hKey == HKEY_LOCAL_MACHINE)
            hKey = HKEY_CURRENT_USER;

        return ::RegDeleteKeyA(hKey, lpSubKey);
    }

    static LSTATUS WINAPI RegEnumKeyA(HKEY hKey, DWORD dwIndex, LPSTR lpName, DWORD cchName)
    {
        if (hKey == HKEY_LOCAL_MACHINE)
            hKey = HKEY_CURRENT_USER;

        return ::RegEnumKeyA(hKey, dwIndex, lpName, cchName);
    }

    static LSTATUS WINAPI RegCreateKeyExA(HKEY hKey, LPCSTR lpSubKey, DWORD Reserved,
                                               LPSTR lpClass, DWORD dwOptions, REGSAM samDesired,
                                               CONST LPSECURITY_ATTRIBUTES lpSecurityAttributes,
                                               PHKEY phkResult, LPDWORD lpdwDisposition)
    {
        if (hKey == HKEY_LOCAL_MACHINE)
            hKey = HKEY_CURRENT_USER;

        return ::RegCreateKeyExA(hKey, lpSubKey, Reserved, lpClass, dwOptions, samDesired,
                                 lpSecurityAttributes, phkResult, lpdwDisposition);
    }

    static LSTATUS WINAPI RegOpenKeyExA(HKEY hKey, LPCSTR lpSubKey, DWORD ulOptions,
                                             REGSAM samDesired, PHKEY phkResult)
    {
        if (hKey == HKEY_LOCAL_MACHINE)
            hKey = HKEY_CURRENT_USER;

        return ::RegOpenKeyExA(hKey, lpSubKey, ulOptions, samDesired, phkResult);
    }

    static LSTATUS WINAPI RegOpenKeyA(HKEY hKey, LPCSTR lpSubKey, PHKEY phkResult)
    {
        if (hKey == HKEY_LOCAL_MACHINE)
            hKey = HKEY_CURRENT_USER;

        return ::RegOpenKeyA(hKey, lpSubKey, phkResult);
    }

    static LSTATUS WINAPI RegSetValueExA(HKEY hKey, LPCSTR lpValueName, DWORD Reserved,
                                              DWORD dwType, const BYTE* lpData, DWORD cbData)
    {
        return ::RegSetValueExA(hKey, lpValueName, Reserved, dwType, lpData, cbData);
    }

    static LSTATUS WINAPI RegQueryValueExA(HKEY hKey, LPCSTR lpValueName, LPDWORD lpReserved,
                                                LPDWORD lpType, LPBYTE lpData, LPDWORD lpcbData)
    {
        return ::RegQueryValueExA(hKey, lpValueName, lpReserved, lpType, lpData, lpcbData);
    }

    static LSTATUS WINAPI RegCloseKey(HKEY hKey)
    {
        return ::RegCloseKey(hKey);
    }

private:
    static void SetDwordIfMissing(HKEY hKey, const char* valueName, DWORD defaultValue)
    {
        DWORD type = 0, data = 0, cb = sizeof(DWORD);
        LSTATUS query = RegQueryValueExA(hKey, valueName, nullptr, &type, (LPBYTE)&data, &cb);

        if (query != ERROR_SUCCESS || type != REG_DWORD || cb != sizeof(DWORD))
        {
            LSTATUS set = RegSetValueExA(hKey, valueName, 0, REG_DWORD,
                                              reinterpret_cast<const BYTE*>(&defaultValue), sizeof(DWORD));
        }
    }

    static void SetStringIfMissing(HKEY hKey, const char* valueName, std::string_view defaultValue)
    {
        const char* lpValue = (valueName && strcmp(valueName, "@") == 0) ? nullptr : valueName;

        DWORD type = 0, cb = 0;
        LSTATUS query = RegQueryValueExA(hKey, lpValue, nullptr, &type, nullptr, &cb);

        if (query != ERROR_SUCCESS || type != REG_SZ)
        {
            std::string val(defaultValue);
            if (val.empty()) val = " ";

            LSTATUS set = RegSetValueExA(hKey, lpValue, 0, REG_SZ,
                                              reinterpret_cast<const BYTE*>(val.c_str()),
                                              static_cast<DWORD>(val.length() + 1));
        }
    }
};

namespace AffinityChanges
{
    static inline DWORD_PTR gameThreadAffinity = 0;
    static inline bool Init()
    {
        DWORD_PTR processAffinity, systemAffinity;
        if (!GetProcessAffinityMask(GetCurrentProcess(), &processAffinity, &systemAffinity))
        {
            return false;
        }

        DWORD_PTR otherCoresAff = (processAffinity - 1) & processAffinity;
        if (otherCoresAff == 0) // Only one core is available for the game
        {
            return false;
        }
        gameThreadAffinity = processAffinity & ~otherCoresAff;

        SetThreadAffinityMask(GetCurrentThread(), gameThreadAffinity);

        return true;
    }

    static inline HANDLE WINAPI CreateThread_GameThread(LPSECURITY_ATTRIBUTES lpThreadAttributes, SIZE_T dwStackSize, LPTHREAD_START_ROUTINE lpStartAddress,
        PVOID lpParameter, DWORD dwCreationFlags, LPDWORD lpThreadId)
    {
        HANDLE hThread = CreateThread(lpThreadAttributes, dwStackSize, lpStartAddress, lpParameter, dwCreationFlags | CREATE_SUSPENDED, lpThreadId);
        if (hThread != nullptr)
        {
            SetThreadAffinityMask(hThread, gameThreadAffinity);
            if ((dwCreationFlags & CREATE_SUSPENDED) == 0) // Resume only if the game didn't pass CREATE_SUSPENDED
            {
                ResumeThread(hThread);
            }
        }
        return hThread;
    }
}

template <typename T, typename PtrSize = uintptr_t>
std::optional<T> PtrWalkthrough(auto addr, std::convertible_to<ptrdiff_t> auto&& ...offsets)
{
    auto list = std::vector<ptrdiff_t>{ offsets... };
    auto last = list.back(); list.pop_back();
    auto a = injector::ReadMemory<PtrSize>(addr, true);
    if (a)
    {
        for (auto v : list)
        {
            auto ptr = injector::ReadMemory<PtrSize>(a + v, true);
            if (ptr)
                a = ptr;
            else
            {
                a = 0;
                break;
            }
        }

        if (a)
            return injector::ReadMemory<T>(a + last, true);
    }
    return std::nullopt;
};

class WFP
{
public:
    // Where a handler was added (WFP_HERE), for the failure log
    struct Origin
    {
        const char* file = nullptr;
        unsigned line = 0;
    };

    // WFP::onInitEvent() += WFP_HERE | []() { ... };  the log then says which line a failing handler is on
    struct Here { Origin origin; };
    template<typename F>
    struct Located { Origin origin; F handler; };

    // <plugin><extension> next to the plugin
    static inline bool LogPath(char (&path)[MAX_PATH], const char* extension) noexcept
    {
        HMODULE self = nullptr;
        path[0] = '\0';
        if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCSTR>(&LogPath), &self) ||
            !GetModuleFileNameA(self, path, MAX_PATH))
            return false;
        char* dot = strrchr(path, '.');
        if (!dot || size_t(dot - path) + strlen(extension) + 1 > MAX_PATH)
            return false;
        strcpy_s(dot, MAX_PATH - size_t(dot - path), extension);
        return true;
    }

    // A line in <plugin>.errors.log next to the plugin, a file that exists only when something failed. It does not
    // allocate: it is also used from exception handlers
    static inline void AppendLog(const char* line, const char* extension = ".errors.log") noexcept
    {
        char path[MAX_PATH];
        if (!LogPath(path, extension))
            return;
        auto h = CreateFileA(path, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h == INVALID_HANDLE_VALUE)
            return;
        DWORD written = 0;
        WriteFile(h, line, static_cast<DWORD>(strlen(line)), &written, nullptr);
        CloseHandle(h);
    }

    static inline void RemoveLog(const char* extension) noexcept
    {
        char path[MAX_PATH];
        if (LogPath(path, extension))
            DeleteFileA(path);
    }

    // "gta_sa.exe+0x1234": the module an address is in, and where in it
    static inline void DescribeAddress(const void* address, char* out, size_t size) noexcept
    {
        HMODULE module = nullptr;
        char path[MAX_PATH]{};
        if (address && GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, static_cast<LPCSTR>(address), &module) &&
            GetModuleFileNameA(module, path, MAX_PATH))
        {
            const char* name = strrchr(path, '\\');
            snprintf(out, size, "%s+0x%X", name ? name + 1 : path, unsigned(reinterpret_cast<uintptr_t>(address) - reinterpret_cast<uintptr_t>(module)));
        }
        else
            snprintf(out, size, "0x%p", address);
    }

    static inline void ReportFailure(const Origin& origin, const char* what) noexcept
    {
        // The file's name only: the compiler records the whole path, with the folders of whoever built the plugin
        const char* file = origin.file ? origin.file : "(unnamed handler)";
        for (const char* p = file; *p; ++p)
            if (*p == '\\' || *p == '/')
                file = p + 1;

        char line[512];
        snprintf(line, sizeof(line), "%s:%u  %s\r\n", file, origin.line, what ? what : "");
        AppendLog(line);
    }

    // A hardware fault inside a handler (a null pointer, a write to code that is not there): only that handler stops
    struct Fault
    {
        DWORD code = 0;
        const void* address = nullptr;
        ULONG_PTR access = 0;
        ULONG_PTR target = 0;
    };

    static inline bool IsHardwareFault(DWORD code) noexcept
    {
        switch (code)
        {
        case EXCEPTION_ACCESS_VIOLATION:
        case EXCEPTION_IN_PAGE_ERROR:
        case EXCEPTION_ILLEGAL_INSTRUCTION:
        case EXCEPTION_PRIV_INSTRUCTION:
        case EXCEPTION_INT_DIVIDE_BY_ZERO:
        case EXCEPTION_DATATYPE_MISALIGNMENT:
        case EXCEPTION_ARRAY_BOUNDS_EXCEEDED:
            return true;
        default:
            return false;
        }
    }

    static inline void DescribeFault(const Fault& fault, char* out, size_t size) noexcept
    {
        char where[MAX_PATH + 32];
        DescribeAddress(fault.address, where, sizeof(where));
        if (fault.code == EXCEPTION_ACCESS_VIOLATION)
            snprintf(out, size, "access violation (%s 0x%p) at %s", fault.access == 1 ? "write to" : fault.access == 8 ? "execute" : "read of", reinterpret_cast<void*>(fault.target), where);
        else
            snprintf(out, size, "hardware exception 0x%08X at %s", unsigned(fault.code), where);
    }

    static inline int FilterFault(EXCEPTION_POINTERS* info, Fault& fault) noexcept
    {
        const auto record = info->ExceptionRecord;
        if (!IsHardwareFault(record->ExceptionCode))
            return EXCEPTION_CONTINUE_SEARCH;
        fault.code = record->ExceptionCode;
        fault.address = record->ExceptionAddress;
        if (record->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && record->NumberParameters >= 2)
        {
            fault.access = record->ExceptionInformation[0];
            fault.target = record->ExceptionInformation[1];
        }
        return EXCEPTION_EXECUTE_HANDLER;
    }

    // Nothing in here needs unwinding, which is what __try asks for
    static inline bool RunSeh(void (*thunk)(void*), void* context, Fault& fault) noexcept
    {
        __try
        {
            thunk(context);
            return true;
        }
        __except (FilterFault(GetExceptionInformation(), fault))
        {
            return false;
        }
    }

    template<typename F>
    static void Invoke(void* function)
    {
        (*static_cast<F*>(function))();
    }

    // Runs a piece of start-up work so that what fails (an exception, or a fault because an address or a pattern is not
    // what the game's code has, usually after another mod changed it) stops only that piece: the game still starts and
    // the rest of the fix still works. What failed is added to <plugin>.errors.log
    template<typename F>
    static void Guard(const Origin& origin, F&& function) noexcept
    {
        auto call = [&]()
        {
            try
            {
                function();
            }
            catch (const std::exception& e)
            {
                ReportFailure(origin, e.what());
            }
            catch (...)
            {
                ReportFailure(origin, "unknown exception");
            }
        };
        Fault fault;
        if (!RunSeh(&Invoke<decltype(call)>, &call, fault))
        {
            char what[MAX_PATH + 160];
            DescribeFault(fault, what, sizeof(what));
            ReportFailure(origin, what);
        }
    }

    // While the game starts, hardware faults and C++ exceptions are written down as they are raised (also the ones
    // that are handled) in <plugin>.startup.log: when the game closes by itself before there is a window, that is the
    // only trace. Stopped at the game's first frame, which also deletes the file, so that it stays only when the start
    // did not finish and nothing is watched while the game runs
    static inline PVOID startupWatcher = nullptr;
    static inline std::atomic<int> startupWatched{ 0 };

    static inline LONG CALLBACK WatchFault(EXCEPTION_POINTERS* info) noexcept
    {
        const auto record = info->ExceptionRecord;
        const bool cpp = record->ExceptionCode == 0xE06D7363;
        if ((cpp || IsHardwareFault(record->ExceptionCode)) && startupWatched.fetch_add(1) < 16)
        {
            Fault fault;
            fault.code = record->ExceptionCode;
            fault.address = record->ExceptionAddress;
            if (record->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && record->NumberParameters >= 2)
            {
                fault.access = record->ExceptionInformation[0];
                fault.target = record->ExceptionInformation[1];
            }
            char what[MAX_PATH + 160];
            if (cpp)
                DescribeAddress(record->ExceptionAddress, what, sizeof(what));
            else
                DescribeFault(fault, what, sizeof(what));
            char line[MAX_PATH + 256];
            snprintf(line, sizeof(line), "start-up: %s%s\r\n", cpp ? "C++ exception thrown at " : "", what);
            AppendLog(line, ".startup.log");
        }
        return EXCEPTION_CONTINUE_SEARCH;
    }

    static inline void WatchStartup() noexcept
    {
        if (!startupWatcher)
        {
            RemoveLog(".startup.log");
            startupWatcher = AddVectoredExceptionHandler(1, WatchFault);
        }
    }

    static inline void StopWatchingStartup() noexcept
    {
        if (startupWatcher)
        {
            RemoveVectoredExceptionHandler(startupWatcher);
            startupWatcher = nullptr;
            RemoveLog(".startup.log");
        }
    }

    template<typename... Args>
    class Event : public std::function<void(Args...)>
    {
    public:
        using std::function<void(Args...)>::function;

    private:
        std::vector<std::function<void(Args...)>> handlers;

    public:
        std::vector<Origin> origins;

        void operator+=(std::function<void(Args...)>&& handler)
        {
            handlers.push_back(handler);
            origins.emplace_back();
        }

        template<typename F>
        void operator+=(Located<F>&& located)
        {
            handlers.push_back(std::move(located.handler));
            origins.push_back(located.origin);
        }

        // A handler that fails (an address or pattern that the game's code has not, usually because another mod changed
        // that code) stops only its own feature: the others still run and the game still starts. What failed is added
        // to <plugin>.errors.log next to the plugin, a file that exists only when something failed
        void executeAll(Args... args) const
        {
            for (size_t i = 0; i < handlers.size(); ++i)
            {
                const auto& handler = handlers[i];
                Guard(i < origins.size() ? origins[i] : Origin{}, [&]() { handler(args...); });
            }
        }

        std::reference_wrapper<std::vector<std::future<void>>> executeAllAsync(Args... args) const
        {
            // Never destroyed: a game that exits before a task is done has its thread ended by ExitProcess, and the
            // future's destructor would wait for it forever when the module unloads
            static auto& pendingFutures = *new std::vector<std::future<void>>;
            if (!handlers.empty())
            {
                for (auto& handler : handlers)
                {
                    pendingFutures.push_back(std::async(std::launch::async, handler, args...));
                }
            }
            return std::ref(pendingFutures);
        }
    };

public:
    __declspec(noinline) static Event<>& onInitEvent();
    __declspec(noinline) static Event<>& onInitEventAsync();
    __declspec(noinline) static Event<>& onShutdownEvent();
    __declspec(noinline) static Event<>& onGameInitEvent();
    __declspec(noinline) static Event<>& onGameProcessEvent();
    __declspec(noinline) static Event<>& onMenuDrawingEvent();
    __declspec(noinline) static Event<>& onMenuEnterEvent();
    __declspec(noinline) static Event<>& onMenuExitEvent();
    __declspec(noinline) static Event<bool>& onActivateApp();
    __declspec(noinline) static Event<>& onBeforeReset();
    __declspec(noinline) static Event<>& onEndScene();
    __declspec(noinline) static Event<>& onReadGameConfig();
};

template<typename F>
WFP::Located<std::decay_t<F>> operator|(WFP::Here here, F&& handler)
{
    return { here.origin, std::forward<F>(handler) };
}

#define WFP_HERE (WFP::Here{ { std::source_location::current().file_name(), std::source_location::current().line() } })

namespace injector
{
    inline bool UnprotectMemory(memory_pointer_tr addr, size_t size)
    {
        DWORD out_oldprotect = 0;
        return VirtualProtect(addr.get(), size, PAGE_EXECUTE_READWRITE, &out_oldprotect) != 0;
    }

    #ifdef _WIN64
    inline injector::memory_pointer_raw MakeCALLTrampoline(injector::memory_pointer_tr at, injector::memory_pointer_raw dest, bool vp = true)
    {
        auto trampoline = Trampoline::MakeTrampoline((void*)at.as_int());
        return MakeCALL(at, trampoline->Jump(dest));
    }
    #endif
};
