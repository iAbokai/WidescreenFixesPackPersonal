module;

#include <stdafx.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

export module Timer;

export namespace CTimer
{
    GameRef<unsigned int> m_snTimeInMilliseconds([]() -> unsigned int*
    {
        auto pattern = hook::pattern("A1 ? ? ? ? 2B 46 ? 85 C0 89 44 24 ? DB 44 24 ? 7D ? D8 05 ? ? ? ? DA 76");
        return *pattern.get_first<unsigned int*>(1);
    });

    GameRef<unsigned int> m_snTimeInMillisecondsPauseMode([]() -> unsigned int*
    {
        auto pattern = hook::pattern("A1 ? ? ? ? 2B C2 01 44 8E");
        return *pattern.get_first<unsigned int*>(1);
    });

    GameRef<float> ms_fTimeStep([]() -> float*
    {
        auto pattern = hook::pattern("C7 05 ? ? ? ? ? ? ? ? C7 05 ? ? ? ? ? ? ? ? C7 05 ? ? ? ? ? ? ? ? FF 15");
        return *pattern.get_first<float*>(2);
    });
}

// The recorder of the frames and the two experiments for the dancing stutter at 30 fps. All of it is off unless a file named
// FusionFix_Frames.txt is next to the game's executable (looked for once, when the game starts; the file can be empty).
// Then every frame is kept in memory (the last 36000: 20 minutes at 30 fps), with nothing written until it is asked for, so
// that the recording does not disturb the frames: the time CTimer::Update was made, the time step and clock of the game,
// when the frame came to the limiter and when it was let go, and what the window manager says about the display. The
// records are written to FusionFix_Frames.csv when the pause menu opens, when the game ends and on Ctrl+Shift+F12.
// Ctrl+Shift+F9 and Ctrl+Shift+F10 switch the experiments on and off while the game runs (a text in the game's help box
// says which):
//   exact step: the game's time step is the display's interval (two refreshes at 30 fps, 33.333 ms) and not what the
//               clock measured, which is 33.3 plus or minus a millisecond whose size is the frame's work
//   open gate:  the game's own wait of 1000 / maxFPS ms for the frame to start, which counts whole milliseconds (33 at
//               30 fps, and so a frame of 33.3 ms is held for the clock's next millisecond), is made short; the limiter
//               still waits for the frame at the end
export namespace FrameTrace
{
    constexpr int ExactStep = 1;
    constexpr int OpenGate = 2;

    struct Record
    {
        double update = 0.0;                // when CTimer::Update was made (ms, from the performance counter)
        double arrive = 0.0;                // when the frame came to the limiter
        double released = 0.0;              // when the limiter let it go
        double slot = 0.0;                  // the time the limiter aimed at (the middle of a refresh interval, or the clock's)
        double vblank = 0.0;                // a refresh of the display, as the window manager says
        double period = 0.0;                // the refresh's length
        float step = 0.0f;                  // the game's time step in this frame (1.0 = 20 ms)
        float stepGame = 0.0f;              // what CTimer::Update made of it
        float carry = 0.0f;                 // the milliseconds the game's clock has lost
        uint32_t clock = 0;                 // the game's clock
        uint32_t counter = 0;               // the game's frame counter
        unsigned long long refresh = 0;     // the window manager's counts: refreshes, the one the last frame was shown in,
        unsigned long long displayedRefresh = 0;
        unsigned long long dropped = 0;     // frames dropped, missed, late
        unsigned long long missed = 0;
        unsigned long long late = 0;
        int cadence = 0;                    // refreshes a frame, 0 when the limiter follows the clock
        int lateness = 0;                   // how much the game has been late
        int modes = 0;                      // the experiments that were on
        bool filled = false;                // the limiter has written its part
    };

    struct State
    {
        bool on = false;
        bool initialised = false;
        int modes = 0;
        double scheduled = 0.0;
        double frequency = 0.0;
        std::vector<Record> ring;
        size_t next = 0;
        size_t count = 0;
        void (__cdecl* help)(const char*, bool, bool, bool) = nullptr;  // CHud::SetHelpMessage
    };

    State& Get()
    {
        static State state;
        return state;
    }

    constexpr size_t Capacity = 36000;

    bool Enabled() { return Get().on; }
    int Modes() { return Get().modes; }

    // The time in milliseconds
    double Now()
    {
        State& s = Get();
        if (s.frequency == 0.0)
        {
            LARGE_INTEGER frequency;
            QueryPerformanceFrequency(&frequency);
            s.frequency = static_cast<double>(frequency.QuadPart) / 1000.0;
        }
        LARGE_INTEGER counter;
        QueryPerformanceCounter(&counter);
        return static_cast<double>(counter.QuadPart) / s.frequency;
    }

    // At the start of the game, before the other plugins hook the help box's function
    void Init()
    {
        State& s = Get();
        if (s.initialised)
            return;
        s.initialised = true;
        char path[MAX_PATH]{};
        GetModuleFileNameA(nullptr, path, MAX_PATH);
        if (auto slash = strrchr(path, '\\'))
            slash[1] = 0;
        strcat_s(path, "FusionFix_Frames.txt");
        if (GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES)
            return;
        s.ring.assign(Capacity, Record{});
        s.on = true;
        try
        {
            auto help = hook::pattern("A0 ? ? ? ? 84 C0 0F 85 4F");
            if (help.size())
                s.help = reinterpret_cast<decltype(s.help)>(help.get_first());
        }
        catch (...)
        {
        }
    }

    // What the limiter says the interval of the next frame is on the display (0: the limiter does not know)
    void SetScheduled(double ms) { Get().scheduled = ms; }
    double Scheduled() { return Get().scheduled; }

    // A frame's start: CTimer::Update and the game's steps are done
    void Begin(double update, float stepGame, float step, uint32_t clock, uint32_t counter, float carry)
    {
        State& s = Get();
        if (!s.on)
            return;
        Record& r = s.ring[s.next];
        r = Record{};
        r.update = update;
        r.stepGame = stepGame;
        r.step = step;
        r.clock = clock;
        r.counter = counter;
        r.carry = carry;
        r.modes = s.modes;
        s.next = (s.next + 1) % s.ring.size();
        s.count = std::min(s.count + 1, s.ring.size());
    }

    // The record of the frame that is being made, until the limiter has written its part
    Record* Current()
    {
        State& s = Get();
        if (!s.on || s.count == 0)
            return nullptr;
        Record& r = s.ring[(s.next + s.ring.size() - 1) % s.ring.size()];
        return r.filled ? nullptr : &r;
    }

    void Dump()
    {
        State& s = Get();
        if (!s.on || s.count == 0)
            return;
        char path[MAX_PATH]{};
        GetModuleFileNameA(nullptr, path, MAX_PATH);
        if (auto slash = strrchr(path, '\\'))
            slash[1] = 0;
        strcat_s(path, "FusionFix_Frames.csv");
        FILE* out = nullptr;
        if (fopen_s(&out, path, "w") || !out)
            return;
        fprintf(out, "n,update_ms,step,step_game,clock,counter,carry,arrive_ms,released_ms,slot_ms,vblank_ms,period_ms,refresh,displayed_refresh,dropped,missed,late,cadence,lateness,modes\n");
        const size_t first = (s.next + s.ring.size() - s.count) % s.ring.size();
        const double origin = s.ring[first].update;
        auto relative = [&](double t) { return t > 0.0 ? t - origin : 0.0; };
        for (size_t i = 0; i < s.count; ++i)
        {
            const Record& r = s.ring[(first + i) % s.ring.size()];
            fprintf(out, "%zu,%.3f,%.5f,%.5f,%u,%u,%.3f,%.3f,%.3f,%.3f,%.3f,%.4f,%llu,%llu,%llu,%llu,%llu,%d,%d,%d\n",
                i, r.update - origin, r.step, r.stepGame, r.clock, r.counter, r.carry, relative(r.arrive), relative(r.released), relative(r.slot),
                relative(r.vblank), r.period, r.refresh, r.displayedRefresh, r.dropped, r.missed, r.late, r.cadence, r.lateness, r.modes);
        }
        fclose(out);
    }

    // A line in the game's help box
    void Say(const char* text)
    {
        State& s = Get();
        if (s.help)
        {
            static char buffer[64];
            strcpy_s(buffer, text);
            s.help(buffer, false, false, false);
        }
        else
            MessageBeep(MB_OK);
    }

    // Ctrl+Shift+F9 and F10 switch the experiments, F12 writes the records; once a frame
    void Keys()
    {
        static bool held[3]{};
        static const int keys[3] = { VK_F9, VK_F10, VK_F12 };
        State& s = Get();
        DWORD process = 0;
        if (HWND foreground = GetForegroundWindow())
            GetWindowThreadProcessId(foreground, &process);
        const bool active = process == GetCurrentProcessId() && (GetAsyncKeyState(VK_CONTROL) & 0x8000) && (GetAsyncKeyState(VK_SHIFT) & 0x8000);
        for (int i = 0; i < 3; ++i)
        {
            const bool down = active && (GetAsyncKeyState(keys[i]) & 0x8000);
            if (down && !held[i])
            {
                if (i == 0)
                {
                    s.modes ^= ExactStep;
                    Say((s.modes & ExactStep) ? "FF EXACT STEP ON" : "FF EXACT STEP OFF");
                }
                else if (i == 1)
                {
                    s.modes ^= OpenGate;
                    Say((s.modes & OpenGate) ? "FF OPEN GATE ON" : "FF OPEN GATE OFF");
                }
                else
                {
                    Dump();
                    Say("FF FRAMES WRITTEN");
                }
            }
            held[i] = down;
        }
    }
}
