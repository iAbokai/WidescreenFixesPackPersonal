module;

#include <stdafx.h>
#include "common.h"

export module Sprite;

import Draw;
import Camera;
import Skeleton;

// With GTASA.FusionFix.trace: the size the game gave and the one the fix puts, for the first sprites of near and of far
// things (the sun and the moon are far) at each screen size (at most six sizes, so a mod that alternates between two
// screens does not fill the trace)
static void TraceSprite(const RwV3d* out, float gameW, float gameH, float w, float h)
{
    struct Seen { int width, height, nearLines, farLines; };
    static Seen seen[6] = {};
    static size_t count = 0;
    Seen* entry = nullptr;
    for (size_t i = 0; i < count; ++i)
        if (seen[i].width == RsGlobal->width && seen[i].height == RsGlobal->height)
            entry = &seen[i];
    if (!entry)
    {
        if (count == std::size(seen))
            return;
        entry = &seen[count++];
        *entry = { RsGlobal->width, RsGlobal->height, 0, 0 };
    }
    int& lines = out->z > 300.0f ? entry->farLines : entry->nearLines;
    if (lines >= 4)
        return;
    ++lines;
    char line[256];
    snprintf(line, sizeof(line), "sprite at depth %.1f: the game gave %.1f x %.1f, now %.1f x %.1f (screen %dx%d, ratio %.4f, field of view %.1f)\r\n",
        out->z, gameW, gameH, w, h, RsGlobal->width, RsGlobal->height, CDraw::GetAspectRatio(), CDraw::GetFOV());
    TraceLine(line);
}

// The game's own function still does the projection and the near/far visibility test, so anything another mod
// put on it (split screen, a sun or cloud replacement) keeps working. Only the size of the sprite is ours.
static void ScaleSprite(const RwV3d* out, float* outw, float* outh)
{
    const float gameW = *outw, gameH = *outh;
    const float recip = 1.0f / out->z;
    const float fovScale = 70.0f / CDraw::GetFOV() * CDraw::GetSpriteScale();
    *outw = CDraw::ms_bFixSprites ? (fovScale * recip * SCREEN_HEIGHT) : (fovScale * SCREEN_SCALE_AR(recip) * SCREEN_WIDTH);
    *outh = fovScale * recip * SCREEN_HEIGHT;
    if (TraceEnabled())
        TraceSprite(out, gameW, gameH, *outw, *outh);
}

SafetyHookInline shCalcScreenCoors6 = {};
bool __cdecl CalcScreenCoors6(const RwV3d* in, RwV3d* out, float* w, float* h, char checkMaxVisible, char checkMinVisible)
{
    if (!shCalcScreenCoors6.unsafe_ccall<bool>(in, out, w, h, checkMaxVisible, checkMinVisible))
        return false;
    ScaleSprite(out, w, h);
    return true;
}

SafetyHookInline shCalcScreenCoors4 = {};
bool __cdecl CalcScreenCoors4(const CVector* point, CVector* outPoint, float* w, float* h)
{
    auto in = reinterpret_cast<const RwV3d*>(point);
    auto out = reinterpret_cast<RwV3d*>(outPoint);
    if (!shCalcScreenCoors4.unsafe_ccall<bool>(in, out, w, h))
        return false;
    ScaleSprite(out, w, h);
    return true;
}

class Sprite
{
public:
    Sprite()
    {
        WFP::onGameInitEvent() += WFP_HERE | []()
        {
            // The first bytes of the game's functions as the plugins before this one left them (a jump: one hooked them)
            const uint8_t first6 = *reinterpret_cast<const uint8_t*>(0x70CE30);
            const uint8_t first4 = *reinterpret_cast<const uint8_t*>(0x71DA00);

            auto p6 = hook::pattern("E8 ? ? ? ? 83 C4 ? 84 C0 0F 84 ? ? ? ? 66 8B 0D");
            const auto target6 = injector::GetBranchDestination(p6.get_first()).as_int();
            shCalcScreenCoors6 = safetyhook::create_inline(target6, CalcScreenCoors6);

            auto p4 = hook::pattern("E8 ? ? ? ? 83 C4 ? 84 C0 5B 0F 84 ? ? ? ? 8A 85");
            const auto target4 = injector::GetBranchDestination(p4.get_first()).as_int();
            shCalcScreenCoors4 = safetyhook::create_inline(target4, CalcScreenCoors4);

            // The game's own functions are at 0x70CE30 and 0x71DA00 (they start with 0x83 and 0x8B in the original
            // executable): another address means a mod put its own in the calls, and a jump (0xE9) as the first byte
            // means one hooked the game's
            if (TraceEnabled())
            {
                char line[240];
                snprintf(line, sizeof(line), "sprite projection hooked at 0x%X (six arguments, the game's is 0x70CE30, first byte was 0x%02X) and 0x%X (four, the game's is 0x71DA00, first byte was 0x%02X)\r\n",
                    static_cast<unsigned>(target6), static_cast<unsigned>(first6), static_cast<unsigned>(target4), static_cast<unsigned>(first4));
                TraceLine(line);
            }
        };
    }
} Sprite;