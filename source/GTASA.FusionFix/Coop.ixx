module;

#include <stdafx.h>

export module Coop;

// New 2 Player Deluxe (N2PD.asi) draws the game once for each player's screen and changes the menus. What of this fix
// assumes one whole picture or one menu canvas of its own keeps out of its way while it is loaded
export namespace Coop
{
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
