#pragma once
#include "FixSettings.hpp"
#include <algorithm>
#include <atomic>
#include <fstream>
#include <functional>
#include <iterator>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

// The .cfg in a layout that is quick to read: the settings by topic, one line each with its value, what it does, what
// it accepts and [the default]. The settings library (asi_settings) writes the file in a long form of its own when the
// plugin adds settings and whenever one changes; this lays it out again after that. The values are the ones the library
// wrote; only the comments and the order are ours.
namespace CfgLayout
{
    struct Entry
    {
        std::string_view id;     // empty: the title of a topic
        std::string_view text;
        std::string_view values = {}; // empty: taken from the settings description
    };

    // The file's order. A setting that isn't listed here goes to the end, with its menu name
    inline constexpr Entry Entries[] = {
        { "", "HUD size (1.0 = original game size)" },
        { "MAIN.HudWidthScale", "HUD width" },
        { "MAIN.HudHeightScale", "HUD height" },
        { "MAIN.HudTopRightWidthScale", "Top-right block width, times HUD width" },
        { "MAIN.HudTopRightHeightScale", "Top-right block height, times HUD height" },
        { "MAIN.ZoneNameWidthScale", "Area name width" },
        { "MAIN.ZoneNameHeightScale", "Area name height" },
        { "MAIN.VehicleNameWidthScale", "Vehicle name width" },
        { "MAIN.VehicleNameHeightScale", "Vehicle name height" },
        { "MAIN.SubtitlesScale", "Subtitle size" },
        { "MAIN.RadarWidth", "Radar width, original game 94" },
        { "MAIN.RadarHeight", "Radar height, original game 76" },
        { "MAIN.HudAspectRatioConstraint", "HUD area on wide screens", "Auto, or e.g. 16:9" },

        { "", "HUD layout" },
        { "MAIN.ProportionalWeaponIcon", "Weapon icon always keeps its shape" },
        { "MAIN.KeepMoneyAndWantedInPlace", "Money and stars stay put when max health grows" },
        { "MAIN.CompactHealthBar", "Health bar never gets longer than at the start" },
        { "MAIN.ExtraHealthColor", "Color health over 100 (needs CompactHealthBar)" },
        { "MAIN.ExtraHealthColorRGB", "That second color", "#RRGGBB" },

        { "", "Cutscenes and videos" },
        { "MAIN.CutsceneBorders", "Black bars" },
        { "MAIN.CutsceneBordersShape", "Cutscene picture on wide screens" },
        { "MAIN.AnimatedCutsceneBorders", "Black bars slide in and out" },
        { "MAIN.AnimatedCutsceneReframing", "Picture moves along with the bars; off: at once on a camera cut" },
        { "MAIN.SmoothCutsceneFOV", "Field of view eases at scene start and end, unless the camera cuts" },
        { "MAIN.FMVWidescreenMode", "Videos" },
        { "MAIN.SkipIntro", "Skip the logo videos" },

        { "", "Menus and frame rate" },
        { "MAIN.MenuAspectRatioConstraint", "Menu shape", "Auto, or e.g. 16:9" },
        { "MAIN.FPSLimit", "Frame rate limit", "fps, 0=Off" },
        { "MAIN.FPSLimitMenus", "Menu frame limit", "fps, 0=Off, -1=same as the game" },
        { "MAIN.FullscreenMap", "Pause menu map fills the screen" },

        { "", "Camera" },
        { "MAIN.FOVFactor", "Field of view, 1.0 = original" },
        { "MAIN.VCSCamShake", "Camera shakes at speed, like Vice City Stories" },
        { "MAIN.VCSCamShakeMinSpeed", "Speed where the shake starts" },
        { "MAIN.VCSCamShakeIntensity", "Shake strength" },
        { "MAIN.DisableWhiteCrosshairDot", "Hide the white dot of the crosshair" },

        { "", "Graphics" },
        { "MAIN.AntiAliasing", "Smoothing, MSAA is in the game's menu" },
        { "MAIN.SmoothSky", "Sky without color bands" },
        { "MAIN.DisableSpeedBlur", "No motion blur in fast vehicles" },
        { "MAIN.TransparentMenu", "Blurred game behind the pause menu" },
        { "MAIN.ReplaceTextShadowWithOutline", "Text outline" },

        { "", "Game" },
        { "MAIN.LockRadioStation", "Vehicles keep your last radio station" },
        { "MAIN.CheckForUpdates", "Ask fusionfix.io for a newer version at start" },

        { "", "Compatibility (change only if something doesn't work)" },
        { "MAIN.HideAABug", "Hide edge lines" },
        { "MAIN.TextLanguage", "Menu text language", "auto, en, fr, de, it, es" },
        { "MAIN.PluginsMenu", "Plugins entry in the Options menu" },
        { "MAIN.FOVMenu", "Field of View row in Display Setup" },
        { "MAIN.CutsceneBordersMenu", "Cutscene Borders row in Display Setup" },
    };

    constexpr size_t Width = 100; // the length of a topic's title line
    // A line of the header the library writes: only a file with it is laid out again
    constexpr std::string_view LibraryHeader = "; Change the settings here or in FusionFixHub;";
    // A line of the header of the layout before this one (with [MISC] and [GRAPHICS] sections): laid out again too
    constexpr std::string_view OldHeader = "(restart) = takes effect the next time the game starts.";
    constexpr size_t ValueWidth = 11; // the widest value the column makes room for: "#RRGGBBAA"

    // What a setting accepts, from its description
    inline std::string Values(const asi_settings::Setting& s, const asi_settings::Texts& english)
    {
        std::string out;
        auto add = [&out](const std::string& part)
        {
            if (!out.empty())
                out += ", ";
            out += part;
        };
        if ((s.type == asi_settings::Type::Int || s.type == asi_settings::Type::Float) && s.min && s.max)
        {
            std::string range = asi_settings::text::FormatNumber(*s.min) + "-" + asi_settings::text::FormatNumber(*s.max);
            if (!s.unit.empty())
                range += (s.unit == "%" ? "" : " ") + s.unit;
            add(range);
        }
        for (const auto& choice : s.choices)
        {
            const std::string value = asi_settings::detail::ValueToText(s, choice.value);
            const std::string label = choice.label.empty() ? value : english.Resolve(choice.label);
            add(label == value ? value : value + "=" + label);
        }
        return out;
    }

    inline std::string DefaultText(const asi_settings::Setting& s)
    {
        if (s.type == asi_settings::Type::Bool)
            return (s.defaultValue.IsBool() ? s.defaultValue.boolean : s.defaultValue.number != 0) ? "1" : "0";
        return asi_settings::detail::ValueToText(s, s.defaultValue);
    }

    // A line without a value (saved half typed, say) reads as one whose value is the comment behind it, and the
    // library keeps and writes that text back like any value it can't read, even after the line has been fixed by
    // hand. For such a value: what was typed in front of the comment, which may be nothing
    inline std::optional<std::string> WithoutComment(const asi_settings::Setting& s, std::string_view value)
    {
        const size_t at = value.find(';');
        if (at == std::string_view::npos || (at != 0 && value.find(" [" + DefaultText(s) + "]") == std::string_view::npos))
            return std::nullopt;
        std::string_view typed = value.substr(0, at);
        while (!typed.empty() && (typed.back() == ' ' || typed.back() == '\t'))
            typed.remove_suffix(1);
        return std::string(typed);
    }

    // Sets such values again, which makes the library forget the text: to what was typed, else to the value it has in
    // effect. True when the file had any
    inline bool Repair(asi_settings::Plugin& settings, const asi_settings::CfgFile& file)
    {
        bool repaired = false;
        for (const auto& s : settings.GetDescription().settings)
        {
            const std::string* value = file.Find(s.section, s.key);
            const auto typed = value ? WithoutComment(s, *value) : std::nullopt;
            if (!typed)
                continue;
            if (typed->empty() || settings.Set(s.id, *typed, true) != ASI_SETTINGS_OK)
                settings.Set(s.id, settings.Wanted(s.id), true);
            repaired = true;
        }
        return repaired;
    }

    inline std::string Title(std::string_view text)
    {
        std::string line = "; === " + std::string(text) + " ";
        if (line.size() < Width)
            line.append(Width - line.size(), '=');
        return "\r\n" + line + "\r\n";
    }

    // The whole file, from the one that was read. stored: the value of a setting the file doesn't have by its name
    inline std::string Layout(const asi_settings::Description& description, const asi_settings::Texts& english,
        const asi_settings::CfgFile& file, const std::function<std::string(const asi_settings::Setting&)>& stored)
    {
        struct Row { std::string section, key, value, comment; };
        struct Block { std::string_view title; std::vector<Row> rows; };
        std::vector<Block> blocks;

        auto written = [](const asi_settings::Setting& s) { return s.HasValue() && s.storage == "cfg"; };
        auto add = [&](const asi_settings::Setting& s, std::string_view text, std::string_view values)
        {
            const std::string* read = file.Find(s.section, s.key);
            std::string value = asi_settings::detail::Quote(read ? *read : stored(s));
            if (value.empty())
                value = "\"\""; // or the comment behind it would be read as the value
            std::string comment(text);
            const std::string accepted = values.empty() ? Values(s, english) : std::string(values);
            if (!accepted.empty())
                comment += ": " + accepted;
            comment += " [" + DefaultText(s) + "]";
            if (s.apply == "restart")
                comment += " (restart)";
            blocks.back().rows.push_back({ s.section, s.key, value, comment });
        };

        for (const auto& entry : Entries)
        {
            if (entry.id.empty())
                blocks.push_back({ entry.text, {} });
            else if (const auto s = description.Find(entry.id); s && written(*s))
                add(*s, entry.text, entry.values);
        }
        blocks.push_back({ "Other", {} });
        for (const auto& s : description.settings)
        {
            if (written(s) && std::none_of(std::begin(Entries), std::end(Entries), [&s](const Entry& e) { return asi_settings::text::IEquals(e.id, s.id); }))
            {
                const std::string label = english.Resolve(s.label);
                add(s, label, {});
            }
        }

        std::string out = "; GTA San Andreas Fusion Fix settings. Switches: 0 = off, 1 = on.\r\n"
                          "; [x] = default. (restart) = applies the next time the game starts.\r\n";
        // Entries before the first section stay there
        for (const auto& section : file.sections)
        {
            if (section.name.empty())
            {
                for (const auto& e : section.entries)
                    out += e.key + " = " + asi_settings::detail::Quote(e.value) + "\r\n";
            }
        }

        std::string section;
        auto enter = [&](const std::string& name)
        {
            if (!asi_settings::text::IEquals(name, section))
            {
                section = name;
                out += "\r\n[" + section + "]\r\n";
            }
        };
        // One column for the comments of the whole file
        size_t keyWidth = 0, valueWidth = 0;
        for (const auto& block : blocks)
        {
            for (const auto& row : block.rows)
            {
                keyWidth = std::max(keyWidth, row.key.size());
                if (row.value.size() <= ValueWidth) // a longer one moves only its own comment
                    valueWidth = std::max(valueWidth, row.value.size());
            }
        }
        // All settings are in one section, whose line goes above the first topic
        for (const auto& block : blocks)
        {
            if (!block.rows.empty())
            {
                enter(block.rows.front().section);
                break;
            }
        }
        for (const auto& block : blocks)
        {
            if (block.rows.empty())
                continue;
            out += Title(block.title);
            for (const auto& row : block.rows)
            {
                enter(row.section);
                std::string line = row.key + std::string(keyWidth - row.key.size(), ' ') + " = " + row.value;
                if (row.value.size() < valueWidth)
                    line.append(valueWidth - row.value.size(), ' ');
                out += line + " ; " + row.comment + "\r\n"; // one line each, however long
            }
        }

        // Entries this version has no setting for are kept
        auto known = [&description](const std::string& id)
        {
            if (description.Find(id))
                return true;
            for (const auto& s : description.settings)
            {
                for (const auto& alias : s.aliases)
                {
                    if (asi_settings::text::IEquals(alias, id))
                        return true;
                }
            }
            return false;
        };
        bool titled = false;
        for (const auto& old : file.sections)
        {
            if (old.name.empty())
                continue;
            for (const auto& e : old.entries)
            {
                if (known(old.name + "." + e.key))
                    continue;
                if (!titled)
                {
                    out += Title("Not used by this version (kept)");
                    section.clear();
                    titled = true;
                }
                enter(old.name);
                out += e.key + " = " + asi_settings::detail::Quote(e.value) + "\r\n";
            }
        }
        return out;
    }

    // Lays the settings file out again if the library (or an editor using it) wrote it since. A file that is laid out
    // already, or written by hand, stays as it is; only at start is a line that lost its value repaired in it (not
    // while the game runs, when an editor may be in the middle of that line)
    inline void Tidy(bool starting = false)
    {
        try
        {
            static std::mutex mutex;
            const std::lock_guard lock(mutex);
            auto& settings = FixSettings();
            const std::filesystem::path path = settings.CfgPath();
            auto read = [&path]()
            {
                std::ifstream file(path, std::ios::binary);
                return std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
            };
            std::string content = read();
            // (a place the user can't write to is left to the library, which writes its fallback instead)
            if (!asi_settings::UserCanWrite(path))
                return;
            const bool written = content.find(LibraryHeader) != std::string::npos || content.find(OldHeader) != std::string::npos;
            if (!written && !starting)
                return;
            if (Repair(settings, asi_settings::ParseCfg(content)))
                content = read(); // as the library wrote it now
            else if (!written)
                return;
            asi_settings::Texts english = settings.GetTexts();
            english.Select("en");
            const std::string tidy = Layout(settings.GetDescription(), english, asi_settings::ParseCfg(content),
                [&settings](const asi_settings::Setting& s) { return settings.Wanted(s.id); });
            if (read() == content) // not over a change made in between
                asi_settings::WriteFileAtomic(path, tidy);
        }
        catch (...) // the file then stays as the library wrote it
        {
        }
    }

    // Now, and after each change (the library has written the file by the time it tells)
    inline void Install()
    {
        Tidy(true);
        const AsiSettingsApi* api = FixSettings().Api();
        if (!api || !api->Subscribe)
            return;
        api->Subscribe([](void*, const char*)
        {
            // Once for any number of changes made together (a preset), on the game's main thread
            static std::atomic_bool pending;
            if (!pending.exchange(true))
            {
                RWGTA::GameThread::Post([]()
                {
                    pending = false;
                    Tidy();
                });
            }
        }, nullptr);
    }
}
