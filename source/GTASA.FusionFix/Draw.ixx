module;

#include <stdafx.h>
#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <vector>
#include "common.h"
#include "FixSettings.hpp"

export module Draw;

import Skeleton;
import CutsceneMgr;
import Camera;
import Timer;

template<typename... Args>
class ResChange : public WFP::Event<Args...>
{
public:
    using WFP::Event<Args...>::Event;
};

export __declspec(noinline) ResChange<int, int>& onResChange()
{
    static ResChange<int, int> ResChangeEvent;
    return ResChangeEvent;
}

std::optional<float> fHudAspectRatioConstraint;
int lastScreenWidth = 0;
int lastScreenHeight = 0;
export float fWidescreenHudOffset = 0.0f;
export float fMenuAspectRatio = 0.0f;

// current cutscene camera zoom (tan-space): CDraw::SetFOV sets it from the screen's aspect ratio every time the
// camera sets the field of view, so the zoom is always that of the frame being rendered
export float g_cutsceneCameraZoom = 1.0f;
export float fWidescreenHudOffset43 = 0.0f;

// Set by Sprite2d, which has the settings and the borders' state: whether the top and bottom cutscene borders are
// switched on, and what to do once the camera has set the frame's field of view
export bool (*g_letterboxOn)() = nullptr;
export void (*g_onCameraFOV)() = nullptr;

// vanilla 4:3 cutscene window geometry (22px top / 14px bottom border insets)
export inline constexpr float VANILLA_WINDOW_FRACTION = 0.7f + 8.0f / 480.0f;
// vanilla content window sits this many px above the screen center at 4:3
export inline constexpr float VANILLA_CENTER_FUDGE_Y = 18.0f;
// minimum visible top border (fraction of the bottom border height) in letterbox mode
export inline constexpr float MIN_TOP_BAR_BOTTOM_RATIO = 0.2f;

// where a cutscene's subtitles start, above the screen's bottom edge (CHud::DrawSubtitles: 80 of 448)
export inline constexpr float CUTSCENE_SUBTITLE_TOP = 80.0f / 448.0f;

// The game's own 4:3 picture (CCamera::GetScreenRect): 30% of the screen's height goes to the borders, and the picture
// is moved up, which takes 22/448 off the top border and adds 14/448 to the bottom one
constexpr float GAME_TOP_BORDER = 0.15f - 22.0f / 448.0f;
constexpr float GAME_BOTTOM_BORDER = 0.15f + 14.0f / 448.0f;
constexpr float GAME_PICTURE_HEIGHT = 1.0f - GAME_TOP_BORDER - GAME_BOTTOM_BORDER;
constexpr float GAME_PICTURE_ASPECT = DEFAULT_ASPECT_RATIO / GAME_PICTURE_HEIGHT; // 1.86

// The middle of that picture is above the camera's axis: by this much, per unit of the tangent of half the camera's
// horizontal field of view
export inline constexpr float GAME_PICTURE_CENTER =
    (0.5f - GAME_TOP_BORDER - GAME_PICTURE_HEIGHT * 0.5f) * 2.0f / DEFAULT_ASPECT_RATIO;

// The cinema shape, that of Red Dead Redemption 2's cinematics
export inline constexpr float FILM_ASPECT_RATIO = 2.35f;

// From the settings, read with the camera's below: the shape of the picture on wider screens (the game's own or
// FILM_ASPECT_RATIO, MAIN.CutsceneBordersShape), and whether the view eases into and out of cutscenes
// (MAIN.SmoothCutsceneFOV)
float fPictureAspectRatio = GAME_PICTURE_ASPECT;
bool bSmoothCutsceneFOV = true;

// A cutscene's (or scripted shot's) layout on a screen
export struct CutsceneLayout
{
    float zoom = 1.0f;                  // of the camera's view (tan-space), 1 = the game's horizontal field of view
    float top = 0.0f, bottom = 0.0f;    // borders, in fractions of the screen's height
    float side = 0.0f;                  // each side border, in fractions of the screen's width
    bool centred = false;               // equal borders, with the game's picture framed in the screen's middle
};

// It follows from the screen's aspect ratio and the borders setting alone, and both the camera and the border drawing
// (Sprite2d) take it from here. The camera asks for it as it sets the field of view: the border drawing runs after the
// scene is rendered, so reading what it left from the previous frame gave the first frame with the borders switched on
// (a mission's camera shot, say) the wrong zoom, and the picture jumped when the right one arrived a frame later.
export CutsceneLayout CalculateCutsceneLayout(float screenAspect)
{
    CutsceneLayout layout;
    const float contentAspect = DEFAULT_ASPECT_RATIO / VANILLA_WINDOW_FRACTION;

    if (screenAspect > contentAspect)
    {
        // Pillarbox
        layout.zoom = VANILLA_WINDOW_FRACTION * screenAspect / DEFAULT_ASPECT_RATIO;
        layout.side = (1.0f - contentAspect / screenAspect) * 0.5f;
    }
    else
    {
        // Letterbox
        const float contentFractionTarget = screenAspect / contentAspect;
        layout.zoom = std::max(1.0f,
            contentFractionTarget + 1.5f * VANILLA_CENTER_FUDGE_Y * screenAspect / 480.0f
                * (1.0f + MIN_TOP_BAR_BOTTOM_RATIO) / (1.0f - MIN_TOP_BAR_BOTTOM_RATIO));
        const float contentFraction = screenAspect / contentAspect / layout.zoom;
        const float windowCenter = 0.5f - 0.75f * VANILLA_CENTER_FUDGE_Y * screenAspect / (480.0f * layout.zoom);
        layout.top = std::max(windowCenter - contentFraction * 0.5f, 0.0f);
        layout.bottom = std::max(1.0f - windowCenter - contentFraction * 0.5f, 0.0f);
    }

    // Squarer screens (4:3, 5:4) have the subtitles inside the game's bottom border and stay like that. Where they
    // would sit above it instead, the borders are equal, with the same picture on every such screen, in one of two
    // shapes: the game's own (1.86:1), which shows what the game was made to show, or 2.35:1, which keeps the game's
    // whole height and shows more at the sides (26%).
    if (layout.bottom < CUTSCENE_SUBTITLE_TOP - 0.01f && g_letterboxOn && g_letterboxOn())
    {
        layout.centred = true;
        layout.zoom = fPictureAspectRatio / GAME_PICTURE_ASPECT * std::max(1.0f, screenAspect / fPictureAspectRatio);
        layout.top = layout.bottom = std::max(1.0f - screenAspect / fPictureAspectRatio, 0.0f) * 0.5f;
        layout.side = std::max(1.0f - fPictureAspectRatio / screenAspect, 0.0f) * 0.5f;
    }
    return layout;
}

static float GetConstraintOffset(const std::optional<float>& constraint, float autoOffset)
{
    if (!constraint.has_value())
        return autoOffset;
    const float value = constraint.value();
    if (value < 0.0f || value > (32.0f / 9.0f))
        return value;
    const float aspect = ClampHudAspectRatio(value, SCREEN_WIDTH / SCREEN_HEIGHT);
    return CalculateWidescreenOffset(SCREEN_HEIGHT * aspect, SCREEN_HEIGHT, SCREEN_WIDTH, SCREEN_HEIGHT, 0.0, true);
}

// The game switches between the gameplay view and the one of a cutscene or scripted shot (widescreen) from one frame to
// the next. Where the camera holds still or moves on smoothly, the view eases from one to the other; where it jumps to
// another shot there is nothing to ease, and the new view is there at once
namespace SceneBlend
{
    constexpr float Seconds = 0.35f;        // as long as the borders take
    constexpr uint32_t CutWindowMs = 100;   // a jump this shortly before the switch belongs to it
    constexpr uint32_t ViewButtonMs = 500;  // the view changed by the player (V) is not another shot

    float amount = 0.0f;                    // 0 the gameplay view, 1 the cutscene's, linear in time
    uint32_t lastMs = 0, cutMs = 0, viewButtonMs = 0;
    CVector position(0.0f, 0.0f, 0.0f), forward(0.0f, 1.0f, 0.0f);
    float speed = 0.0f, turnRate = 0.0f;    // of the camera, per second
    int mode = MODE_NONE;
    uint32_t carZoom = 0, pedZoom = 0;

    // A camera the player steers can swing quickly by itself
    bool IsSteered(int cameraMode)
    {
        switch (cameraMode)
        {
        case MODE_BEHINDCAR: case MODE_FOLLOWPED: case MODE_AIMING: case MODE_SNIPER: case MODE_ROCKETLAUNCHER:
        case MODE_1STPERSON: case MODE_CAM_ON_A_STRING: case MODE_BEHINDBOAT: case MODE_M16_1STPERSON:
        case MODE_HELICANNON_1STPERSON: case MODE_CAMERA: case MODE_ROCKETLAUNCHER_HS: case MODE_AIMWEAPON:
        case MODE_AIMWEAPON_FROMCAR: case MODE_AIMWEAPON_ATTACHED:
            return true;
        }
        return false;
    }

    // Whether the camera is at another shot than on the last frame instead of having moved there: further away or
    // turned more than the way it was moving accounts for
    bool CameraCut(const CCamera& camera, uint32_t now, float dt)
    {
        const CMatrix& matrix = *reinterpret_cast<const CMatrix*>(reinterpret_cast<const uint8_t*>(&camera) + 0x974); // m_mCameraMatrix
        const CVector newPosition = matrix.GetPosition(), newForward = matrix.GetForward();
        const int newMode = camera.m_aCams[std::min<int>(camera.m_nActiveCam, 2)].Mode;
        if (camera.m_nCarZoom != carZoom || camera.m_nPedZoom != pedZoom)
            viewButtonMs = now;

        const float moved = Distance(position, newPosition);
        const float turned = std::acos(std::clamp(DotProduct(forward, newForward), -1.0f, 1.0f));
        const bool steered = newMode == mode && IsSteered(newMode);
        const float moveLimit = std::max(steered ? 6.0f : 1.0f, speed * dt * 3.0f + 0.5f);
        const float turnLimit = std::max(DEGTORAD(steered ? 45.0f : 8.0f), turnRate * dt * 3.0f + DEGTORAD(4.0f));
        const bool cut = (moved > moveLimit || turned > turnLimit) && now - viewButtonMs > ViewButtonMs;

        position = newPosition;
        forward = newForward;
        speed = moved / dt;
        turnRate = turned / dt;
        mode = newMode;
        carZoom = camera.m_nCarZoom;
        pedZoom = camera.m_nPedZoom;
        return cut;
    }

    // As the camera sets the field of view: its matrix is made, and not yet tilted (Sprite2d)
    void Update(bool scene)
    {
        const uint32_t now = CTimer::m_snTimeInMilliseconds;
        if (lastMs && now == lastMs)
            return; // once a frame: a second view of the same frame (split screen) changes nothing
        const bool first = !lastMs;
        const float dt = std::clamp((now - lastMs) / 1000.0f, 0.001f, 0.1f);
        lastMs = now;

        const CCamera& camera = TheCamera.get();
        if (CameraCut(camera, now, dt) || first)
            cutMs = now;

        // A screen that is all but black hides the switch as well as a jump does
        if (now - cutMs <= CutWindowMs || camera.m_fFadeAlpha > 200.0f)
            amount = scene ? 1.0f : 0.0f;
        else
            amount = std::clamp(amount + (scene ? dt : -dt) / Seconds, 0.0f, 1.0f);
    }

    // How far towards the cutscene view this frame is, 0 to 1
    float Amount(bool scene)
    {
        // Without the camera's calls (another mod sets the field of view by itself) there is nothing to blend with
        const uint32_t now = CTimer::m_snTimeInMilliseconds;
        if (!lastMs || now - lastMs > 200)
            return scene ? 1.0f : 0.0f;
        return amount * amount * (3.0f - 2.0f * amount);
    }
}

export class CDraw
{
private:
    static inline GameRef<float> ms_fFOV;
    static inline GameRef<float> ms_fNearClipZ;
    static inline GameRef<float> ms_fFarClipZ;
    static inline GameRef<float> ms_fAspectRatio;

    static inline float ms_fScaledFOV;
    static inline float ms_fScaledOf = -1.0f;   // the game's field of view that ms_fScaledFOV was made from
    static inline bool ms_bScaledForScene = false; // and whether for a cutscene or scripted shot
    static inline float ms_fSpriteScale = 1.0f;
public:
    static inline bool ms_bProperScaling = true;
    static inline bool ms_bFixRadar = true;
    static inline bool ms_bFixSprites = true;

    static void SetFOV(float fov);
    static void UpdateScaledFOV(float fov);
    static void CalculateAspectRatio();
    static float GetFOV() { return ms_fFOV; }
    // A cutscene or a scripted shot: the cameras get the cutscene correction, not the gameplay one
    static bool IsScene();
    // The field of view the cameras use, made again when what the game has now isn't what it was made from: another mod
    // set the game's field of view after CDraw::SetFOV (a driving camera), or the camera that set it last isn't the one
    // being drawn. In New 2 Player Deluxe's split screen a scripted cutscene kept a gameplay correction (player 2's
    // camera, most likely, at the same 70 degrees) and came out wider
    static float GetScaledFOV()
    {
        const float fov = ms_fFOV;
        if (fov != ms_fScaledOf || IsScene() != ms_bScaledForScene)
            UpdateScaledFOV(fov);
        return ms_fScaledFOV;
    }
    static float GetSpriteScale() { return ms_fSpriteScale; }

    static float FindAspectRatio();
    // What the HUD and the menus are made from (the offsets, the scales in the game's code) follows the screen's size.
    // The game tells it once per frame, but a mod that draws the game for several screens (New 2 Player Deluxe gives
    // each its own size) changes the size in between: whoever is about to draw asks for it to be made again here, which
    // does nothing while the size is the one it was made for. `where` names the caller in the trace (see Draw.ixx)
    static void SyncAspectRatio(const char* where);
    static float ConvertFOV(float fov);
    static float ConvertFOVforCutscene(float fov);
    static float ConvertFOVInverse(float fov);
    static float GetAspectRatio() { return ms_fAspectRatio; }
    static void SetAspectRatio(float ratio)
    {
        if (ms_fAspectRatio == ratio && lastScreenWidth == RsGlobal->width && lastScreenHeight == RsGlobal->height)
            return;

        ms_fAspectRatio = ratio;
        lastScreenWidth = RsGlobal->width;
        lastScreenHeight = RsGlobal->height;

        fWidescreenHudOffset43 = CalculateWidescreenOffset(SCREEN_HEIGHT * (4.0f / 3.0f), SCREEN_HEIGHT, SCREEN_WIDTH, SCREEN_HEIGHT, 0.0, true);

        fWidescreenHudOffset = GetConstraintOffset(fHudAspectRatioConstraint, 0.0f);

        onResChange().executeAll(RsGlobal->width, RsGlobal->height);
    }
    // Computes the HUD offsets again (a setting they depend on changed)
    static void Refresh()
    {
        auto ratio = ms_fAspectRatio;
        ms_fAspectRatio = 0.0f;
        SetAspectRatio(ratio);
    }
    static float ScaleY(float y);

    static void SetNearClipZ(float nearclip) { ms_fNearClipZ = nearclip; }
    static float GetNearClipZ(void) { return ms_fNearClipZ; }
    static void SetFarClipZ(float farclip) { ms_fFarClipZ = farclip; }
    static float GetFarClipZ(void) { return ms_fFarClipZ; }

    CDraw()
    {
        WFP::onInitEvent() += WFP_HERE | []()
        {
            auto pattern = hook::pattern("D9 05 ? ? ? ? 8B 15 ? ? ? ? D8 0D ? ? ? ? 68 AB AA AA 3F");
            ms_fFOV.SetAddress(*pattern.get_first<float*>(2));

            pattern = hook::pattern("D8 35 ? ? ? ? DE C9 D9 E8");
            ms_fAspectRatio.SetAddress(*pattern.get_first<float*>(2));

            pattern = hook::pattern("E8 ? ? ? ? 83 C4 ? 53 53 53 B9");
            static auto SetFOV = safetyhook::create_inline(injector::GetBranchDestination(pattern.get_first()).as_int(), CDraw::SetFOV);

            pattern = hook::pattern("E8 ? ? ? ? ? ? ? ? ? ? A1 ? ? ? ? ? ? 50 51");
            static auto CalculateAspectRatio = safetyhook::create_inline(injector::GetBranchDestination(pattern.get_first()).as_int(), CDraw::CalculateAspectRatio);

            pattern = hook::pattern("D8 1D ? ? ? ? DF E0 F6 C4 05 0F 8B ? ? ? ? D9 44 24 ? D8 64 24 ? D8 1D");
            ms_fNearClipZ.SetAddress(*pattern.get_first<float*>(2));

            pattern = hook::pattern("D8 1D ? ? ? ? DF E0 F6 C4 41 0F 84 ? ? ? ? D9 44 24 ? D8 8E");
            ms_fFarClipZ.SetAddress(*pattern.get_first<float*>(2));
        };
    }
} Draw;

export namespace MenuCanvas
{
    inline std::optional<float> Constraint;
    inline bool Enabled = false;
    inline bool Drawing = false;
    inline int PhysicalWidth = 0;
    inline int PhysicalMaximumWidth = 0;
    inline int Depth = 0;
    inline int Suspensions = 0;
    inline float Offset = 0.0f;

    __declspec(noinline) ResChange<int, int>& onLayoutChange()
    {
        static ResChange<int, int> event;
        return event;
    }

    int GetWidth(int width, int height)
    {
        if (!Enabled || !Constraint || height <= 0)
            return width;
        const float value = *Constraint;
        // Match the HUD option's ratio and legacy pixel-offset forms.
        const float result = value < 0.0f || value > 32.0f / 9.0f
            ? width + value * 2.0f
            : height * ClampHudAspectRatio(value, float(width) / height);
        const int minimum = std::min(width, int(std::lround(height * (4.0f / 3.0f))));
        int canvasWidth = int(std::lround(std::clamp(result, float(minimum), float(width))));
        // Native mouse positions are integers. Keep the inset integral too.
        if ((width - canvasWidth) & 1) ++canvasWidth;
        return canvasWidth;
    }

    // Frontend scaling may use a narrower canvas; 3D FOV always uses CDraw.
    float GetCurrentAspectRatio()
    {
        return fMenuAspectRatio != 0.0f ? fMenuAspectRatio : CDraw::GetAspectRatio();
    }

    float GetAspectRatio()
    {
        const int width = Depth && !Suspensions ? PhysicalWidth : RsGlobal->width;
        return float(GetWidth(width, RsGlobal->height)) / RsGlobal->height;
    }

    int GetMouseX(int x)
    {
        // Input remains relative to the menu canvas, including the empty space
        // beside it. Only the physical screen edges limit cursor movement.
        const int inset = int(Offset);
        return std::clamp(x, -inset, PhysicalWidth - inset);
    }

    void Apply()
    {
        PhysicalWidth = RsGlobal->width;
        PhysicalMaximumWidth = RsGlobal->maximumWidth;
        const int width = GetWidth(PhysicalWidth, RsGlobal->height);
        Offset = float(PhysicalWidth - width) * 0.5f;
        RsGlobal->width = width;
        RsGlobal->maximumWidth = width;
        fMenuAspectRatio = float(width) / RsGlobal->height;
        onLayoutChange().executeAll(width, RsGlobal->height);
    }

    void Restore()
    {
        RsGlobal->width = PhysicalWidth;
        RsGlobal->maximumWidth = PhysicalMaximumWidth;
        fMenuAspectRatio = 0.0f;
        onLayoutChange().executeAll(RsGlobal->width, RsGlobal->height);
    }

    class Scope
    {
        bool active;
        bool previousDrawing;
    public:
        explicit Scope(bool drawing = false, bool enabled = true) : active(Enabled && enabled), previousDrawing(Drawing)
        {
            if (!active) return;
            if (!Depth++) Apply();
            Drawing = drawing || Drawing;
        }
        ~Scope()
        {
            if (!active) return;
            Drawing = previousDrawing;
            if (!--Depth) Restore();
        }
        Scope(const Scope&) = delete;
        Scope& operator=(const Scope&) = delete;
    };

    // Backgrounds, OS cursor warps and renderer resets use the real viewport.
    // Apply again on return so a newly selected video mode is retained.
    class Suspend
    {
        bool active;
    public:
        Suspend() : active(Depth != 0)
        {
            if (active && !Suspensions++) Restore();
        }
        ~Suspend()
        {
            if (active && !--Suspensions) Apply();
        }
        Suspend(const Suspend&) = delete;
        Suspend& operator=(const Suspend&) = delete;
    };
}

float CDraw::FindAspectRatio()
{
    return SCREEN_WIDTH / SCREEN_HEIGHT;
}

// An empty GTASA.FusionFix.trace file next to the plugin turns on GTASA.FusionFix.trace.log: the first screen sizes the
// fix is asked to follow, and who noticed (a diagnostic for mods that draw several screens; without the file nothing
// is written)
export bool TraceEnabled()
{
    static const bool enabled = []()
    {
        char path[MAX_PATH];
        return WFP::LogPath(path, ".trace") && GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES;
    }();
    return enabled;
}

export void TraceLine(const char* line)
{
    static int lines = 0;
    if (!TraceEnabled() || lines >= 400)
        return;
    if (!lines++)
        WFP::RemoveLog(".trace.log");
    WFP::AppendLog(line, ".trace.log");
}

// Where the calls to one of the game's functions go now. A mod that wraps the game's function (New 2 Player Deluxe) puts its
// own in some of the calls and hooks the game's own for the others, so a hook on what one call reaches misses the rest:
// every address here needs one. `found` is where the pattern for the first call matched; the call sites and the function
// are those of version 1.0 of the executable, and with another executable only the call that was found is followed.
export std::vector<uintptr_t> CallRoutes(uintptr_t found, std::initializer_list<uintptr_t> callSites, uintptr_t gameFunction)
{
    std::vector<uintptr_t> routes;
    const auto add = [&routes](uintptr_t target)
    {
        if (target && std::find(routes.begin(), routes.end(), target) == routes.end())
            routes.push_back(target);
    };
    const auto destination = [](uintptr_t site)
    {
        return static_cast<uintptr_t>(static_cast<uint32_t>(injector::GetBranchDestination(reinterpret_cast<void*>(site)).as_int()));
    };
    if (callSites.size() == 0 || found != *callSites.begin())
    {
        add(destination(found));
        return routes;
    }
    // The call the pattern found comes first, so that a hook on it keeps the place it had
    for (const auto site : callSites)
        if (*reinterpret_cast<const uint8_t*>(site) == 0xE8)
            add(destination(site));
    add(gameFunction);
    return routes;
}

static void TraceScreenChange(const char* where, float before)
{
    // (a mod that draws two screens changes the size twice a frame: the first sixty are enough)
    static int lines = 0;
    if (!TraceEnabled() || lines >= 60)
        return;
    ++lines;
    char line[256];
    snprintf(line, sizeof(line), "%s: screen %dx%d, ratio %.4f (was %.4f), HUD offsets now %.1f / %.1f\r\n",
        where ? where : "?", RsGlobal->width, RsGlobal->height, CDraw::GetAspectRatio(), before, fWidescreenHudOffset43, fWidescreenHudOffset);
    TraceLine(line);
}

void CDraw::SyncAspectRatio(const char* where)
{
    // The menu canvas narrows the size on purpose and keeps the real ratio for everything else
    if (MenuCanvas::Depth)
        return;
    const float ratio = FindAspectRatio();
    if (ms_fAspectRatio == ratio && lastScreenWidth == RsGlobal->width && lastScreenHeight == RsGlobal->height)
        return;
    const float before = ms_fAspectRatio;
    SetAspectRatio(ratio);
    TraceScreenChange(where, before);
}

float CDraw::ConvertFOV(float hfov)
{
    float ar1 = DEFAULT_ASPECT_RATIO;
    float ar2 = GetAspectRatio();
    hfov = DEGTORAD(hfov);
    float vfov = Atan(tan(hfov / 2) / ar1) * 2;
    hfov = Atan(tan(vfov / 2) * ar2) * 2;
    return RADTODEG(hfov);
}

float CDraw::ConvertFOVforCutscene(float fov)
{
    if (g_cutsceneCameraZoom != 1.0f)
    {
        float hfov = DEGTORAD(fov);
        return RADTODEG(2.0f * Atan(tan(hfov / 2.0f) * g_cutsceneCameraZoom));
    }
    return fov;
}

float CDraw::ConvertFOVInverse(float fov)
{
    const float arFrom = DEFAULT_ASPECT_RATIO;
    const float arTo = GetAspectRatio();

    const float rad = DEGTORAD(fov);
    const float out = 2.0f * Atan(tan(rad * 0.5f) * (arFrom / arTo));
    return RADTODEG(out);
}

export namespace FOVManager
{
    // Internal storage: hash -> multiplier
    inline std::unordered_map<uintptr_t, float> g_FOVMultipliers;
    inline float g_BaseFOVMultiplier = 1.0f; // fallback

    // Recalculate current total multiplier
    float GetCurrentMultiplier()
    {
        float total = g_BaseFOVMultiplier;
        for (const auto& [hash, mult] : g_FOVMultipliers)
            total *= mult;
        return total;
    }

    // API Exports
    void __cdecl GetCurrentFOV(float* out)
    {
        if (out)
            *out = RADTODEG(2.0f * Atan(tan(DEGTORAD(CDraw::GetFOV()) / 2.0f) * GetCurrentMultiplier()));
    }

    void __cdecl SetFOVMultiplier(void* hash, float value)
    {
        if (!hash) return;
        uintptr_t key = reinterpret_cast<uintptr_t>(hash);
        g_FOVMultipliers[key] = std::clamp(value, 0.5f, 2.0f);
    }

    void __cdecl RemoveFOVMultiplier(void* hash)
    {
        if (!hash) return;
        uintptr_t key = reinterpret_cast<uintptr_t>(hash);
        g_FOVMultipliers.erase(key);
    }
}

void CDraw::SetFOV(float fov)
{
    ms_fFOV = fov;
    SceneBlend::Update(IsScene());
    UpdateScaledFOV(fov);
    if (g_onCameraFOV)
        g_onCameraFOV();
}

// For what moves along with the view (the framing, Sprite2d)
export float GetSceneViewAmount()
{
    return SceneBlend::Amount(CDraw::IsScene());
}

bool CDraw::IsScene()
{
    return CCutsceneMgr::IsRunning() || TheCamera->m_bWideScreenOn;
}

void CDraw::UpdateScaledFOV(float fov)
{
    ms_fScaledOf = fov;
    ms_bScaledForScene = IsScene();
    // 0 the gameplay view, 1 the cutscene's, in between while one eases into the other
    const float scene = bSmoothCutsceneFOV ? SceneBlend::Amount(ms_bScaledForScene) : (ms_bScaledForScene ? 1.0f : 0.0f);

    // The view's width: the tangent of half the horizontal field of view
    float width = 0.0f;
    g_cutsceneCameraZoom = 1.0f;
    ms_fSpriteScale = 1.0f;
    if (scene < 1.0f)
    {
        // The multiplier widens the view: 2.0 shows twice as much. The widened view stops at 150 degrees, past which
        // the perspective collapses on wide screens.
        constexpr float MaxWidth = 3.7320508f; // tan(75 degrees)
        const float gameplay = tan(DEGTORAD(ConvertFOV(fov)) / 2.0f);
        width = gameplay * FOVManager::GetCurrentMultiplier();
        if (width > MaxWidth)
            width = std::max(gameplay, MaxWidth);
    }
    if (scene > 0.0f)
    {
        g_cutsceneCameraZoom = CalculateCutsceneLayout(FindAspectRatio()).zoom;
        const float cutscene = tan(DEGTORAD(ConvertFOVforCutscene(fov)) / 2.0f);
        // Cutscenes fit the field of view to the screen's width instead of the 4:3 height, so the scene appears
        // larger than in gameplay at the same field of view; sprites follow it to keep their size next to the world
        const float sprites = GetAspectRatio() / DEFAULT_ASPECT_RATIO / g_cutsceneCameraZoom;
        // In between, both grow by the same ratio at every step
        const bool between = scene < 1.0f && width > 0.0f;
        width = between ? width * std::pow(cutscene / width, scene) : cutscene;
        ms_fSpriteScale = between ? std::pow(sprites, scene) : sprites;
    }
    ms_fScaledFOV = RADTODEG(2.0f * Atan(width));
}

void CDraw::CalculateAspectRatio()
{
    // Once per frame, gameplay and frontend: changed settings apply here (FixSettings.hpp)
    RWGTA::GameThread::Run();
    SetAspectRatio(CDraw::FindAspectRatio());
}

float CDraw::ScaleY(float y)
{
    return ms_bProperScaling ? y : y * ((float)DEFAULT_SCREEN_HEIGHT / SCREEN_HEIGHT_NTSC);
}

void Find3rdPersonCamTargetVectorFMUL(SafetyHookContext& ctx)
{
    float f = CDraw::GetAspectRatio();
    _asm {fmul dword ptr[f]}
}

class Camera
{
public:
    Camera()
    {
        WFP::onGameInitEvent() += WFP_HERE | []()
        {
            fHudAspectRatioConstraint = ParseWidescreenHudOffset(FixSettings().String("MAIN.HudAspectRatioConstraint"));
            OnSettingChange("MAIN.HudAspectRatioConstraint", []()
            {
                fHudAspectRatioConstraint = ParseWidescreenHudOffset(FixSettings().String("MAIN.HudAspectRatioConstraint"));
                CDraw::Refresh();
            });

            static auto& shape = FixSettings().Int("MAIN.CutsceneBordersShape");
            fPictureAspectRatio = shape == 1 ? FILM_ASPECT_RATIO : GAME_PICTURE_ASPECT;
            OnSettingChange("MAIN.CutsceneBordersShape", []()
            {
                fPictureAspectRatio = shape == 1 ? FILM_ASPECT_RATIO : GAME_PICTURE_ASPECT;
            });
            bSmoothCutsceneFOV = FixSettings().Bool("MAIN.SmoothCutsceneFOV");
            OnSettingChange("MAIN.SmoothCutsceneFOV", []()
            {
                bSmoothCutsceneFOV = FixSettings().Bool("MAIN.SmoothCutsceneFOV");
            });

            // Field of View: a multiplier of the gameplay cameras' corrected field of view
            static auto& fov = FixSettings().Float("MAIN.FOVFactor");
            FOVManager::g_BaseFOVMultiplier = std::clamp(fov, 0.5f, 2.0f);
            OnSettingChange("MAIN.FOVFactor", []()
            {
                FOVManager::g_BaseFOVMultiplier = std::clamp(fov, 0.5f, 2.0f);
            });
            lastScreenWidth = 0;

            static float fScaledFOV = 0.0f;
            auto pattern = hook::pattern("D9 05 ? ? ? ? 56 D8 0D ? ? ? ? 8B F1");
            injector::WriteMemory(pattern.get_first(2), &fScaledFOV, true);
            injector::MakeNOP(pattern.get_first(7), 6, true);
            static auto CalculateFrustumPlanes = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                fScaledFOV = DEGTORAD(CDraw::GetScaledFOV() / 2.0f);
            });

            pattern = hook::pattern("D9 05 ? ? ? ? D8 25 ? ? ? ? DC C0 D8 C9 D9 5C 24");
            static auto Find3rdPersonCamTargetVector = safetyhook::create_mid(pattern.get_first(), Find3rdPersonCamTargetVectorFMUL);

            static float fCameraWidth = 0.01403292f;
            injector::MakeNOP(0x50AD79, 6, true);
            injector::WriteMemory<const void*>(0x50AD59 + 0x2, &fCameraWidth, true);
            injector::WriteMemory<const void*>(0x51498D + 0x2, &fCameraWidth, true);

            // A game bug: a camera transition blends the field of view from the old camera to the new one, but past
            // the first quarter of the move CCamera::Process writes the value the move started with over the blended
            // one. The view held still until the camera arrived and then jumped (driving into a garage or a Pay 'n'
            // Spray). mov ecx,[esi+110h] becomes mov ecx,[esp+58h], so the store that follows keeps the blended value;
            // the first quarter jumps past this instruction and is unchanged.
            pattern = hook::pattern("8B 8E 10 01 00 00 89 4C 24 58 D9 44 24 30");
            if (!pattern.empty())
            {
                uint8_t keepBlendedFOV[] = { 0x8B, 0x4C, 0x24, 0x58, 0x90, 0x90 };
                injector::WriteMemoryRaw(pattern.get_first(), keepBlendedFOV, sizeof(keepBlendedFOV), true);
            }
        };
    }
} Camera;
