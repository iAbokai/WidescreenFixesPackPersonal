module;

#include <stdafx.h>
#include <tlhelp32.h>
#include <cwctype>

export module Coop;

// New 2 Player Deluxe (N2PD.asi) draws the game once for each player's screen: it gives the game each screen's size, one
// after the other, and what the fix makes from the screen's size follows it (CDraw::SyncAspectRatio). TrueMenu replaces
// the game's menus altogether: while it is loaded the fix leaves the menu code alone
export namespace Coop
{
    // TrueMenu (or another plugin that replaces the game's menus) is loaded: asked once, after the plugins have loaded.
    // The fix's own menu rows, the menu map, the transparent menu, the menu canvas, the menu frame rate limit and its
    // menu-only scaling patches are then not applied, and every screen fix of the game itself stays. New 2 Player Deluxe
    // keeps the game's menus: the fix works in them as it does alone
    bool MenuReplaced()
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
                found = name.find(L"truemenu") != std::wstring::npos;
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
