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

// The projection can be reached by more than one way when another mod wraps it (see CallRoutes): each one has its hook,
// and a call that goes through two of them is sized twice, to the same size
constexpr size_t ProjectionRoutes = 4;

SafetyHookInline shCalcScreenCoors6[ProjectionRoutes] = {};
template<size_t Route>
bool __cdecl CalcScreenCoors6(const RwV3d* in, RwV3d* out, float* w, float* h, char checkMaxVisible, char checkMinVisible)
{
    if (!shCalcScreenCoors6[Route].unsafe_ccall<bool>(in, out, w, h, checkMaxVisible, checkMinVisible))
        return false;
    ScaleSprite(out, w, h);
    return true;
}

SafetyHookInline shCalcScreenCoors4[ProjectionRoutes] = {};
template<size_t Route>
bool __cdecl CalcScreenCoors4(const CVector* point, CVector* outPoint, float* w, float* h)
{
    auto in = reinterpret_cast<const RwV3d*>(point);
    auto out = reinterpret_cast<RwV3d*>(outPoint);
    if (!shCalcScreenCoors4[Route].unsafe_ccall<bool>(in, out, w, h))
        return false;
    ScaleSprite(out, w, h);
    return true;
}

// One hook for each route; one that cannot be made is written to the error log and does not stop the others
template<typename Detours>
static void HookRoutes(const std::vector<uintptr_t>& routes, SafetyHookInline (&hooks)[ProjectionRoutes], const Detours& detours)
{
    for (size_t i = 0; i < routes.size() && i < ProjectionRoutes; ++i)
    {
        try
        {
            hooks[i] = safetyhook::create_inline(routes[i], detours[i]);
        }
        catch (...)
        {
            char line[120];
            snprintf(line, sizeof(line), "Sprite.ixx: no hook could be made at 0x%X\r\n", static_cast<unsigned>(routes[i]));
            WFP::AppendLog(line);
        }
    }
}

class Sprite
{
public:
    Sprite()
    {
        WFP::onGameInitEvent() += WFP_HERE | []()
        {
            using Projection6 = bool(__cdecl*)(const RwV3d*, RwV3d*, float*, float*, char, char);
            using Projection4 = bool(__cdecl*)(const CVector*, CVector*, float*, float*);
            static const Projection6 detours6[ProjectionRoutes] = { CalcScreenCoors6<0>, CalcScreenCoors6<1>, CalcScreenCoors6<2>, CalcScreenCoors6<3> };
            static const Projection4 detours4[ProjectionRoutes] = { CalcScreenCoors4<0>, CalcScreenCoors4<1>, CalcScreenCoors4<2>, CalcScreenCoors4<3> };

            // CSprite::CalcScreenCoors, with six arguments (0x70CE30) and with four (0x71DA00), and the calls to each
            auto p6 = hook::pattern("E8 ? ? ? ? 83 C4 ? 84 C0 0F 84 ? ? ? ? 66 8B 0D");
            const auto routes6 = CallRoutes(reinterpret_cast<uintptr_t>(p6.get_first()),
                { 0x455A6A, 0x6FB009, 0x6FB24E, 0x6FB868, 0x6FC75D, 0x70075A, 0x700A9C, 0x71290F, 0x713ABB, 0x713E81, 0x713FB9, 0x7141BB,
                  0x7142CF, 0x715E8B, 0x725D02, 0x73AA2A, 0x73C325, 0x73C5C2, 0x73E320, 0x73E47B, 0x742D90, 0x74318D, 0x743AF0 }, 0x70CE30);
            HookRoutes(routes6, shCalcScreenCoors6, detours6);

            auto p4 = hook::pattern("E8 ? ? ? ? 83 C4 ? 84 C0 5B 0F 84 ? ? ? ? 8A 85");
            const auto routes4 = CallRoutes(reinterpret_cast<uintptr_t>(p4.get_first()),
                { 0x71E250, 0x71E35A, 0x71E66A, 0x71F1A6, 0x71F784, 0x71FB17, 0x7200F0 }, 0x71DA00);
            HookRoutes(routes4, shCalcScreenCoors4, detours4);

            // The game's own functions are 0x70CE30 and 0x71DA00: more than one address, or another one, means a mod put
            // its own in some of the calls
            if (TraceEnabled())
            {
                char line[320];
                snprintf(line, sizeof(line), "sprite projection hooked at %u address(es) of six arguments (0x70CE30 is the game's):", static_cast<unsigned>(routes6.size()));
                for (const auto route : routes6)
                    snprintf(line + strlen(line), sizeof(line) - strlen(line), " 0x%X", static_cast<unsigned>(route));
                snprintf(line + strlen(line), sizeof(line) - strlen(line), "; four arguments (0x71DA00): %u address(es)\r\n", static_cast<unsigned>(routes4.size()));
                TraceLine(line);
            }
        };
    }
} Sprite;