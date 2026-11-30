module;

#include <stdafx.h>
#include "common.h"
#include "FixSettings.hpp"
#include <mmsystem.h>
#include <d3d9.h>
#include <dwmapi.h>
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#pragma comment(lib, "winmm.lib") // needed for timeBeginPeriod()/timeEndPeriod()

export module Menu;

import Skeleton;
import Options;
import Timer;

export enum eMenuScreen : int8_t
{
    SCREEN_GO_BACK = -2,
    SCREEN_NONE = -1,
    SCREEN_STATS = 0,
    SCREEN_NOP = 0,
    SCREEN_START_GAME,                     //  1  New Game, Load Game, Delete Game
    SCREEN_BRIEF,                          //  2
    SCREEN_AUDIO_SETTINGS,                 //  3
    SCREEN_DISPLAY_SETTINGS,               //  4
    SCREEN_MAP,                            //  5
    SCREEN_NEW_GAME_ASK,                   //  6  Are you sure you want to start a new game? All current game progress will be lost. Proceed?
    SCREEN_SELECT_GAME,                    //  7  Please select which new game you wish to start:
    SCREEN_MISSION_PACK_LOADING_ASK,       //  8  Are you sure you want to load a San Andreas Mission Pack? All current game progress will be lost. Proceed?
    SCREEN_LOAD_GAME,                      //  9  Select save file to load:
    SCREEN_DELETE_GAME,                    // 10  Select save file to delete:
    SCREEN_LOAD_GAME_ASK,                  // 11  All unsaved progress in your current game will be lost. Proceed with loading?
    SCREEN_DELETE_GAME_ASK,                // 12  Are you sure you wish to delete this save file?
    SCREEN_LOAD_FIRST_SAVE,                // 13
    SCREEN_DELETE_FINISHED,                // 14
    SCREEN_DELETE_SUCCESSFUL,              // 15  Delete Successful. Select OK to continue.
    SCREEN_GAME_SAVE,                      // 16  Select file you wish to save to:
    SCREEN_SAVE_WRITE_ASK,                 // 17  Are you sure you wish to save?
    SCREEN_SAVE_DONE_1,                    // 18
    SCREEN_SAVE_DONE_2,                    // 19  Save Successful. Select OK to continue.
    SCREEN_GAME_SAVED,                     // 20  OK
    SCREEN_GAME_LOADED,                    // 21  OK
    SCREEN_GAME_WARNING_DONT_SAVE,         // 22  Warning! One or more cheats have been activated. This may affect your save game. It is recommended that you do not save this game.
    SCREEN_ASK_DISPLAY_DEFAULT_SETS,       // 23  Are you sure you want to reset your current settings to default?
    SCREEN_ASK_AUDIO_DEFAULT_SETS,         // 24  Are you sure you want to reset your current settings to default?
    SCREEN_CONTROLS_RESET,                 // 25  Are you sure you want to reset your current settings to default?
    SCREEN_USER_TRACKS_OPTIONS,            // 26
    SCREEN_DISPLAY_ADVANCED,               // 27  DRAW DISTANCE, ...
    SCREEN_LANGUAGE,                       // 28  English, ...
    SCREEN_SAVE_GAME_DONE,                 // 29  O.K
    SCREEN_SAVE_GAME_FAILED,               // 30  Save Unsuccessful., O.K.
    SCREEN_SAVE_WRITE_FAILED,              // 31  Save Unsuccessful.
    SCREEN_SAVE_FAILED_FILE_ERROR,         // 32  Load Unsuccessful. File Corrupted, Please delete.
    SCREEN_OPTIONS,                        // 33  Controller Setup, Audio Setup ...
    SCREEN_MAIN_MENU,                      // 34  Start Game, Options, Quit Game
    SCREEN_QUIT_GAME_ASK,                  // 35  Are you sure you want to quit? All progress since the last save game will be lost. Proceed?
    SCREEN_CONTROLLER_SETUP,               // 36  CONFIGURATION, Redefine Controls ...
    SCREEN_REDEFINE_CONTROLS,              // 37  Foot Controls, Vehicle Controls
    SCREEN_CONTROLS_DEFINITION,            // 38  ^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^
    SCREEN_MOUSE_SETTINGS,                 // 39
    SCREEN_JOYPAD_SETTINGS,                // 40
    SCREEN_PAUSE_MENU,                     // 41  Resume, START NEW GAME ...
    SCREEN_INITIAL,                        // 42  SCREEN_QUIT_GAME_2
    SCREEN_EMPTY,                          // 43

    SCREEN_COUNT,                          // Screen count
};

export enum CutsceneBordersMode : int8_t
{
    Off = 0,
    Letterbox = 1,
    Pillarbox = 2,
    Both = 3
};

export enum FrameLimiterMode : int8_t
{
    eOff, e30, e40, e50, e60, e75, e100, e120, e144, e165, e200, e240, e90, e180
};

// The Frame Limiter row's steps and their frame rates
static constexpr std::pair<int8_t, int> FrameLimits[] = { { FrameLimiterMode::eOff, 0 }, { FrameLimiterMode::e30, 30 },
    { FrameLimiterMode::e40, 40 }, { FrameLimiterMode::e50, 50 }, { FrameLimiterMode::e60, 60 }, { FrameLimiterMode::e75, 75 },
    { FrameLimiterMode::e90, 90 }, { FrameLimiterMode::e100, 100 }, { FrameLimiterMode::e120, 120 }, { FrameLimiterMode::e144, 144 },
    { FrameLimiterMode::e165, 165 }, { FrameLimiterMode::e180, 180 }, { FrameLimiterMode::e200, 200 }, { FrameLimiterMode::e240, 240 } };

static int FrameLimitOfStep(int8_t step)
{
    for (auto& [mode, fps] : FrameLimits)
    {
        if (mode == step)
            return fps;
    }
    return 0;
}

// The step of a frame rate: the nearest one (MAIN.FPSLimit may hold any rate)
static int8_t StepOfFrameLimit(int fps)
{
    if (fps <= 0)
        return FrameLimiterMode::eOff;
    int8_t step = FrameLimiterMode::e30;
    for (auto& [mode, rate] : FrameLimits)
    {
        if (rate && std::abs(rate - fps) < std::abs(FrameLimitOfStep(step) - fps))
            step = mode;
    }
    return step;
}

static int8_t NextFrameLimiter(int8_t current, int direction)
{
    static constexpr std::array<int8_t, 14> modes{ FrameLimiterMode::eOff, FrameLimiterMode::e30,
        FrameLimiterMode::e40, FrameLimiterMode::e50, FrameLimiterMode::e60, FrameLimiterMode::e75,
        FrameLimiterMode::e90, FrameLimiterMode::e100, FrameLimiterMode::e120, FrameLimiterMode::e144,
        FrameLimiterMode::e165, FrameLimiterMode::e180, FrameLimiterMode::e200, FrameLimiterMode::e240 };
    const auto it = std::find(modes.begin(), modes.end(), current);
    if (it == modes.end())
        return FrameLimiterMode::eOff;
    const auto index = static_cast<int>(it - modes.begin());
    return modes[(index + static_cast<int>(modes.size()) + direction) % static_cast<int>(modes.size())];
}

class CSprite2d
{
public:
    RwTexture* m_pTexture;
};

enum eRadarMode : int32_t
{
    RADAR_MODE_MAPS_AND_BLIPS = 0,
    RADAR_MODE_BLIPS_ONLY = 1,
    RADAR_MODE_OFF = 2,

    RADAR_MODE_COUNT
};

export class CMenuManager
{
    enum
    {
        MPACK_COUNT = 25,
        SPRITE_COUNT = 25,
    };

public:
    int8_t      m_nStatsScrollDirection;
    float     m_fStatsScrollSpeed;
    uint8_t     m_nSelectedRow;
    int32_t     m_CurrentGallerySelected;
    int32_t     m_CurrentMaxGalleryImages;
    int32_t     m_CurrentMaxRealPhotos;
    int32_t     m_CurrentSelectedRealPhoto;
    uint32_t    m_ReloadImageTime;
    bool      m_PrefsUseVibration;
    bool      m_bHudOn;
    eRadarMode m_nRadarMode;
    int32_t     field_28;
    int32_t     m_nTargetBlipIndex;
    int8_t      m_nSysMenu;
    bool      m_DisplayControllerOnFoot;
    bool      m_bDontDrawFrontEnd;
    bool      m_bActivateMenuNextFrame;
    bool      m_bMenuAccessWidescreen;
    bool      field_35;
    int32_t  m_KeyPressedCode;
    int32_t     m_PrefsBrightness;
    float     m_fDrawDistance;

    bool      m_bShowSubtitles;
    union
    {
        struct
        {
            bool m_ShowLocationsBlips;
            bool m_ShowContactsBlips;
            bool m_ShowMissionBlips;
            bool m_ShowOtherBlips;
            bool m_ShowGangAreaBlips;
        };
        bool m_abPrefsMapBlips[5];
    };
    bool      m_bMapLegend;
    int8_t      m_bWidescreenOn;
    int8_t      m_bPrefsFrameLimiter;
    bool      m_bRadioAutoSelect;
    bool      m_PrefsAudioOutputMode;
    int8_t      m_nSfxVolume;
    int8_t      m_nRadioVolume;
    bool      m_bRadioEq;

    int8_t  m_nRadioStation;
    bool      m_RecheckNumPhotos;
    int32_t     m_nCurrentScreenItem;
    bool      m_bQuitGameNoDVD;

    bool      m_bDrawingMap;
    bool      m_bStreamingDisabled;
    bool      m_bAllStreamingStuffLoaded;

    bool      m_bMenuActive;
    bool      m_bStartGameLoading;
    int8_t      m_nGameState;
    bool      m_bIsSaveDone;
    bool      m_bLoadingData;
    float     m_fMapZoom;
    CVector2D m_vMapOrigin;
    CVector2D m_vMousePos;
    bool      m_bMapLoaded;

    int32_t     m_nTitleLanguage;
    int32_t     m_nTextLanguage;
    uint8_t m_nPrefsLanguage;
    uint8_t m_nPreviousLanguage;
    int32_t     m_SystemLanguage;
    bool      m_LoadedLanguage;
    int32_t     m_ListSelection;
    int32_t     m_RenderScreenOnce;
    uint8_t* m_GalleryImgBuffer;
    RwRaster* m_GpJpgTex;
    bool      m_StartUpFrontEndRequestedForPads;
    int32_t     m_ScreenXOffset;
    int32_t     m_ScreenYOffset;
    uint32_t    m_UserTrackIndex;
    int8_t m_RadioMode;

    bool      m_bInvertPadX1;
    bool      m_bInvertPadY1;
    bool      m_bInvertPadX2;
    bool      m_bInvertPadY2;
    bool      m_bSwapPadAxis1;
    bool      m_bSwapPadAxis2;

    uint8_t   m_RedefiningControls;
    bool      m_DisplayTheMouse;
    int32_t     m_nMousePosX;
    int32_t     m_nMousePosY;
    bool      m_bPrefsMipMapping;
    bool      m_bTracksAutoScan;
    int32_t     m_nPrefsAntialiasing;
    int32_t     m_nDisplayAntialiasing;
    int8_t m_ControlMethod;
    int32_t     m_nPrefsVideoMode;
    int32_t     m_nDisplayVideoMode;
    int32_t     m_nCurrentRwSubsystem;

    int32_t     m_nMousePosWinX;
    int32_t     m_nMousePosWinY;

    bool      m_bSavePhotos;
    bool      m_bMainMenuSwitch;
    uint8_t     m_nPlayerNumber;
    bool      m_bLanguageChanged;
    int32_t     field_EC;
    int32_t* m_pPressedKey;
    bool      m_isPreInitialised;
    ///...

    eMenuScreen GetCurrentScreen() const
    {
        // The sprites following the partial layout end at the current screen.
        return *reinterpret_cast<const eMenuScreen*>(reinterpret_cast<const uint8_t*>(this) + 0x15D);
    }
};

export GameRef<CMenuManager> FrontendMenuManager([]() -> CMenuManager*
{
    auto pattern = hook::pattern("B9 ? ? ? ? E8 ? ? ? ? E8 ? ? ? ? 6A 01 E8 ? ? ? ? 83 C4 04 E8 ? ? ? ? C6 46 ? ? A1 ? ? ? ? 83 C5 14 47 83 C3 2C");
    return *pattern.get_first<CMenuManager*>(1);
});

// The gameplay frame rate limit (MAIN.FPSLimit, 0: none)
static int FrameLimit()
{
    static auto& fps = FixSettings().Int("MAIN.FPSLimit");
    return std::max(0, fps);
}

// The menus' frame rate limit (MAIN.FPSLimitMenus, 0: none, -1: Sync, the gameplay limit)
static int MenuFrameLimit()
{
    static auto& fps = FixSettings().Int("MAIN.FPSLimitMenus");
    return fps < 0 ? FrameLimit() : fps;
}

namespace CText
{
    void* TheText = nullptr;
    const char* (__fastcall* Get)(void*, void*, const char*) = nullptr;

    std::string BordersLabel, BordersValue, LimiterValue;

    const char* GetCutsceneBordersLabel()
    {
        BordersLabel = FixOptions::GameText("cutsceneborders");
        return BordersLabel.c_str();
    }

    const char* GetCutsceneBordersText()
    {
        const char* key = nullptr;
        switch (FrontendMenuManager->m_bWidescreenOn)
        {
            case CutsceneBordersMode::Off:
                return Get(TheText, 0, "FEM_OFF");
            case CutsceneBordersMode::Letterbox:
                key = "cutsceneborders.letterbox";
                break;
            case CutsceneBordersMode::Pillarbox:
                key = "cutsceneborders.pillarbox";
                break;
            case CutsceneBordersMode::Both:
                key = "cutsceneborders.both";
                break;
            default:
                return Get(TheText, 0, "FEM_ON");
        };
        BordersValue = FixOptions::GameText(key, true);
        return BordersValue.c_str();
    }

    const char* GetFrameLimiterText()
    {
        int fps = FrameLimit();
        if (!fps)
            return Get(TheText, 0, "FEM_OFF");
        LimiterValue = std::to_string(fps) + " FPS";
        return LimiterValue.c_str();
    }
}

// Cutscene Borders and the Frame Limiter are the game's rows of Display Setup and Advanced, saved in gta_sa.set, and
// the fix's MAIN.CutsceneBorders and MAIN.FPSLimit (FusionFixHub, presets): the .cfg decides at the start, and a change
// on either side is written to the other
namespace NativeRows
{
    int8_t SyncedBorders = -1;
    int8_t SyncedLimiter = -1;

    void ApplyBorders()
    {
        static auto& borders = FixSettings().Int("MAIN.CutsceneBorders");
        FrontendMenuManager->m_bWidescreenOn = int8_t(std::clamp(borders, 0, int(CutsceneBordersMode::Both)));
        SyncedBorders = FrontendMenuManager->m_bWidescreenOn;
    }

    void ApplyLimiter()
    {
        FrontendMenuManager->m_bPrefsFrameLimiter = StepOfFrameLimit(FrameLimit());
        SyncedLimiter = FrontendMenuManager->m_bPrefsFrameLimiter;
    }

    // The game's rows changed them (or its Restore Defaults)
    void Update()
    {
        if (FrontendMenuManager->m_bWidescreenOn != SyncedBorders)
        {
            SyncedBorders = FrontendMenuManager->m_bWidescreenOn;
            FixSettings().Set("MAIN.CutsceneBorders", std::to_string(SyncedBorders));
        }
        if (FrontendMenuManager->m_bPrefsFrameLimiter != SyncedLimiter)
        {
            SyncedLimiter = FrontendMenuManager->m_bPrefsFrameLimiter;
            FixSettings().Set("MAIN.FPSLimit", std::to_string(FrameLimitOfStep(SyncedLimiter)));
        }
    }
}

// "Sync" for the menus' limit (MAIN.FPSLimitMenus -1) is the gameplay limit, which only exists while the Frame Limiter
// is on: it becomes Off when the Frame Limiter is turned off, and an Off of the menus' limit becomes Sync again when
// the Frame Limiter is turned on again (the Frame Limiter Menu row of Options.ixx also leaves out Sync while there is
// no limit)
namespace MenuLimit
{
    bool GameLimited = true;

    void Update()
    {
        static auto& menus = FixSettings().Int("MAIN.FPSLimitMenus");
        const bool limited = FrameLimit() > 0;
        if (limited && !GameLimited && menus == 0)
            FixSettings().Set("MAIN.FPSLimitMenus", std::string("-1"));
        else if (!limited && menus < 0)
            FixSettings().Set("MAIN.FPSLimitMenus", std::string("0"));
        GameLimited = limited;
    }
}

enum RsEvent
{
    rsCAMERASIZE = 0,
    rsCOMMANDLINE = 1,
    rsFILELOAD = 2,
    rsINITDEBUG = 3,
    rsINPUTDEVICEATTACH = 4,
    rsLEFTBUTTONDOWN = 5,
    rsLEFTBUTTONUP = 6,
    rsMOUSEMOVE = 7,
    rsMOUSEWHEELMOVE = 8,
    rsPLUGINATTACH = 9,
    rsREGISTERIMAGELOADER = 10,

    rsRIGHTBUTTONDOWN = 11,
    rsRIGHTBUTTONUP = 12,
    rsMIDDLEBUTTONDOWN = 13,
    rsMIDDLEBUTTONUP = 14,
    rsMOUSEWHEELMOVEDUP = 15,
    rsMOUSEWHEELMOVEDDOWN = 16,
    rsFIRST_XBUTTONUP = 17,
    rsSECOND_XBUTTONUP = 18,
    rsFIRST_XBUTTONDOWN = 19,
    rsSECOND_XBUTTONDOWN = 20,

    rsRWINITIALIZE = 21,
    rsRWTERMINATE = 22,
    rsSELECTDEVICE = 23,
    rsINITIALIZE = 24,
    rsTERMINATE = 25,
    rsIDLE = 26,
    rsFRONTENDIDLE = 27,
    rsKEYDOWN = 28,
    rsKEYUP = 29,
    rsQUITAPP = 30,

    rsPADBUTTONDOWN = 31,
    rsPADBUTTONUP = 32,
    rsPADANALOGUELEFT = 33,
    rsPADANALOGUELEFTRESET = 34,
    rsPADANALOGUERIGHT = 35,
    rsPADANALOGUERIGHTRESET = 36,
    rsPREINITCOMMANDLINE = 37,
    rsACTIVATE = 38,
    rsSETMEMORYFUNCS = 39,
};

class FrameLimiter
{
public:
    enum FPSLimitMode
    {
        FPS_NONE,
        FPS_REALTIME,
        FPS_ACCURATE
    };

    FPSLimitMode mFPSLimitMode = FPS_NONE;

private:
    double TIME_Frequency = 0.0;
    double TIME_Ticks = 0.0;
    double TIME_Frametime = 0.0;
    float fFPSLimit = 0.0f;
    bool bFpsLimitWasUpdated = false;

public:
    void Init(FPSLimitMode mode, float fps_limit)
    {
        bFpsLimitWasUpdated = true;
        mFPSLimitMode = mode;
        fFPSLimit = fps_limit;

        LARGE_INTEGER frequency;
        QueryPerformanceFrequency(&frequency);

        static constexpr auto TICKS_PER_FRAME = 1;
        auto TICKS_PER_SECOND = (TICKS_PER_FRAME * fFPSLimit);

        if (mFPSLimitMode == FPS_ACCURATE)
        {
            TIME_Frametime = 1000.0 / (double)fFPSLimit;
            TIME_Frequency = (double)frequency.QuadPart / 1000.0;
        }
        else
        {
            TIME_Frequency = (double)frequency.QuadPart / (double)TICKS_PER_SECOND;
        }

        Ticks();
    }

    DWORD Sync_RT()
    {
        if (bFpsLimitWasUpdated)
        {
            bFpsLimitWasUpdated = false;
            return 1;
        }

        DWORD lastTicks, currentTicks;
        LARGE_INTEGER counter;

        QueryPerformanceCounter(&counter);
        lastTicks = (DWORD)TIME_Ticks;
        TIME_Ticks = (double)counter.QuadPart / TIME_Frequency;
        currentTicks = (DWORD)TIME_Ticks;

        return (currentTicks > lastTicks) ? currentTicks - lastTicks : 0;
    }

    // Sleeps for about `ms` milliseconds on a high resolution timer, which wakes up within a millisecond of the time asked
    // for. Sleep(1) may take up to a tick of the system's timer (15.6 ms), and Sleep(0) hands the processor to any other
    // thread that is ready for a whole slice: a frame logged with its wait 9 to 12 ms longer than it needed
    HANDLE hTimer = nullptr;
    bool bTimerTried = false;

    bool TimerSleep(double ms)
    {
        if (!bTimerTried)
        {
            bTimerTried = true;
            hTimer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
        }
        LARGE_INTEGER due;
        due.QuadPart = -static_cast<LONGLONG>(ms * 10000.0);
        if (!hTimer || !SetWaitableTimer(hTimer, &due, 0, nullptr, nullptr, FALSE))
            return false;
        WaitForSingleObject(hTimer, INFINITE);
        return true;
    }

    DWORD Sync_SLP()
    {
        if (bFpsLimitWasUpdated)
        {
            bFpsLimitWasUpdated = false;
            return 1;
        }

        LARGE_INTEGER counter;
        QueryPerformanceCounter(&counter);
        double millis_current = (double)counter.QuadPart / TIME_Frequency;
        double millis_delta = millis_current - TIME_Ticks;

        if (TIME_Frametime <= millis_delta)
        {
            TIME_Ticks = millis_current;
            return 1;
        }

        // Sleeps until a few milliseconds before the frame's time and spins the rest: a sleep may wake up late, a spin can't
        static constexpr double SpinTime = 2.5;
        const double remaining = TIME_Frametime - millis_delta;
        if (remaining > SpinTime)
        {
            if (!TimerSleep(remaining - SpinTime) && remaining > SpinTime + 2.0)
                Sleep(1);
        }
        else
            YieldProcessor();

        return 0;
    }

    void Sync()
    {
        if (fFPSLimit <= 0.0f)
            return;

        if (mFPSLimitMode == FPS_REALTIME)
            while (!Sync_RT());
        else if (mFPSLimitMode == FPS_ACCURATE)
            while (!Sync_SLP());
    }

private:
    void Ticks()
    {
        LARGE_INTEGER counter;
        QueryPerformanceCounter(&counter);
        TIME_Ticks = (double)counter.QuadPart / TIME_Frequency;
    }
};

static float GetFrameLimiterValue()
{
    return float(FrameLimit());
}

// Keep menu pacing independent of the gameplay limiter's timestamps.
static FrameLimiter menuFpsLimiter;

static void LimitMenuFrame()
{
    static bool initialized = false;
    static int limit = 0;
    const int wanted = MenuFrameLimit();
    if (wanted <= 0)
    {
        limit = 0;
        return;
    }

    // Started again when the limit changed, or after the menus ran without one
    if (!initialized || wanted != limit)
    {
        if (!initialized)
            timeBeginPeriod(1);
        menuFpsLimiter.Init(FrameLimiter::FPS_ACCURATE, static_cast<float>(wanted));
        initialized = true;
        limit = wanted;
    }
    menuFpsLimiter.Sync();
}

// The clock of the gameplay limiter, and what the window manager says about the display
namespace FrameClock
{
    double Frequency = 0.0;     // ticks of the clock in a millisecond

    // The time in milliseconds
    double Now()
    {
        if (Frequency == 0.0)
        {
            LARGE_INTEGER frequency;
            QueryPerformanceFrequency(&frequency);
            Frequency = static_cast<double>(frequency.QuadPart) / 1000.0;
        }
        LARGE_INTEGER counter;
        QueryPerformanceCounter(&counter);
        return static_cast<double>(counter.QuadPart) / Frequency;
    }

    // When a refresh of the display started (in the milliseconds of Now()) and how long a refresh is
    struct DisplayTiming
    {
        double vblank = 0.0;
        double period = 0.0;
        // What the window manager has counted (for the recorder of FusionFix_Frames.txt)
        unsigned long long refreshes = 0, displayedRefresh = 0, dropped = 0, missed = 0, late = 0;
    };

    bool QueryDisplayTiming(DisplayTiming& timing)
    {
        typedef HRESULT(WINAPI* GetTimingInfo)(HWND, DWM_TIMING_INFO*);
        static GetTimingInfo getTimingInfo = nullptr;
        static bool tried = false;
        if (!tried)
        {
            tried = true;
            if (auto dwm = LoadLibraryW(L"dwmapi.dll"))
                getTimingInfo = reinterpret_cast<GetTimingInfo>(GetProcAddress(dwm, "DwmGetCompositionTimingInfo"));
        }
        if (!getTimingInfo)
            return false;
        DWM_TIMING_INFO info{};
        info.cbSize = sizeof(info);
        if (FAILED(getTimingInfo(nullptr, &info)) || !info.qpcRefreshPeriod || !info.qpcVBlank)
            return false;
        Now();      // the frequency
        timing.vblank = static_cast<double>(info.qpcVBlank) / Frequency;
        timing.period = static_cast<double>(info.qpcRefreshPeriod) / Frequency;
        timing.refreshes = info.cRefresh;
        timing.displayedRefresh = info.cRefreshFrameDisplayed;
        timing.dropped = info.cFramesDropped;
        timing.missed = info.cFramesMissed;
        timing.late = info.cFramesLate;
        return timing.period > 1.0;
    }

    // Whether the swap chain is a window's (the window manager shows its frames) and not the full screen's. It only changes
    // with the device's reset, so it is looked up once a second
    bool IsWindowed(IDirect3DDevice9* device)
    {
        static IDirect3DDevice9* checkedDevice = nullptr;
        static double checkedAt = 0.0;
        static bool windowed = false;
        const double now = Now();
        if (device == checkedDevice && now - checkedAt < 1000.0)
            return windowed;
        checkedDevice = device;
        checkedAt = now;
        windowed = false;
        IDirect3DSwapChain9* chain = nullptr;
        if (SUCCEEDED(device->GetSwapChain(0, &chain)) && chain)
        {
            D3DPRESENT_PARAMETERS pp{};
            windowed = SUCCEEDED(chain->GetPresentParameters(&pp)) && pp.Windowed;
            chain->Release();
        }
        return windowed;
    }
}

injector::hook_back<bool(__cdecl*)(RsEvent event, void* data)> hbRsEventHandler;

// Sleeps for about `ms` milliseconds on a high resolution timer, which wakes up within a millisecond of the time asked for.
// Sleep(1) may take up to a tick of the system's timer (15.6 ms), and Sleep(0) hands the processor to any other thread that
// is ready for a whole slice
static bool HighResolutionSleep(double ms)
{
    static HANDLE timer = nullptr;
    static bool tried = false;
    if (!tried)
    {
        tried = true;
        timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    }
    LARGE_INTEGER due;
    due.QuadPart = -static_cast<LONGLONG>(ms * 10000.0);
    if (!timer || !SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE))
        return false;
    WaitForSingleObject(timer, INFINITE);
    return true;
}

// The gameplay limiter. A window's frames are shown by the window manager, at the display's refreshes: a frame that is
// finished a moment before a refresh is shown in it, a moment after it, one refresh later. A limit of 30 FPS on a display
// of 60 Hz asks for a frame every two refreshes, but a clock that counts 33.33 ms and the display's own never keep the same
// time: the frames slide across the refreshes, and when they pass the edge of one the frames that come out a little early or
// late fall on either side of it, some shown one refresh (16.7 ms) sooner than they should, some later: a stutter for a
// few seconds, and again when they come to the next edge. A limit that is a whole number of refreshes (30 on 60 Hz,
// 60 and 40 on 120 Hz) follows the display's refreshes instead of the clock: each frame is let go in the middle of its
// refresh interval, as far from both edges as it can be, and every `cadence` refreshes. The other limits, a full screen
// and the display without timing keep the clock's schedule. A frame that is late once (a hitch of the game's own, a
// streaming stall) is held for the middle of the next refresh interval, so that the frames after it are in the same place
// in their interval as the frames before it: let go at once, it falls anywhere in its interval, the frame that follows it
// on the old schedule comes a refresh after it instead of two, and an animation jerks (a dance at 30 FPS). A game that
// is late again and again can't keep up with the limit, and holding every frame for the next refresh would have it show
// 30 frames a second when it can do 40, or 20 when it can do 27: its frames are let go at once, and the schedule goes on
// from the middle before them. A late frame is not made up for. The wait is just before the frame is presented, where the limiters of external tools
// have theirs, and not before the frame starts (the game's own did, with the frames reaching the screen unevenly because
// the time a frame's work takes varies). The limiter also tells the game's timer how long a frame is on the display (the
// frames of 30 fps and less take its step from it, see HighFPS): the step the game measures, 33.3 ms plus or minus a
// fraction of a millisecond that depends on the frame's start, makes a dance's animation stutter even when the frames are
// shown at a perfect pace
class PresentPacer
{
    double fps = 0.0;
    double period = 0.0;    // ms
    double next = 0.0;      // the clock's schedule: when the next frame is let go, 0 when it has to start again
    double slot = 0.0;      // the display's schedule: the middle of the refresh interval of the last frame, 0 when it has to start again
    int locked = 0;         // the refreshes of the display in a frame when it follows them, 0 when it follows the clock
    int lateness = 0;       // how often the frames of late have been late: up for a late frame, down for one on time

    static constexpr int LateStep = 2;                  // a late frame adds this much to it, a frame on time takes 1 off,
    static constexpr int LateMax = 8;
    static constexpr int BehindAt = 4;                  // and from this on the game is not keeping up with the limit
    static constexpr double SpinTime = 2.5;             // slept until this much before the time, spun for the rest
    static constexpr double LateTolerance = 1.0;        // by the clock a frame later than this much starts the schedule again

    // Returns when the time came
    static double WaitUntil(double target)
    {
        double now = FrameClock::Now();
        for (;;)
        {
            const double remaining = target - now;
            if (remaining <= 0.0)
                return now;
            if (remaining > SpinTime)
            {
                if (!HighResolutionSleep(remaining - SpinTime) && remaining > SpinTime + 2.0)
                    Sleep(1);
            }
            else
                YieldProcessor();
            now = FrameClock::Now();
        }
    }

public:
    void Start(double limit)
    {
        fps = limit;
        period = limit > 0.0 ? 1000.0 / limit : 0.0;
        next = slot = 0.0;
        locked = 0;
        lateness = 0;
        FrameSync::Interval() = 0.0;
    }

    void Restart()
    {
        next = slot = 0.0;
        lateness = 0;
        FrameSync::Interval() = 0.0;
    }

    // Returns when the frame was let go
    double Wait(IDirect3DDevice9* device)
    {
        if (period <= 0.0)
        {
            FrameSync::Interval() = 0.0;
            return FrameClock::Now();
        }

        FrameClock::DisplayTiming display;
        const bool known = device && FrameClock::IsWindowed(device) && FrameClock::QueryDisplayTiming(display);
        int cadence = 0;
        if (known)
        {
            // How many refreshes make a frame, when it is a whole number
            const double ratio = (1000.0 / display.period) / fps;
            const int whole = static_cast<int>(ratio + 0.5);
            if (whole >= 1 && std::fabs(ratio - whole) <= 0.02 * whole)
                cadence = whole;
        }
        if (cadence != locked)
        {
            locked = cadence;
            next = slot = 0.0;
            lateness = 0;
        }

        double now = FrameClock::Now();
        const double arrived = now;
        if (cadence)
        {
            const double refresh = display.period;
            const double start = display.vblank;
            // The middle of the refresh interval that is nearest to t
            auto middle = [&](double t) { return start + (std::round((t - start) / refresh - 0.5) + 0.5) * refresh; };
            if (slot <= 0.0)
            {
                // The first frame: the first middle that is not past
                const double target = start + (std::ceil((now - LateTolerance - start) / refresh - 0.5) + 0.5) * refresh;
                now = WaitUntil(target);
                slot = target;
            }
            else
            {
                // The next slot, moved a little at a time to where the display's refreshes really are
                double target = slot + cadence * refresh;
                const double error = middle(target) - target;
                target += std::fabs(error) > 2.0 ? error : std::clamp(error, -0.15, 0.15);
                if (now - target <= 0.3 * refresh)
                {
                    lateness = std::max(lateness - 1, 0);
                    now = WaitUntil(target);
                    slot = target;
                }
                else
                {
                    lateness = std::min(lateness + LateStep, LateMax);
                    if (lateness >= BehindAt)
                    {
                        // The game is behind the limit: the frame goes now, with no wait for the next refresh. The
                        // schedule goes on from the last middle that is not after it, so that the next frame is late
                        // too if it takes as long, and on time if it is quicker
                        slot = start + (std::floor((now - start) / refresh - 0.5) + 0.5) * refresh;
                    }
                    else
                    {
                        // Late once: the first middle that is not past
                        const double held = start + (std::ceil((now - LateTolerance - start) / refresh - 0.5) + 0.5) * refresh;
                        now = WaitUntil(held);
                        slot = held;
                    }
                }
            }
        }
        else
        {
            if (next <= 0.0 || now - next > LateTolerance)
                next = now;
            now = WaitUntil(next);
            next += period;
        }

        // The game's timer sets its time step to this when the frame was on time (HighFPS)
        FrameSync::Interval() = cadence && lateness == 0 ? cadence * display.period : 0.0;

        if (FrameTrace::Enabled())
        {
            if (auto record = FrameTrace::Current())
            {
                record->arrive = arrived;
                record->released = now;
                record->slot = cadence ? slot : next - period;
                record->vblank = display.vblank;
                record->period = display.period;
                record->refresh = display.refreshes;
                record->displayedRefresh = display.displayedRefresh;
                record->dropped = display.dropped;
                record->missed = display.missed;
                record->late = display.late;
                record->cadence = cadence;
                record->lateness = lateness;
                record->filled = true;
            }
        }
        return now;
    }
};

static PresentPacer presentPacer;
static float fGameLimit = -1.0f;
static bool bGameFrame = false;         // inside the game's frame (the idle event)
static bool bFrameLimited = false;      // the frame has waited already
static SafetyHookInline PresentHook;

static void LimitGameFrame(IDirect3DDevice9* device)
{
    if (bFrameLimited)
        return;
    bFrameLimited = true;
    presentPacer.Wait(device);
}

static HRESULT __stdcall PresentWithLimit(IDirect3DDevice9* device, const RECT* source, const RECT* dest, HWND window, const RGNDATA* dirty)
{
    if (!bGameFrame)
        return PresentHook.unsafe_stdcall<HRESULT>(device, source, dest, window, dirty);
    LimitGameFrame(device);
    return PresentHook.unsafe_stdcall<HRESULT>(device, source, dest, window, dirty);
}

static void HookPresent()
{
    try
    {
        if (!pD3D9Device.is_initialized() || !pD3D9Device.get())
            return;
        auto table = *reinterpret_cast<void***>(pD3D9Device.get());
        PresentHook = safetyhook::create_inline(table[17], PresentWithLimit);
    }
    catch (...)
    {
    }
}

bool __cdecl RsEventHandler(RsEvent event, void* data)
{
    static bool bMenuWasActive = false;
    if (FrontendMenuManager->m_bMenuActive)
    {
        if (!bMenuWasActive)
            FrameTrace::Dump();     // the recorder of FusionFix_Frames.txt, when there is one
        bMenuWasActive = true;
        presentPacer.Restart();
        return hbRsEventHandler.fun(event, data);
    }
    bMenuWasActive = false;

    static bool bTimerResolutionSet = false;

    float fFpsLimit = GetFrameLimiterValue();

    if (fFpsLimit != fGameLimit)
    {
        fGameLimit = fFpsLimit;

        if (!bTimerResolutionSet)
        {
            timeBeginPeriod(1);
            bTimerResolutionSet = true;
        }

        RsGlobal->maxFPS = static_cast<int32_t>(fFpsLimit);
        presentPacer.Start(fFpsLimit);
    }

    bGameFrame = true;
    bFrameLimited = false;
    const bool result = hbRsEventHandler.fun(event, data);
    // Without a Present in the frame (or without the hook on it) the wait comes at the end of the frame
    LimitGameFrame(nullptr);
    bGameFrame = false;
    return result;
}

static SafetyHookInline DrawMenuHook;

static void __fastcall DrawMenuWithIndicators(uint8_t* manager, void*)
{
    FixOptions::BeginMenuDraw(manager);
    DrawMenuHook.unsafe_thiscall<void>(manager);
    FixOptions::DrawScrollIndicators();
}

class Menu
{
public:
    Menu()
    {
        WFP::onInitEvent() += []()
        {
            FrameTrace::Init();     // looks for FusionFix_Frames.txt
            WFP::onShutdownEvent() += []() { FrameTrace::Dump(); };

            // Full screen used the lowest refresh rate of 60 Hz or more for the resolution, which holds the frame rate
            // at 60 wherever the picture is synced to the display: take the highest one instead
            auto pattern = hook::pattern("BD FF FF FF 7F 75 ? BB 16 00 00 00");
            injector::WriteMemory<uint32_t>(pattern.get_first(1), 0, true);
            pattern = hook::pattern("3B C5 73 ? 83 F8 3C");
            injector::WriteMemory<uint8_t>(pattern.get_first(2), 0x76, true); // jnb -> jbe
            pattern = hook::pattern("81 FD FF FF FF 7F 75 ? 5F");
            injector::WriteMemory<uint32_t>(pattern.get_first(2), 0, true);
        };

        WFP::onGameInitEvent() += []()
        {
            // The game has read gta_sa.set: the .cfg's values replace its two
            HookPresent();
            NativeRows::ApplyBorders();
            NativeRows::ApplyLimiter();
            OnSettingChange("MAIN.CutsceneBorders", NativeRows::ApplyBorders);
            OnSettingChange("MAIN.FPSLimit", NativeRows::ApplyLimiter);
            WFP::onGameProcessEvent() += NativeRows::Update;

            // The menus' limit follows the Frame Limiter with Sync; the game's Restore Defaults put the fix's limit on the
            // game's row too (its own default is 30)
            MenuLimit::GameLimited = FrameLimit() > 0;
            WFP::onGameProcessEvent() += MenuLimit::Update;
            FixOptions::OnLimiterRestored(NativeRows::ApplyLimiter);

            auto pattern = hook::pattern("B9 ? ? ? ? ? ? ? E8 ? ? ? ? 50 E8 ? ? ? ? 83 C4 ? 8B 46");
            CText::TheText = *pattern.get_first<void*>(1);
            CText::Get = (decltype(CText::Get))injector::GetBranchDestination(pattern.get_first(8)).as_int();

            pattern = hook::pattern("8B 4C 24 ? 8B 54 24 ? 53 51 52 E8");
            static auto GetMenuOptionText = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                auto ptr = (char*)(regs.ebx);
                if (ptr)
                {
                    if (std::string_view(ptr) == CText::Get(CText::TheText, 0, "FED_WIS"))
                    {
                        *(char**)&regs.ebx = const_cast<char*>(CText::GetCutsceneBordersLabel());
                    }
                }
            });

            static int cachedAction = -1;
            pattern = hook::pattern("83 C0 E8 83 F8 29");
            static auto GetCurrentAction = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                cachedAction = regs.eax;
            });

            pattern = hook::pattern("85 DB BF C0 01 00 00");
            static auto GetMenuOnOffText = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                // The values of the fix's own rows (Options.ixx)
                if (auto text = FixOptions::RightText(cachedAction))
                {
                    regs.esi = reinterpret_cast<uintptr_t>(text);
                    return;
                }

                auto ptr = (char*)(regs.esi);
                if (ptr)
                {
                    if (cachedAction == 0x18)
                    {
                        if (std::string_view(ptr) == CText::Get(CText::TheText, 0, "FEM_ON") || std::string_view(ptr) == CText::Get(CText::TheText, 0, "FEM_OFF"))
                        {
                            *(char**)&regs.esi = const_cast<char*>(CText::GetFrameLimiterText());
                        }
                    }
                    else if (cachedAction == 0x1A)
                    {
                        if (std::string_view(ptr) == CText::Get(CText::TheText, 0, "FEM_ON") || std::string_view(ptr) == CText::Get(CText::TheText, 0, "FEM_OFF"))
                        {
                            *(char**)&regs.esi = const_cast<char*>(CText::GetCutsceneBordersText());
                        }
                    }
                }
            });

            pattern = hook::pattern("8A 46 ? 84 C0 0F 94 C2 8B CE");
            injector::MakeNOP(pattern.get_first(), 13, true);
            static auto ProcessOnOffMenuOptionsHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                regs.ecx = regs.esi;
                auto& pref = FrontendMenuManager->m_bWidescreenOn;

                auto menuDirection = 1;
                if (*(int8_t*)(regs.esp + 0x8) == -1)
                    menuDirection = -1;
                pref += menuDirection;

                if (pref > CutsceneBordersMode::Both)
                    pref = CutsceneBordersMode::Off;
                if (pref < CutsceneBordersMode::Off)
                    pref = CutsceneBordersMode::Both;
            });

            pattern = hook::pattern("8A 46 ? 84 C0 0F 94 C0 8B CE 88 46 ? E8 ? ? ? ? 5F 5E 8A C3");
            injector::MakeNOP(pattern.get_first(), 13, true);
            static auto ProcessOnOffMenuOptionsHook2 = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                regs.ecx = regs.esi;
                auto& pref = FrontendMenuManager->m_bPrefsFrameLimiter;

                auto menuDirection = 1;
                if (*(int8_t*)(regs.esp + 0x8) == -1)
                    menuDirection = -1;
                pref = NextFrameLimiter(pref, menuDirection);
            });

            pattern = hook::pattern("75 ? 80 3D ? ? ? ? ? 74 ? B9");
            injector::MakeNOP(pattern.get_first(), 2, true);

            pattern = hook::pattern("7A ? 57 6A ? E8");
            injector::MakeNOP(pattern.get_first(), 2, true);

            pattern = hook::pattern("E8 ? ? ? ? 83 C4 ? 39 1D ? ? ? ? 75 ? 89 3D");
            hbRsEventHandler.fun = injector::MakeCALL(pattern.get_first(0), RsEventHandler).get();

            pattern = hook::pattern("E8 ? ? ? ? 83 C4 ? E8 ? ? ? ? E8 ? ? ? ? E8 ? ? ? ? 8B CE");
            static auto DrawFrontEndHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext&)
            {
                LimitMenuFrame();
            });
            DrawMenuHook = safetyhook::create_inline(pattern.get_first<uint8_t>(-19), DrawMenuWithIndicators);
        };
    }
} Menu;
