module;

#include <stdafx.h>
#include <algorithm>
#include <cmath>
#include "common.h"
#include "FixSettings.hpp"
#include "callargs.h"

export module Hud;

import Skeleton;
import Draw;
import Sprite2d;
import Camera;
import Frontend;
import Menu;

union tScriptParam
{
    unsigned int uParam;
    int iParam;
    float fParam;
    void* pParam;
    char* szParam;
};

class CRunningScript
{
public:
    CRunningScript* m_pNext;
    CRunningScript* m_pPrev;
    char            m_szName[8];
    unsigned char* m_pBaseIP;
    unsigned char* m_pCurrentIP;
    unsigned char* m_apStack[8];
    unsigned short  m_nSP;
private:
    char _pad3A[2];
public:
    tScriptParam	m_aLocalVars[32];
    int             m_anTimers[2];
    bool            m_bIsActive;
    bool            m_bCondResult;
    bool            m_bUseMissionCleanup;
    bool            m_bIsExternal;
    bool            m_bTextBlockOverride;
private:
    char _padC9[3];
public:
    int             m_nWakeTime;
    unsigned short  m_nLogicalOp;
    bool            m_bNotFlag;
    bool            m_bWastedBustedCheck;
    bool            m_bWastedOrBusted;
private:
    char _padD5[3];
public:
    unsigned char* m_pSceneSkipIP;
    bool            m_bIsMission;
private:
    char _padDD[3];
};
static_assert(offsetof(CRunningScript, m_pCurrentIP) == 0x14);

enum class ScriptLayout : uint8_t { Center, LeftPanels, RightPanels, WindowPanels, Table };

// These scripts draw HUD panels, rather than a board/game in a fixed canvas.
// Record the producer at submission time: several scripts can draw in one frame.
static ScriptLayout GetScriptLayout(const CRunningScript* script)
{
    const size_t len = std::find(script->m_szName, script->m_szName + 8, '\0') - script->m_szName;
    const std::string_view name(script->m_szName, len);
    for (auto hudScript : { "pool2", "lowr", "wof", "sweet6" })
    {
        if (name.size() == strlen(hudScript) && _strnicmp(name.data(), hudScript, name.size()) == 0)
            return ScriptLayout::LeftPanels;
    }
    for (auto hudScript : { "toreno1", "tria", "mtbiker", "cprace" })
    {
        if (name.size() == strlen(hudScript) && _strnicmp(name.data(), hudScript, name.size()) == 0)
            return ScriptLayout::RightPanels;
    }
    for (auto hudScript : { "blackj", "roulete" })
    {
        if (name.size() == strlen(hudScript) && _strnicmp(name.data(), hudScript, name.size()) == 0)
            return ScriptLayout::WindowPanels;
    }
    if (name.size() == 3 && _strnicmp(name.data(), "otb", 3) == 0)
        return ScriptLayout::Table;
    return ScriptLayout::Center;
}

struct ScriptText
{
    CVector2D scale;
    CRGBA color;
    bool justify, centered, background, backgroundOnlyText;
    float wrapX, centerSize;
    CRGBA backgroundColor;
    uint8_t proportional;
    uint8_t dropColor[4];
    uint8_t shadow, outline, beforeFade, rightJustify;
    int32_t font;
    CVector2D position;
    char key[8];
    int32_t numbers[2];
};
static_assert(sizeof(ScriptText) == 0x44);
static_assert(offsetof(ScriptText, position) == 0x2C);

struct ScriptRectangle
{
    int32_t type;
    uint8_t beforeFade, unused;
    int16_t texture;
    CVector2D cornerA, cornerB;
    float angle;
    CRGBA color;
    char key[8];
    int16_t unused2;
    char message[8];
    int16_t unused3;
    int32_t alignment, style;
};
static_assert(sizeof(ScriptRectangle) == 0x3C);
static_assert(offsetof(ScriptRectangle, cornerA) == 0x08);

GameRef<std::array<ScriptText, 96>> ScriptTexts;
GameRef<std::array<ScriptRectangle, 128>> ScriptRectangles;
GameRef<uint16_t> ScriptTextCount;
GameRef<uint16_t> ScriptRectangleCount;
std::array<ScriptLayout, 96> ScriptTextLayouts{};
std::array<ScriptLayout, 128> ScriptRectangleLayouts{};
std::array<const CRunningScript*, 96> ScriptTextOwners{};
std::array<const CRunningScript*, 128> ScriptRectangleOwners{};

std::array<SafetyHookInline, 24> ScriptCommandHooks;
template<size_t Index>
char __fastcall ProcessScriptCommand(CRunningScript* script, void*, int32_t opcode)
{
    // Only drawing opcodes need ownership tracking; keep the usual dispatch cheap.
    const bool drawsText = opcode == 0x033E || opcode == 0x045A || opcode == 0x045B || opcode == 0x051F || opcode == 0x07FC;
    const bool drawsRect = opcode == 0x038D || opcode == 0x038E || opcode == 0x074B || opcode == 0x0880 || opcode == 0x08AE || opcode == 0x0937;
    if (!drawsText && !drawsRect)
        return ScriptCommandHooks[Index].unsafe_thiscall<char>(script, opcode);

    const auto textIndex = ScriptTextCount.get();
    const auto rectIndex = ScriptRectangleCount.get();
    const auto layout = GetScriptLayout(script);
    const char result = ScriptCommandHooks[Index].unsafe_thiscall<char>(script, opcode);
    for (size_t i = textIndex; i < std::min<size_t>(ScriptTextCount.get(), ScriptTextLayouts.size()); ++i)
    {
        ScriptTextLayouts[i] = layout;
        ScriptTextOwners[i] = script;
    }
    for (size_t i = rectIndex; i < std::min<size_t>(ScriptRectangleCount.get(), ScriptRectangleLayouts.size()); ++i)
    {
        ScriptRectangleLayouts[i] = layout;
        ScriptRectangleOwners[i] = script;
    }
    return result;
}

bool bScriptShadowToOutline = false;
float (__cdecl* GetStringWidth)(const char*, bool, bool) = nullptr;
injector::hook_back<float(__cdecl*)(uint8_t)> hbGetScriptLetterSize;
float __cdecl GetScriptLetterSize(uint8_t letter)
{
    const auto index = ScriptTextCount.get();
    if (index >= ScriptTexts->size())
        return hbGetScriptLetterSize.fun(letter);

    // Match the outline used by DrawScriptText. Leave GetStringWidth's entry
    // intact: the Hoodlum executable uses its bytes in protection callbacks.
    auto& text = (*ScriptTexts)[index];
    const auto outline = text.outline;
    if (!outline && bScriptShadowToOutline) text.outline = text.shadow;
    const float width = hbGetScriptLetterSize.fun(letter);
    text.outline = outline;
    return width;
}

void* ScriptTextDictionary = nullptr;
const char* (__fastcall* GetScriptString)(void*, void*, const char*) = nullptr;
void (__cdecl* InsertScriptNumbers)(const char*, int, int, int, int, int, int, char*) = nullptr;

static float GetScriptTextWidth(size_t index)
{
    const auto& text = (*ScriptTexts)[index];
    char key[9] = {};
    memcpy(key, text.key, sizeof(text.key));
    const char* string = GetScriptString(ScriptTextDictionary, nullptr, key);
    char formatted[400];
    InsertScriptNumbers(string, text.numbers[0], text.numbers[1], -1, -1, -1, -1, formatted);
    // The game's script-width routine reads the style of the current entry.
    const auto count = ScriptTextCount.get();
    *ScriptTextCount = static_cast<uint16_t>(index);
    const float width = GetStringWidth(formatted, true, true);
    *ScriptTextCount = count;
    return width;
}

static void FitScriptText(size_t index)
{
    auto& text = (*ScriptTexts)[index];
    if (text.centered || text.rightJustify || text.justify) return;
    float available = 0.0f;
    const std::string_view key(text.key, std::find(text.key, text.key + 8, '\0') - text.key);
    if (ScriptTextLayouts[index] == ScriptLayout::LeftPanels && (key == "PL_05" || key == "PL_06"))
    {
        // Pool puts ball numbers on the next fixed baseline. Keep this label
        // on one line, using the localized text and the script's own wrap edge.
        available = text.wrapX - text.position.x - 0.5f;
    }
    else if (ScriptTextLayouts[index] == ScriptLayout::Table)
    {
        // Inside Track names and right-aligned odds share a row. Fit the name
        // to the actual odds width, including substituted numbers and outlines.
        float right = text.wrapX;
        for (size_t i = 0; i < ScriptTexts->size(); ++i)
        {
            const auto& column = (*ScriptTexts)[i];
            if (!column.key[0] || !column.rightJustify || column.beforeFade != text.beforeFade
                || ScriptTextOwners[i] != ScriptTextOwners[index] || column.position.y != text.position.y
                || column.position.x <= text.position.x) continue;
            right = std::min(right, column.position.x - GetScriptTextWidth(i) - 8.0f);
        }
        if (right < text.wrapX) available = right - text.position.x;
    }
    if (available > 0.0f)
    {
        const float width = GetScriptTextWidth(index);
        if (width > available) text.scale.x *= available / width;
    }
}

GameRef<float*> HelpTextScaleX;

static float GetScriptLeftOffset()
{
    // Help text starts at 34 HUD units; its background extends five pixels left.
    // Use the game's current scale, including HudWidthScale, to align 29-unit
    // script panels with that edge while preserving their relative spacing.
    const float helpBoxMargin = SCREEN_WIDTH * *HelpTextScaleX.get() * 34.0f - 5.0f;
    return -fWidescreenHudOffset + helpBoxMargin - SCREEN_SCALE_X(29.0f);
}

static float GetScriptOffset(ScriptLayout layout, float left, float right)
{
    if (layout == ScriptLayout::LeftPanels && right < 240.0f)
        return GetScriptLeftOffset();
    if (layout == ScriptLayout::RightPanels && left > 400.0f)
        return -2.0f * fWidescreenHudOffset43 + fWidescreenHudOffset;
    return -fWidescreenHudOffset43;
}

static float GetScriptRectangleOffset(size_t index, const ScriptRectangle& rect, float scaleX)
{
    // TITLE_AND_MESSAGE uses cornerB.x for the colour, not a coordinate.
    const float right = rect.type == 1 ? rect.cornerA.x : rect.cornerB.x;
    const float leftX = std::min(rect.cornerA.x, right) / scaleX;
    const float rightX = std::max(rect.cornerA.x, right) / scaleX;
    auto layout = ScriptRectangleLayouts[index];
    if (layout == ScriptLayout::WindowPanels && rect.type == 2)
    {
        if (rightX < 240.0f) layout = ScriptLayout::LeftPanels;
        else if (leftX > 400.0f) layout = ScriptLayout::RightPanels;
    }
    return GetScriptOffset(layout, leftX, rightX);
}

static float GetScriptTextOffset(size_t index, const ScriptText& text, float scaleX)
{
    if (ScriptTextLayouts[index] != ScriptLayout::Center)
    {
        // Keep each window's text with its background. This also preserves the
        // right-hand column of centered race results and casino game boards.
        const float x = text.position.x * scaleX;
        const float y = text.position.y * SCREEN_HEIGHT / 448.0f;
        for (size_t i = 0; i < ScriptRectangles->size(); ++i)
        {
            const auto& rect = (*ScriptRectangles)[i];
            if (rect.type != 2 || rect.beforeFade != text.beforeFade || ScriptRectangleOwners[i] != ScriptTextOwners[index]) continue;
            if (x >= std::min(rect.cornerA.x, rect.cornerB.x) && x <= std::max(rect.cornerA.x, rect.cornerB.x)
                && y >= std::min(rect.cornerA.y, rect.cornerB.y) && y <= std::max(rect.cornerA.y, rect.cornerB.y))
                return GetScriptRectangleOffset(i, rect, scaleX);
        }
    }
    return GetScriptOffset(ScriptTextLayouts[index], text.position.x, text.position.x);
}

export namespace CFont
{
    void (__cdecl* DrawFonts)() = nullptr;
}

namespace CHud
{
    // The game's function is reached by more than one way when another mod wraps it (see CallRoutes): each way has a
    // hook, and a call that goes through two of them is only moved by the first
    constexpr size_t DrawScriptTextRoutes = 3;
    SafetyHookInline shDrawScriptText[DrawScriptTextRoutes] = {};
    bool insideDrawScriptText = false;

    void DrawScriptTextWith(SafetyHookInline& next, char priority)
    {
        CDraw::SyncAspectRatio("CHud::DrawScriptText");
        CFont::DrawFonts();
        // Most frames queue no script text and no rectangle: the game draws nothing of them, so there is nothing to
        // move and nothing to put back (the records past the counts are never drawn)
        if (!ScriptTextCount.get() && !ScriptRectangleCount.get())
        {
            next.unsafe_ccall(priority);
            CFont::DrawFonts();
            return;
        }
        // Text is stored in script units; rectangles were scaled by the opcode.
        // Move the records before layout so clipping, wrapping and backgrounds agree.
        auto texts = ScriptTexts.get();
        auto rectangles = ScriptRectangles.get();
        const float scaleX = SCREEN_SCALE_X(1.0f);
        for (size_t i = 0; i < texts.size(); ++i)
        {
            auto& text = (*ScriptTexts)[i];
            if (!text.key[0] || text.beforeFade != priority) continue;
            FitScriptText(i);
            const float offset = GetScriptTextOffset(i, text, scaleX) / scaleX;
            text.position.x += offset;
            if (!text.centered && !text.rightJustify) text.wrapX += offset;
        }
        for (size_t i = 0; i < rectangles.size(); ++i)
        {
            auto& rect = (*ScriptRectangles)[i];
            if (!rect.type || rect.beforeFade != priority) continue;
            const float offset = GetScriptRectangleOffset(i, rect, scaleX);
            rect.cornerA.x += offset;
            if (rect.type != 1) rect.cornerB.x += offset;
        }
        next.unsafe_ccall(priority);
        CFont::DrawFonts();
        *ScriptTexts = texts;
        *ScriptRectangles = rectangles;
    }

    // With GTASA.FusionFix.trace: the first calls that have something to draw, and by which way they came
    static void TraceDrawScriptText(size_t route, char priority, bool nested)
    {
        static int lines = 0;
        if (lines >= 24 || (!ScriptTextCount.get() && !ScriptRectangleCount.get()))
            return;
        ++lines;
        char line[200];
        snprintf(line, sizeof(line), "script text: way %u, priority %d, %u texts, %u rectangles, screen %dx%d, %s\r\n", static_cast<unsigned>(route), priority,
            static_cast<unsigned>(ScriptTextCount.get()), static_cast<unsigned>(ScriptRectangleCount.get()), RsGlobal->width, RsGlobal->height, nested ? "inside another way" : "first way");
        TraceLine(line);
    }

    template<size_t Route>
    void __cdecl DrawScriptText(char priority)
    {
        if (TraceEnabled())
            TraceDrawScriptText(Route, priority, insideDrawScriptText);
        if (insideDrawScriptText)
        {
            shDrawScriptText[Route].unsafe_ccall(priority);
            return;
        }
        struct Scope
        {
            Scope() { insideDrawScriptText = true; }
            ~Scope() { insideDrawScriptText = false; }
        } scope;
        DrawScriptTextWith(shDrawScriptText[Route], priority);
    }
}

class HudDrawScope
{
    float previousOffset;
public:
    HudDrawScope(float offset) : previousOffset(g_drawOffsetX)
    {
        CFont::DrawFonts();
        g_drawOffsetX = offset;
    }
    ~HudDrawScope()
    {
        CFont::DrawFonts();
        g_drawOffsetX = previousOffset;
    }
};

std::array<SafetyHookInline, 7> HudDrawHooks;

// With a maximum health above 100 the game widens the health bar into a row of its own below the weapon icon, and pushes
// the money, the wanted stars and the timers down to make room for it (it decides by a byte of the player's data,
// compared with 101 in three places; these are pointed at HealthLimit). Two settings shape that:
// - MAIN.KeepMoneyAndWantedInPlace: the rows stay where they are, so the icon has to make the room.
// - MAIN.ProportionalWeaponIcon: the icon always has the fixed height (as wide as it is tall). Without it the icon is as
//   tall as in the original game, and gets the fixed height only while a raised bar has to stay beside it.
// The ammo is inside the fixed icon when the rows stay up, and below it when the game pushes them down.
// Both off is the original game's layout.
namespace WeaponIconLayout
{
    constexpr float OriginalIconHeight = 58.0f; // HUD units
    constexpr float FixedIconHeight = 47.0f;
    constexpr float OriginalAmmoOffset = 43.0f; // the ammo's distance below the icon's top
    constexpr float OriginalHealthLimit = 101.0f; // the game pushes the rows down from this maximum health
    constexpr float NeverPushedDown = 256.0f; // more than the byte can hold

    bool Available = false; // every place it needs was found
    bool KeepRows = false; // MAIN.KeepMoneyAndWantedInPlace
    bool Proportional = true; // MAIN.ProportionalWeaponIcon (true also without the settings: the icon as this mod draws it)
    bool Compact = false; // MAIN.CompactHealthBar applies to this frame (see below)
    float HealthLimit = OriginalHealthLimit;
    float AmmoOffset[2] = { OriginalAmmoOffset, OriginalAmmoOffset }; // the player's and the second player's

    // The compact health bar never grows, so nothing has to be pushed down for it
    void SetCompact(bool compact)
    {
        Compact = compact;
        HealthLimit = KeepRows || compact ? NeverPushedDown : OriginalHealthLimit;
    }

    void Apply()
    {
        KeepRows = Available && FixSettings().Bool("MAIN.KeepMoneyAndWantedInPlace");
        Proportional = !Available || FixSettings().Bool("MAIN.ProportionalWeaponIcon");
        SetCompact(false);
        fWeaponIconHeight = FixedIconHeight;
        AmmoOffset[0] = AmmoOffset[1] = OriginalAmmoOffset;
    }

    // The icon's height and the ammo's place for the player whose icon is drawn next.
    // CWorld::Players: the ped at +0 and the maximum health (in percent) at +0x14F, 0x190 bytes apart
    void Update(void* ped)
    {
        int player = 0;
        for (int i = 0; i < 2; ++i)
        {
            if (*reinterpret_cast<void**>(0xB7CD98 + i * 0x190) == ped)
            {
                player = i;
                break;
            }
        }
        const bool raised = *reinterpret_cast<uint8_t*>(0xB7CD98 + player * 0x190 + 0x14F) >= static_cast<uint8_t>(OriginalHealthLimit);
        const bool unstretched = Proportional || (KeepRows && !Compact && raised);
        const bool ammoInside = unstretched && (KeepRows || Compact);
        fWeaponIconHeight = unstretched ? FixedIconHeight : OriginalIconHeight;
        AmmoOffset[player] = ammoInside ? OriginalAmmoOffset - (OriginalIconHeight - FixedIconHeight) : OriginalAmmoOffset;
    }

    // Whether an x87 instruction is the one expected: its opcode and the address of its operand
    bool Matches(uintptr_t instruction, uint16_t opcode, uint32_t original)
    {
        return injector::ReadMemory<uint16_t>(instruction, true) == opcode && injector::ReadMemory<uint32_t>(instruction + 2, true) == original;
    }

    // Points the operand of such an instruction at our own value
    bool Redirect(uintptr_t instruction, uint16_t opcode, uint32_t original, const void* value)
    {
        if (!Matches(instruction, opcode, original))
            return false;
        injector::WriteMemory<const void*>(instruction + 2, value, true);
        return true;
    }
}

// MAIN.CompactHealthBar: the health bar never gets longer than at the default maximum health (it still gets shorter when
// the maximum is lowered), so the game has no reason to push anything down, whatever MAIN.KeepMoneyAndWantedInPlace says.
// With MAIN.ProportionalWeaponIcon it also moves up into the row of the breath bar, and the money, the wanted stars and
// the timers move up after it (by the height the two rows were apart). Under water the breath bar takes the row over; when
// the player takes damage or is healed the health bar comes back on top of it for a moment and fades out, uncovering the
// breath bar. Without that setting the health bar stays in its own row.
// With two players each has a bar of his own that does all of this, and the second player's block moves up as far as the
// money above it did.
// MAIN.ExtraHealthColor, with the setting above: the health past the default maximum is a second layer in its own colour,
// on top of the health bar from its left, which covers the whole bar at the highest possible maximum health. The bar
// under it shows the health up to the default maximum, so damage takes the second layer first.
namespace CompactHealth
{
    // (the health bar's row, 77 - 10) - (the breath bar's row, 62 - 6), in HUD units
    constexpr float Rise = 11.0f;
    constexpr float OriginalHealthPos = 77.0f;
    constexpr float OriginalMoneyPos = 89.0f;
    constexpr float OriginalStarsPos = 114.0f;
    constexpr float OriginalTimersPos = 148.0f;
    // The second player's rows; the weapon icon's is also the ammo's
    constexpr float OriginalSecondHealthPos = 194.0f;
    constexpr float OriginalSecondArmourPos = 164.0f;
    constexpr float OriginalSecondBreathPos = 179.0f;
    constexpr float OriginalSecondIconPos = 138.0f;
    constexpr float OriginalHealthWidth = 109.0f; // the width the bar has at the highest possible maximum health
    constexpr float DefaultMaxHealth = 100.0f; // percent
    constexpr float HoldTime = 500.0f; // milliseconds the health bar stays fully visible after it shows up
    constexpr float FadeTime = 400.0f;
    constexpr float HealStep = 1.0f; // health gained that counts as healing
    constexpr uint32_t HealInterval = 3000; // healing shows the bar this often at most (mods that regenerate health)

    bool Available = false;
    bool SecondAvailable = false; // every place the second player's rows need was found too
    bool Enabled = false;
    bool Active = false; // this frame the health bars are in the breath bars' rows

    // The operands the game's code reads (pointed here by Install)
    float HealthPos = OriginalHealthPos;
    float HealthWidth = OriginalHealthWidth;
    float MoneyPos = OriginalMoneyPos;
    float StarsPos = OriginalStarsPos;
    float TimersPos = OriginalTimersPos;
    float SecondHealthPos = OriginalSecondHealthPos;
    float SecondArmourPos = OriginalSecondArmourPos;
    float SecondBreathPos = OriginalSecondBreathPos;
    float SecondIconPos = OriginalSecondIconPos;
    float Fade = 1.0f; // the share of the health bar's opacity, applied to its colours

    // The two layers of the bar being drawn
    struct Layers
    {
        float Percent = -1.0f; // the bar's own fill; negative: as the game says
        float Extra = 0.0f;    // the second layer's share of the bar, from the left
    };
    Layers Drawn;
    bool ExtraAvailable = false;
    bool ExtraEnabled = false; // MAIN.ExtraHealthColor
    uint32_t ExtraColor = 0; // the second layer's colour, 0xRRGGBBAA (MAIN.ExtraHealthColorRGB)

    // What MAIN.ExtraHealthColor needs of the game
    float(__cdecl* GetStatModifier)(int) = nullptr;                  // CStats::GetFatAndMuscleModifier
    void(__cdecl* DrawRectangle)(const CRect&, const CRGBA&) = nullptr; // CSprite2d::DrawRect
    const float* BorderScaleX = nullptr; // what CSprite2d::DrawBarChart multiplies the screen's size by for its border
    const float* BorderScaleY = nullptr;

    // One player's health bar
    struct Bar
    {
        bool Pending = false; // it waits to be drawn after the breath bar
        bool BreathShown = false;
        int X = 0, Y = 0;

        bool Showing = false; // over the breath bar
        uint32_t ShowTime = 0;
        uint32_t HealTime = 0; // when healing last showed it
        float HealedFrom = 0.0f; // the health that healing counts from
        const void* TrackedPed = nullptr;
        float TrackedHealth = 0.0f, TrackedArmour = 0.0f;
    };
    Bar Bars[2];

    uint32_t GetTime() { return *reinterpret_cast<uint32_t*>(0xB7CB84); } // CTimer::m_snTimeInMilliseconds

    void Reset()
    {
        Active = false;
        for (auto& bar : Bars)
        {
            bar.Pending = false;
            bar.BreathShown = false;
        }
        Fade = 1.0f;
        WeaponIconLayout::SetCompact(false);
        HealthPos = OriginalHealthPos;
        HealthWidth = OriginalHealthWidth;
        MoneyPos = OriginalMoneyPos;
        StarsPos = OriginalStarsPos;
        TimersPos = OriginalTimersPos;
        SecondHealthPos = OriginalSecondHealthPos;
        SecondArmourPos = OriginalSecondArmourPos;
        SecondBreathPos = OriginalSecondBreathPos;
        SecondIconPos = OriginalSecondIconPos;
    }

    // "#RRGGBB" or "#RRGGBBAA" (the settings library gives the default for anything else in the .cfg)
    uint32_t ParseColor(const std::string& text)
    {
        const uint32_t value = std::strtoul(text.c_str() + (text.empty() ? 0 : 1), nullptr, 16);
        return text.size() == 9 ? value : (value << 8) | 0xFF;
    }

    void Apply()
    {
        Enabled = Available && FixSettings().Bool("MAIN.CompactHealthBar");
        ExtraEnabled = ExtraAvailable && FixSettings().Bool("MAIN.ExtraHealthColor");
        ExtraColor = ParseColor(FixSettings().String("MAIN.ExtraHealthColorRGB"));
        Bars[0] = {};
        Bars[1] = {};
        if (!Enabled)
            Reset();
    }

    // Damage and healing bring the health bar up over the breath bar. CPed: health at +0x540, armour at +0x548
    void Watch(Bar& bar, const uint8_t* ped)
    {
        const uint32_t now = GetTime();
        if (bar.Showing && now - bar.ShowTime >= static_cast<uint32_t>(HoldTime + FadeTime))
            bar.Showing = false;

        const float health = *reinterpret_cast<const float*>(ped + 0x540);
        const float armour = *reinterpret_cast<const float*>(ped + 0x548);
        if (ped != bar.TrackedPed || health < bar.TrackedHealth)
            bar.HealedFrom = health;
        if (ped == bar.TrackedPed)
        {
            const bool damaged = health < bar.TrackedHealth || armour < bar.TrackedArmour;
            const bool healed = health >= bar.HealedFrom + HealStep && now - bar.HealTime >= HealInterval;
            if (healed)
            {
                bar.HealTime = now;
                bar.HealedFrom = health;
            }
            if (damaged || healed)
            {
                bar.Showing = true;
                bar.ShowTime = now;
            }
        }
        bar.TrackedPed = ped;
        bar.TrackedHealth = health;
        bar.TrackedArmour = armour;
    }

    // CWorld::Players: the ped at +0 and the maximum health (in percent) at +0x14F, 0x190 bytes apart
    uintptr_t PlayerInfo(int player) { return 0xB7CD98u + static_cast<uint32_t>(player) * 0x190u; }

    // The start of CHud::DrawPlayerInfo: decides the layout of the frame. The money and the stars are drawn after it
    // by the game's own code (the stars by CHud::DrawWanted, the timers by CHud::DrawOnscreenTimer), from these operands.
    void Begin()
    {
        if (!Enabled)
            return;
        Reset();

        const int focus = std::min<int>(*reinterpret_cast<uint8_t*>(0xB7CD74), 1);
        const bool twoPlayers = *reinterpret_cast<void**>(PlayerInfo(1)) != nullptr;
        if (!*reinterpret_cast<void**>(PlayerInfo(focus)) || (twoPlayers && !SecondAvailable))
            return;

        WeaponIconLayout::SetCompact(true);
        if (!WeaponIconLayout::Proportional)
            return;

        Active = true;
        for (int player = 0; player < 2; ++player)
        {
            if (const auto ped = *reinterpret_cast<const uint8_t**>(PlayerInfo(player)))
                Watch(Bars[player], ped);
        }
        HealthPos = OriginalHealthPos - Rise;
        MoneyPos = OriginalMoneyPos - Rise;
        StarsPos = OriginalStarsPos - Rise;
        TimersPos = OriginalTimersPos - Rise;
        // The second player's health bar takes his breath bar's row (the game treats both rows alike)
        SecondBreathPos = OriginalSecondBreathPos - Rise;
        SecondHealthPos = SecondBreathPos;
        SecondArmourPos = OriginalSecondArmourPos - Rise;
        SecondIconPos = OriginalSecondIconPos - Rise;
    }

    // highest: the highest maximum health the game has. The game fills the bar with health / maximum; with a raised
    // maximum the bar is shorter than that here, so it shows health / default maximum
    Layers SplitHealth(float health, float maxHealth, float highest)
    {
        Layers layers;
        if (maxHealth > DefaultMaxHealth)
            layers.Percent = std::clamp(health, 0.0f, DefaultMaxHealth) * 100.0f / DefaultMaxHealth;
        const float span = std::max(highest, maxHealth) - DefaultMaxHealth; // (a mod's maximum may be higher)
        if (health > DefaultMaxHealth && span > 0.0f)
            layers.Extra = std::min(1.0f, (health - DefaultMaxHealth) / span);
        return layers;
    }

    // The second layer, over the bar's fill and inside its black border, whose sizes are CSprite2d::DrawBarChart's
    void DrawExtraHealth(float x, float y, float width, float height, float share, uint8_t alpha)
    {
        const float borderX = 2.0f * *BorderScaleX * static_cast<float>(*reinterpret_cast<int*>(0xC17044)); // screen width
        const float borderY = 2.0f * *BorderScaleY * static_cast<float>(*reinterpret_cast<int*>(0xC17048)); // and height
        const float inside = width - 2.0f * borderX;
        if (inside <= 0.0f)
            return;
        const CRect rect(x + borderX, y + borderY, x + borderX + inside * share, y + height - borderY);
        DrawRectangle(rect, CRGBA(static_cast<uint8_t>(ExtraColor >> 24), static_cast<uint8_t>(ExtraColor >> 16),
            static_cast<uint8_t>(ExtraColor >> 8), static_cast<uint8_t>(alpha * (ExtraColor & 0xFF) / 255)));
    }

    // CHud::DrawHealth, no longer than at the default maximum health when the setting applies (the game's formula is
    // proportional to the byte, and each player has his own)
    injector::hook_back<void(__cdecl*)(int, int, int)> hbDrawHealth;
    void DrawHealthBar(int player, int x, int y)
    {
        if (WeaponIconLayout::Compact)
        {
            const uint8_t maxHealth = *reinterpret_cast<uint8_t*>(PlayerInfo(player & 1) + 0x14F);
            HealthWidth = OriginalHealthWidth * std::min(1.0f, DefaultMaxHealth / std::max<float>(maxHealth, 1.0f));
            const auto ped = *reinterpret_cast<const uint8_t**>(PlayerInfo(player & 1));
            if (ExtraEnabled && ped) // 10: the maximum health the bar's full width stands for (176)
                Drawn = SplitHealth(*reinterpret_cast<const float*>(ped + 0x540), maxHealth, GetStatModifier(10));
        }
        hbDrawHealth.fun(player, x, y);
        HealthWidth = OriginalHealthWidth;
        Drawn = {};
    }

    // The end of CHud::DrawPlayerInfo: the health bars, now that it is known whether the breath bars are in their rows
    void End()
    {
        for (int player = 0; player < 2; ++player)
        {
            Bar& bar = Bars[player];
            if (!bar.Pending)
                continue;
            bar.Pending = false;
            float opacity = 1.0f;
            if (bar.BreathShown)
            {
                // only for a moment after damage or healing
                if (!bar.Showing)
                    continue;
                const float age = static_cast<float>(GetTime() - bar.ShowTime);
                if (age >= HoldTime + FadeTime)
                    continue;
                if (age > HoldTime)
                    opacity = 1.0f - (age - HoldTime) / FadeTime;
            }
            Fade = opacity;
            DrawHealthBar(player, bar.X, bar.Y);
            Fade = 1.0f;
        }
    }

    // CHud::DrawPlayerInfo's CHud::DrawHealth(player, x, y) calls
    void __cdecl DrawHealth(int player, int x, int y)
    {
        if (Active)
        {
            Bar& bar = Bars[player & 1];
            bar.Pending = true;
            bar.X = x;
            bar.Y = y;
            return;
        }
        DrawHealthBar(player, x, y);
    }

    // CHud::DrawPlayerInfo's CHud::DrawBreath(player, x, y) calls
    injector::hook_back<void(__cdecl*)(int, int, int)> hbDrawBreath;
    void __cdecl DrawBreath(int player, int x, int y)
    {
        Bars[player & 1].BreathShown = true;
        hbDrawBreath.fun(player, x, y);
    }

    // CSprite2d::DrawBarChart as the health bar calls it: the colours (R, G, B, A in a byte each) fade with the bar
    injector::hook_back<void(__cdecl*)(float, float, uint16_t, uint8_t, float, int8_t, bool, bool, uint32_t, uint32_t)> hbDrawBarChart;
    static uint32_t Faded(uint32_t colour)
    {
        const uint32_t alpha = static_cast<uint32_t>(std::lround(static_cast<float>(colour >> 24) * std::clamp(Fade, 0.0f, 1.0f)));
        return (colour & 0x00FFFFFF) | (alpha << 24);
    }
    void __cdecl DrawBarChart(float x, float y, uint16_t width, uint8_t height, float progress, int8_t added, bool percentage, bool border, uint32_t colour, uint32_t addedColour)
    {
        if (Fade < 1.0f)
        {
            colour = Faded(colour);
            addedColour = Faded(addedColour);
        }
        if (Drawn.Percent >= 0.0f)
            progress = Drawn.Percent;
        hbDrawBarChart.fun(x, y, width, height, progress, added, percentage, border, colour, addedColour);
        if (Drawn.Extra > 0.0f)
            DrawExtraHealth(x, y, width, height, Drawn.Extra, static_cast<uint8_t>(colour >> 24));
    }

    bool CallsFunction(uintptr_t call, uintptr_t function)
    {
        return injector::ReadMemory<uint8_t>(call, true) == 0xE8 && static_cast<uintptr_t>(injector::GetBranchDestination(call).as_int()) == function;
    }

    // Everything is checked before anything is changed
    void Install()
    {
        struct Operand
        {
            uintptr_t instruction;
            uint16_t opcode; // fmul dword ptr [address] (D8 0D) or fld dword ptr [address] (D9 05)
            uint32_t original;
            const void* value;
        };
        const Operand operands[] = {
            { 0x58EE66, 0x0DD8, 0x866CA8, &HealthPos },   // the health bar's row (77)
            { 0x5892D6, 0x0DD8, 0x866BB8, &HealthWidth }, // its width (109 at the highest possible maximum health)
            { 0x58F5DA, 0x0DD8, 0x866C88, &MoneyPos },    // the money's row (89)
            { 0x58DDFA, 0x05D9, 0x866C5C, &StarsPos },    // the wanted stars' row (114), in its three places
            { 0x58DEF3, 0x0DD8, 0x866C5C, &StarsPos },
            { 0x58DFB1, 0x0DD8, 0x866C5C, &StarsPos },
            { 0x58B1C8, 0x0DD8, 0x859518, &TimersPos },   // the timers' row (148), in its two places
            { 0x58B449, 0x0DD8, 0x859518, &TimersPos },
        };
        const Operand secondOperands[] = {
            { 0x58EECE, 0x0DD8, 0x866CA4, &SecondHealthPos }, // (194)
            { 0x58EF9F, 0x0DD8, 0x866CA0, &SecondArmourPos }, // (164)
            { 0x58F16E, 0x0DD8, 0x866C9C, &SecondBreathPos }, // (179)
        }; // (the second player's weapon icon and ammo take SecondIconPos in WeaponColumn)
        bool ok = true;
        for (const auto& operand : operands)
            ok = WeaponIconLayout::Matches(operand.instruction, operand.opcode, operand.original) && ok;
        ok = CallsFunction(0x58EE9A, 0x589270) && ok; // CHud::DrawHealth, for the player in focus
        ok = CallsFunction(0x58F131, 0x589190) && ok; // CHud::DrawBreath, for the player in focus
        ok = CallsFunction(0x589395, 0x728640) && ok; // CSprite2d::DrawBarChart, in CHud::DrawHealth
        ok = WeaponIconLayout::Available && ok; // (the stars and the timers use the same limit as the rows above them)
        if (!ok)
        {
            WFP::AppendLog("Hud.ixx: the compact health bar could not be set up\r\n");
            return;
        }
        for (const auto& operand : operands)
            WeaponIconLayout::Redirect(operand.instruction, operand.opcode, operand.original, operand.value);
        hbDrawHealth.fun = injector::MakeCALL(0x58EE9A, DrawHealth, true).get();
        hbDrawBreath.fun = injector::MakeCALL(0x58F131, DrawBreath, true).get();
        hbDrawBarChart.fun = injector::MakeCALL(0x589395, DrawBarChart, true).get();

        // Without all of the second player's places the setting stands aside while there are two
        bool second = true;
        for (const auto& operand : secondOperands)
            second = WeaponIconLayout::Matches(operand.instruction, operand.opcode, operand.original) && second;
        second = CallsFunction(0x58EF0D, 0x589270) && second; // CHud::DrawHealth, for the second player
        second = CallsFunction(0x58F1AD, 0x589190) && second; // CHud::DrawBreath, for the second player
        if (second)
        {
            for (const auto& operand : secondOperands)
                WeaponIconLayout::Redirect(operand.instruction, operand.opcode, operand.original, operand.value);
            injector::MakeCALL(0x58EF0D, DrawHealth, true);
            injector::MakeCALL(0x58F1AD, DrawBreath, true);
            SecondAvailable = true;
        }
        else
            WFP::AppendLog("Hud.ixx: the compact health bar is for a single player only here\r\n");
        // MAIN.ExtraHealthColor. The border's two multiplications are followed to wherever they read from
        if (CallsFunction(0x5892E0, 0x559AF0)    // CStats::GetFatAndMuscleModifier, in CHud::DrawHealth
            && CallsFunction(0x7286F3, 0x727B60) // CSprite2d::DrawRect, in CSprite2d::DrawBarChart
            && injector::ReadMemory<uint16_t>(0x7288F5, true) == 0x0DD8 && injector::ReadMemory<uint16_t>(0x728864, true) == 0x0DD8)
        {
            GetStatModifier = reinterpret_cast<decltype(GetStatModifier)>(0x559AF0);
            DrawRectangle = reinterpret_cast<decltype(DrawRectangle)>(0x727B60);
            BorderScaleX = injector::ReadMemory<const float*>(0x7288F5 + 2, true);
            BorderScaleY = injector::ReadMemory<const float*>(0x728864 + 2, true);
            ExtraAvailable = true;
        }
        else
            WFP::AppendLog("Hud.ixx: the extra health color could not be set up\r\n");
        Available = true;
        Apply();
        OnSettingChange("MAIN.CompactHealthBar", []() { Apply(); });
        OnSettingChange("MAIN.ExtraHealthColor", []() { Apply(); });
        OnSettingChange("MAIN.ExtraHealthColorRGB", []() { Apply(); });
    }
}

template<size_t Index, bool Left>
void __cdecl DrawHudElement()
{
    HudDrawScope scope(Left ? -fWidescreenHudOffset : fWidescreenHudOffset);
    if constexpr (Index == 0)
        CompactHealth::Begin();
    HudDrawHooks[Index].unsafe_ccall();
    if constexpr (Index == 0)
        CompactHealth::End();
}

// CHud::DrawPlayerInfo draws each player's weapon icon and ammo with CHud::DrawWeaponIcon and CHud::DrawAmmo. With two
// players on one screen it places the second's without the screen's scale (they are under the first's only at 640x448,
// elsewhere on top of the second's health bar), and New 2 Player Deluxe places them itself. The two functions are hooked
// at their entries, so whoever draws the second player's, they go in the first's column, on the second's own row
namespace WeaponColumn
{
    int IconX = 0, AmmoX = 0; // where the first player's went

    const void* PedOf(int player) { return *reinterpret_cast<void**>(0xB7CD98 + player * 0x190); }
    int Focus() { return *reinterpret_cast<uint8_t*>(0xB7CD74); } // CWorld::PlayerInFocus

    // With one screen for both players: in a split screen each is drawn on his own screen, as the player in focus
    bool IsSecond(const void* ped) { return ped && Focus() == 0 && ped == PedOf(1); }

    // The second player's row, `below` HUD units under the icon's top, worked out as the game does
    int SecondRow(float below)
    {
        const auto GetYPosBasedOnHealth = reinterpret_cast<float(__cdecl*)(uint8_t, float, int8_t)>(0x588B60);
        const float y = (CompactHealth::SecondIconPos + below) * static_cast<float>(RsGlobal->height) * fHUDHeightTR;
        return static_cast<int>(GetYPosBasedOnHealth(0, y, 12));
    }

    // The icon is a sprite at a pixel position, not drawn through the HUD's offset: the offset moves the position instead
    // (the fist's picture too, so it isn't moved twice)
    SafetyHookInline shDrawWeaponIcon = {};
    void __cdecl DrawWeaponIcon(void* ped, int x, int y, float alpha)
    {
        WeaponIconLayout::Update(ped);
        if (IsSecond(ped) && IconX)
        {
            x = IconX;
            y = SecondRow(0.0f);
        }
        else if (ped == PedOf(Focus()))
            IconX = x;
        const float offset = g_drawOffsetX;
        g_drawOffsetX = 0.0f;
        shDrawWeaponIcon.unsafe_ccall(ped, x + int(std::lround(offset)), y, alpha);
        g_drawOffsetX = offset;
    }

    SafetyHookInline shDrawAmmo = {};
    void __cdecl DrawAmmo(void* ped, int x, int y, float alpha)
    {
        if (IsSecond(ped) && AmmoX)
        {
            x = AmmoX;
            y = SecondRow(WeaponIconLayout::AmmoOffset[1]);
        }
        else if (ped == PedOf(Focus()))
            AmmoX = x;
        shDrawAmmo.unsafe_ccall(ped, x, y, alpha);
    }

    void Install()
    {
        // The functions' first instructions, or the jump of a mod that hooked them before
        const auto entry = [](uintptr_t function, uint8_t first)
        {
            const auto byte = injector::ReadMemory<uint8_t>(function, true);
            return byte == first || byte == 0xE9;
        };
        if (entry(0x58D7D0, 0xA1) && entry(0x5893B0, 0x53))
        {
            shDrawWeaponIcon = safetyhook::create_inline(0x58D7D0, DrawWeaponIcon);
            shDrawAmmo = safetyhook::create_inline(0x5893B0, DrawAmmo);
        }
        if (!shDrawWeaponIcon || !shDrawAmmo)
            WFP::AppendLog("Hud.ixx: the weapon icons could not be set up\r\n");
    }
}

injector::hook_back<void(__cdecl*)()> hbDrawTripSkip;
void __cdecl DrawTripSkip()
{
    HudDrawScope scope(-fWidescreenHudOffset);
    hbDrawTripSkip.fun();
}

struct ScriptMenu
{
    uint8_t unused[0x40];
    uint8_t type;
    uint8_t unused2[0x3B5];
    uint8_t rows, columns;
    bool interactive[4];
    float columnWidth[4];
    CVector2D position;
    bool background;
    int8_t selectedRow, acceptedRow;
};
static_assert(sizeof(ScriptMenu) == 0x418);
static_assert(offsetof(ScriptMenu, position) == 0x40C);
GameRef<std::array<ScriptMenu*, 2>> ScriptMenus;
GameRef<std::array<bool, 2>> ScriptMenusInUse;
std::array<SafetyHookInline, 2> ScriptMenuDrawHooks;
// The width of the black background the game draws for a standard panel (0x580E00): its columns, and a margin that is a
// share of the screen width. The two scales of that margin are the operands the game's code has now, which Frontend may
// have replaced
static float GetScriptPanelWidth(const ScriptMenu& panel)
{
    // (`fmul dword ptr [address]`: where another mod has changed the instruction, the game's own value is used)
    const auto operand = [](uintptr_t instruction, float original)
    {
        const auto bytes = reinterpret_cast<const uint8_t*>(instruction);
        return bytes[0] == 0xD8 && bytes[1] == 0x0D ? **reinterpret_cast<const float* const*>(instruction + 2) : original;
    };
    float width = 0.0f;
    for (size_t column = 0; column < std::min<size_t>(panel.columns, 4); ++column)
        width += panel.columnWidth[column];
    return width + SCREEN_WIDTH * operand(0x580F16, 1.0f / 640.0f) * operand(0x580F1C, 20.0f);
}

// A standard panel with a background that stands in the middle of the screen, as the schools' results do: the script
// puts such a panel's left edge where the whole of it comes out a little off the middle, while the medal and the titles
// above it are centered. Only a panel that is nearly centered is moved (by a few units): side by side tables are not
static bool IsCenteredPanel(const ScriptMenu& panel, float scaleX)
{
    if (panel.type != 0 || !panel.background || panel.columns == 0 || panel.rows == 0)
        return false;
    const float left = panel.position.x / scaleX;
    const float middle = left + GetScriptPanelWidth(panel) / scaleX * 0.5f;
    return std::abs(middle - 320.0f) <= 45.0f;
}

template<size_t Index>
void __cdecl DisplayScriptMenu(uint8_t id, uint8_t bright)
{
    CDraw::SyncAspectRatio("CMenuSystem::Display");
    auto panel = id < 2 ? (*ScriptMenus)[id] : nullptr;
    float offset = -fWidescreenHudOffset43;
    if (panel && !FrontendMenuManager->m_bDrawingMap)
    {
        // Stock shop/gym panels start at 29/31. Result tables are centered on the screen, as the medal and the titles
        // above them are: the script puts their left edge where the whole panel does not come out in the middle
        const float x = panel->position.x / SCREEN_SCALE_X(1.0f);
        if (x < 160.0f) offset = GetScriptLeftOffset();
        else if (x > 480.0f) offset = -2.0f * fWidescreenHudOffset43 + fWidescreenHudOffset;
        else if (IsCenteredPanel(*panel, SCREEN_SCALE_X(1.0f))) offset = (SCREEN_WIDTH - GetScriptPanelWidth(*panel)) * 0.5f - panel->position.x;
        if (TraceEnabled())
        {
            // What the panel is, once for each change of its place or of the offset
            static float lastLeft = -1.0f, lastOffset = -1.0f;
            static int lines = 0;
            if (lines < 24 && (lastLeft != x || lastOffset != offset))
            {
                ++lines;
                lastLeft = x;
                lastOffset = offset;
                char line[320];
                snprintf(line, sizeof(line), "panel %u: type %u, %u columns x %u rows, interactive %d%d%d%d, background %d, left %.1f units, width %.1f px, offset %.1f px\r\n",
                    id, panel->type, panel->columns, panel->rows, panel->interactive[0], panel->interactive[1], panel->interactive[2], panel->interactive[3],
                    panel->background, x, GetScriptPanelWidth(*panel), offset);
                TraceLine(line);
            }
        }
    }
    else if (FrontendMenuManager->m_bDrawingMap)
        offset = 0.0f;
    CFont::DrawFonts();
    const float originalX = panel ? panel->position.x : 0.0f;
    if (panel) panel->position.x = originalX + offset;
    ScriptMenuDrawHooks[Index].unsafe_ccall(id, bright);
    CFont::DrawFonts();
    if (panel) panel->position.x = originalX;
}

float MenuContentOffsetX()
{
    if (MenuCanvas::Depth && !MenuCanvas::Suspensions)
        return (SCREEN_WIDTH - SCREEN_WIDTH * DEFAULT_ASPECT_RATIO / MenuCanvas::GetCurrentAspectRatio()) * 0.5f;
    return -fWidescreenHudOffset43;
}

SafetyHookInline shPrintRadioStationList = {};
void __fastcall PrintRadioStationList(void* MenuManager, void* edx)
{
    HudDrawScope scope(MenuContentOffsetX());
    shPrintRadioStationList.unsafe_fastcall(MenuManager, edx);
}

injector::hook_back<void(__cdecl*)(CRect*, uint8_t*)> hbDrawRect;
void __cdecl DrawRect(CRect* rect, uint8_t* rgbaColor)
{
    CRect copy = *rect;
    hbDrawRect.fun(&copy, rgbaColor);
}

SafetyHookInline shPrintStats = {};
void __fastcall PrintStats(CMenuManager* menu, void* edx)
{
    HudDrawScope scope(MenuContentOffsetX());
    shPrintStats.unsafe_fastcall(menu, edx);
}

SafetyHookInline shPrintBriefs = {};
void __fastcall PrintBriefs(CMenuManager* menu, void* edx)
{
    HudDrawScope scope(MenuContentOffsetX());
    shPrintBriefs.unsafe_fastcall(menu, edx);
}

// CHud::Draw runs once for each screen a mod such as New 2 Player Deluxe draws, with that screen's size: what the HUD is
// made from follows it first
SafetyHookInline shDrawHud = {};
void __cdecl DrawHud()
{
    CDraw::SyncAspectRatio("CHud::Draw");
    shDrawHud.unsafe_ccall();
}

class Hud
{
public:
    Hud()
    {
        WFP::onGameInitEvent() += WFP_HERE | []()
        {
            auto pattern = hook::pattern("E8 ? ? ? ? A0 ? ? ? ? 84 C0 74 ? A0 ? ? ? ? 84 C0 75 ? E8 ? ? ? ? E8 ? ? ? ? E8 ? ? ? ? E8");
            CFont::DrawFonts = (decltype(CFont::DrawFonts))injector::GetBranchDestination(pattern.get_first(0)).as_int();

            // CHud::DrawScriptText (0x58C080): called after the fade (0x58D552) and by CHud::Draw (0x58FCE4)
            pattern = hook::pattern("E8 ? ? ? ? 83 C4 ? A0 ? ? ? ? 84 C0 75 ? E8");
            const auto scriptTextRoutes = CallRoutes(reinterpret_cast<uintptr_t>(pattern.get_first()), { 0x58D552, 0x58FCE4 }, 0x58C080);
            static void (__cdecl* const scriptTextDetours[CHud::DrawScriptTextRoutes])(char) = { CHud::DrawScriptText<0>, CHud::DrawScriptText<1>, CHud::DrawScriptText<2> };
            for (size_t i = 0; i < scriptTextRoutes.size() && i < CHud::DrawScriptTextRoutes; ++i)
            {
                try
                {
                    CHud::shDrawScriptText[i] = safetyhook::create_inline(scriptTextRoutes[i], scriptTextDetours[i]);
                }
                catch (...)
                {
                    char line[120];
                    snprintf(line, sizeof(line), "Hud.ixx: no hook could be made at 0x%X\r\n", static_cast<unsigned>(scriptTextRoutes[i]));
                    WFP::AppendLog(line);
                }
            }

            pattern = hook::pattern("E8 ? ? ? ? EB ? 8B CD E8 ? ? ? ? EB");
            shPrintRadioStationList = safetyhook::create_inline(injector::GetBranchDestination(pattern.get_first()).as_int(), PrintRadioStationList);

            pattern = hook::pattern("E8 ? ? ? ? 84 DB 0F 84 ? ? ? ? 8A 85");
            shPrintStats = safetyhook::create_inline(injector::GetBranchDestination(pattern.get_first()).as_int(), PrintStats);

            pattern = hook::pattern("E8 ? ? ? ? EB ? 8B CD E8 ? ? ? ? 84 DB");
            shPrintBriefs = safetyhook::create_inline(injector::GetBranchDestination(pattern.get_first()).as_int(), PrintBriefs);

            // Render2dStuff's call to CHud::Draw
            // (only where it is found: the rest of the HUD does not depend on it)
            pattern = hook::pattern("B9 ? ? ? ? E8 ? ? ? ? E8 ? ? ? ? E8 ? ? ? ? B9 88 17 BA 00");
            if (!pattern.empty())
                shDrawHud = safetyhook::create_inline(injector::GetBranchDestination(pattern.get_first(10)).as_int(), DrawHud);

            pattern = hook::pattern("E8 ? ? ? ? 83 C4 ? 8B 7C 24 ? 85 FF 0F 84 ? ? ? ? ? ? ? 0F 84");
            hbDrawRect.fun = injector::MakeCALL(pattern.get_first(), DrawRect, true).get();

            ScriptTexts.SetAddress(reinterpret_cast<std::array<ScriptText, 96>*>(0xA913E8));
            ScriptRectangles.SetAddress(reinterpret_cast<std::array<ScriptRectangle, 128>*>(0xA92D68));
            ScriptTextCount.SetAddress(reinterpret_cast<uint16_t*>(0xA44B68));
            ScriptRectangleCount.SetAddress(reinterpret_cast<uint16_t*>(0xA44B5C));
            // Read the live operand: Frontend may replace this scale at startup.
            HelpTextScaleX.SetAddress(0x58BFFC + 2);
            ScriptMenus.SetAddress(0xBA82D8);
            ScriptMenusInUse.SetAddress(0xBA82E0);

            // Menu opcodes store pixel coordinates. Keep already-open panels at
            // their original script positions when switching resolution.
            static int menuScreenHeight = RsGlobal->height;
            onResChange() += [](int Width, int Height)
            {
                if (menuScreenHeight > 0 && menuScreenHeight != Height)
                {
                    const float scale = static_cast<float>(Height) / menuScreenHeight;
                    for (size_t i = 0; i < ScriptMenus->size(); ++i)
                    {
                        if (!(*ScriptMenusInUse)[i] || !(*ScriptMenus)[i]) continue;
                        auto& menu = *(*ScriptMenus)[i];
                        menu.position.x *= scale;
                        menu.position.y *= scale;
                        const size_t columns = menu.type == 1 ? 1 : std::min<size_t>(menu.columns, 4);
                        for (size_t column = 0; column < columns; ++column) menu.columnWidth[column] *= scale;
                    }
                }
                menuScreenHeight = Height;
            };

            // Process inlines ProcessOneCommand. Hook the native handlers:
            // CLEO replaces every dispatch-table entry with a shared wrapper,
            // so the live table cannot be used to find these function entries.
            ScriptCommandHooks[8] = safetyhook::create_inline(0x481300, ProcessScriptCommand<8>);
            ScriptCommandHooks[9] = safetyhook::create_inline(0x483BD0, ProcessScriptCommand<9>);
            ScriptCommandHooks[11] = safetyhook::create_inline(0x48A320, ProcessScriptCommand<11>);
            ScriptCommandHooks[13] = safetyhook::create_inline(0x48CDD0, ProcessScriptCommand<13>);
            ScriptCommandHooks[18] = safetyhook::create_inline(0x46D050, ProcessScriptCommand<18>);
            ScriptCommandHooks[20] = safetyhook::create_inline(0x472310, ProcessScriptCommand<20>);
            ScriptCommandHooks[21] = safetyhook::create_inline(0x470A90, ProcessScriptCommand<21>);
            ScriptCommandHooks[22] = safetyhook::create_inline(0x474900, ProcessScriptCommand<22>);
            ScriptCommandHooks[23] = safetyhook::create_inline(0x4762D0, ProcessScriptCommand<23>);
            bScriptShadowToOutline = FixSettings().Int("MISC.ReplaceTextShadowWithOutline") != 0;
            GetStringWidth = reinterpret_cast<decltype(GetStringWidth)>(0x71A0E0);
            hbGetScriptLetterSize.fun = injector::MakeCALL(0x71A1DF, GetScriptLetterSize, true).get();
            ScriptTextDictionary = injector::ReadMemory<void*>(0x58C1AE + 1, true);
            GetScriptString = (decltype(GetScriptString))injector::GetBranchDestination(0x58C1B3).as_int();
            InsertScriptNumbers = (decltype(InsertScriptNumbers))injector::GetBranchDestination(0x58C1CE).as_int();

            // Scope each element independently, including its buffered text.
            pattern = hook::pattern("81 EC A0 01 00 00 0F B6 05 ? ? ? ? 69 C0 90 01 00 00");
            HudDrawHooks[0] = safetyhook::create_inline(pattern.get_first(), DrawHudElement<0, false>);
            WeaponColumn::Install();
            // The three maximum health comparisons (CHud::GetYPosBasedOnHealth, the timers, the wanted stars) and the
            // two places that put the ammo below the icon's top
            {
                bool ok = true;
                for (uintptr_t compare : { 0x588B7E, 0x58B46A, 0x58DE18 })
                    ok = WeaponIconLayout::Redirect(compare, 0x1DD8, 0x866BB4, &WeaponIconLayout::HealthLimit) && ok;
                ok = WeaponIconLayout::Redirect(0x58F9E4, 0x0DD8, 0x866C78, &WeaponIconLayout::AmmoOffset[0]) && ok;
                ok = WeaponIconLayout::Redirect(0x58FA71, 0x0DD8, 0x866C78, &WeaponIconLayout::AmmoOffset[1]) && ok;
                if (ok)
                {
                    WeaponIconLayout::Available = true;
                    WeaponIconLayout::Apply();
                    OnSettingChange("MAIN.KeepMoneyAndWantedInPlace", []() { WeaponIconLayout::Apply(); });
                    OnSettingChange("MAIN.ProportionalWeaponIcon", []() { WeaponIconLayout::Apply(); });
                }
                else
                    WFP::AppendLog("Hud.ixx: the weapon icon layout could not be set up\r\n");
                CompactHealth::Install();
            }
            pattern = hook::pattern("A1 ? ? ? ? 83 EC 34 83 F8 01 0F 84 ? ? ? ? 83 F8 02");
            HudDrawHooks[1] = safetyhook::create_inline(pattern.get_first(), DrawHudElement<1, true>);
            pattern = hook::pattern("A0 ? ? ? ? 83 EC 28 3C 01 0F 84 ? ? ? ? A0");
            HudDrawHooks[2] = safetyhook::create_inline(pattern.get_first(), DrawHudElement<2, true>);
            pattern = hook::pattern("A0 ? ? ? ? 83 EC 18 84 C0 53 55 56 57 0F 84");
            HudDrawHooks[3] = safetyhook::create_inline(pattern.get_first(), DrawHudElement<3, true>);
            pattern = hook::pattern("51 8B 15 ? ? ? ? 57 33 FF 3B D7 0F 84 ? ? ? ? A1");
            HudDrawHooks[4] = safetyhook::create_inline(pattern.get_first(), DrawHudElement<4, false>);
            pattern = hook::pattern("51 8B 15 ? ? ? ? 57 33 FF 3B D7 75 1B 89 3D");
            HudDrawHooks[5] = safetyhook::create_inline(pattern.get_first(), DrawHudElement<5, false>);
            pattern = hook::pattern("A0 ? ? ? ? 81 EC F0 00 00 00 84 C0 74 0D A0");
            HudDrawHooks[6] = safetyhook::create_inline(pattern.get_first(), DrawHudElement<6, false>);
            // SkyUI replaces DrawTripSkip's entry. Hook its caller instead,
            // preserving the live callee without requiring the original prologue.
            pattern = hook::pattern("E8 ? ? ? ? A0 ? ? ? ? 84 C0 75 ? 6A 00 6A 00 6A 01 68 ? ? ? ? B9 ? ? ? ? E8 ? ? ? ? 50 E8");
            hbDrawTripSkip.fun = injector::MakeCALL(pattern.get_first(), DrawTripSkip, true).get();

            // Locate both renderers through the dispatcher. Mods such as SkyUI
            // replace their entries, but the live call targets can still be chained.
            pattern = hook::pattern("8B 4C 24 10 6A 00 51 E8 ? ? ? ? 8A 0D ? ? ? ? 83 C4 08 FE C3 46 83 C7 04 80 FB 02");
            ScriptMenuDrawHooks[0] = safetyhook::create_inline(injector::GetBranchDestination(pattern.get_first(7)).as_int(), DisplayScriptMenu<0>);
            pattern = hook::pattern("8B 44 24 10 6A 00 50 E8 ? ? ? ? EB ? 8B 4C 24 10 6A 00 51 E8");
            ScriptMenuDrawHooks[1] = safetyhook::create_inline(injector::GetBranchDestination(pattern.get_first(7)).as_int(), DisplayScriptMenu<1>);
        };
    }
} Hud;
