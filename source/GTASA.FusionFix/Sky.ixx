module;

#include <stdafx.h>
#include "common.h"
#include "FixSettings.hpp"
#include "Shared/RWGTA/SkyDither.hpp"

export module Sky;

import Skeleton;

// RwIm3DVertex
struct SkyVertex
{
    float position[3];
    float normal[3];
    D3DCOLOR colour;
    float u, v;
};

static GameRef<uint32_t> vertexCount;
static GameRef<uint32_t> indexCount;
static SkyVertex* vertices = nullptr;
static uint16_t* indices = nullptr;

// RwD3D9GetTransform: the transform the game has set. The device itself does not tell it, as it is a pure one
static void(__cdecl* GetGameTransform)(D3DTRANSFORMSTATETYPE state, D3DMATRIX* matrix) = nullptr;

// GRAPHICS.SmoothSky: off draws the sky the game's way
static bool smoothSky = true;

static D3DMATRIX Multiply(const D3DMATRIX& a, const D3DMATRIX& b)
{
    D3DMATRIX result{};
    for (int row = 0; row < 4; ++row)
        for (int column = 0; column < 4; ++column)
            for (int i = 0; i < 4; ++i)
                result.m[row][column] += a.m[row][i] * b.m[i][column];
    return result;
}

// CBrightLights::RenderOutGeometryBuffer at the end of CClouds::RenderSkyPolys: the sky's quads are in the buffer
static injector::hook_back<void(__cdecl*)()> hbRenderSkyBuffer;
static void __cdecl RenderSkyBuffer()
{
    if (!smoothSky || *indexCount == 0)
        return hbRenderSkyBuffer.fun();

    static std::vector<RWGTA::SkyDither::Vertex> triangles;
    triangles.clear();
    for (uint32_t i = 0; i < *indexCount; ++i)
    {
        const auto& v = vertices[indices[i]];
        triangles.push_back({ v.position[0], v.position[1], v.position[2], v.colour });
    }

    D3DMATRIX view{}, projection{};
    GetGameTransform(D3DTS_VIEW, &view);
    GetGameTransform(D3DTS_PROJECTION, &projection);
    if (!RWGTA::SkyDither::Draw(*pD3D9Device, triangles, Multiply(view, projection)))
        return hbRenderSkyBuffer.fun();

    vertexCount = 0;
    indexCount = 0;
}

class Sky
{
public:
    Sky()
    {
        WFP::onGameInitEvent() += WFP_HERE | []()
        {
            auto pattern = hook::pattern("83 C4 48 5F 5E 5D 5B 83 C4 64 E9");
            auto render = injector::GetBranchDestination(pattern.get_first(10)).as_int();

            // The game's data is read from the code of CBrightLights::RenderOutGeometryBuffer: it has to be that code
            // (another mod can have changed the jump). The counters, the vertices and the indices are its operands.
            const auto code = reinterpret_cast<const uint8_t*>(render);
            if (code[0x00] != 0xA1 || code[0x0E] != 0xA1 || code[0x18] != 0x68 || code[0x30] != 0x68)
            {
                WFP::AppendLog("Sky.ixx: the sky's geometry buffer was not found\r\n");
                return;
            }

            auto transformPattern = hook::pattern("55 8B EC 56 57 8B 7D 0C 85 FF 74 1A 8B 45 08 B9 10 00 00 00 8B 34 85");
            if (transformPattern.size() != 1)
            {
                WFP::AppendLog("Sky.ixx: the game's transform function was not found\r\n");
                return;
            }
            GetGameTransform = reinterpret_cast<decltype(GetGameTransform)>(transformPattern.get_first());

            hbRenderSkyBuffer.fun = injector::MakeJMP(pattern.get_first(10), RenderSkyBuffer, true).get();

            indexCount.SetAddress(*reinterpret_cast<uint32_t**>(render + 0x01));
            vertexCount.SetAddress(*reinterpret_cast<uint32_t**>(render + 0x0F));
            vertices = *reinterpret_cast<SkyVertex**>(render + 0x19);
            indices = *reinterpret_cast<uint16_t**>(render + 0x31);

            smoothSky = FixSettings().Bool("GRAPHICS.SmoothSky");
            OnSettingChange("GRAPHICS.SmoothSky", []() { smoothSky = FixSettings().Bool("GRAPHICS.SmoothSky"); });

            WFP::onBeforeReset() += []()
            {
                RWGTA::SkyDither::Release();
            };
        };
    }
} Sky;
