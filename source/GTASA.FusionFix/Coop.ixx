module;

#include <stdafx.h>
#include <tlhelp32.h>
#include <cwctype>

export module Coop;

// New 2 Player Deluxe (N2PD.asi) draws the game once for each player's screen and changes the menus; TrueMenu replaces
// them. What of this fix assumes one whole picture, or patches the game's menu code, keeps out of their way while one of
// them is loaded
export namespace Coop
{
    // A plugin that replaces the game's menus (TrueMenu, New 2 Player Deluxe) is loaded: asked once, after the plugins
    // have loaded. The fix then leaves the menu code alone (its own rows, the menu map, the transparent menu, the menu
    // canvas, the menu frame rate limit), and keeps every screen fix of the game itself
    bool MenuModLoaded()
    {
        static const bool loaded = []()
        {
            auto snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, GetCurrentProcessId());
            if (snapshot == INVALID_HANDLE_VALUE)
                return false;
            bool found = false;
            MODULEENTRY32W entry{ sizeof(entry) };
            for (bool more = Module32FirstW(snapshot, &entry); more && !found; more = Module32NextW(snapshot, &entry))
            {
                std::wstring name = entry.szModule;
                for (auto& c : name)
                    c = static_cast<wchar_t>(towlower(c));
                found = name.find(L"truemenu") != std::wstring::npos || name.find(L"n2pd") != std::wstring::npos;
            }
            CloseHandle(snapshot);
            return found;
        }();
        return loaded;
    }

    // N2PD.asi is loaded (asked once, after the plugins have loaded)
    bool N2PDLoaded()
    {
        static const bool loaded = GetModuleHandleW(L"N2PD.asi") != nullptr;
        return loaded;
    }

    // N2PD_IsSplitScreen(): the picture is made of two screens right now
    bool SplitScreen()
    {
        static const auto isSplit = []() -> int(__cdecl*)()
        {
            auto module = GetModuleHandleW(L"N2PD.asi");
            return module ? reinterpret_cast<int(__cdecl*)()>(GetProcAddress(module, "N2PD_IsSplitScreen")) : nullptr;
        }();
        return isSplit && isSplit() != 0;
    }
}
