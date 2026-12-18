module;

#include <stdafx.h>
#include "common.h"

export module Sprite;

import Draw;
import Camera;
import Skeleton;

// The game's own function still does the projection and the near/far visibility test, so anything another mod
// put on it (split screen, a sun or cloud replacement) keeps working. Only the size of the sprite is ours.
static void ScaleSprite(const RwV3d* out, float* outw, float* outh)
{
    const float recip = 1.0f / out->z;
    const float fovScale = 70.0f / CDraw::GetFOV() * CDraw::GetSpriteScale();
    *outw = CDraw::ms_bFixSprites ? (fovScale * recip * SCREEN_HEIGHT) : (fovScale * SCREEN_SCALE_AR(recip) * SCREEN_WIDTH);
    *outh = fovScale * recip * SCREEN_HEIGHT;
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
            auto p6 = hook::pattern("E8 ? ? ? ? 83 C4 ? 84 C0 0F 84 ? ? ? ? 66 8B 0D");
            shCalcScreenCoors6 = safetyhook::create_inline(injector::GetBranchDestination(p6.get_first()).as_int(), CalcScreenCoors6);

            auto p4 = hook::pattern("E8 ? ? ? ? 83 C4 ? 84 C0 5B 0F 84 ? ? ? ? 8A 85");
            shCalcScreenCoors4 = safetyhook::create_inline(injector::GetBranchDestination(p4.get_first()).as_int(), CalcScreenCoors4);
        };
    }
} Sprite;