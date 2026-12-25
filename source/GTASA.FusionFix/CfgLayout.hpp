#pragma once
#include "FixSettings.hpp"
#include <algorithm>
#include <atomic>
#include <fstream>
#include <functional>
#include <iterator>
#include <mutex>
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
        { "MAIN.AnimatedCutsceneBorders", "Black bars slide in and out" },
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

    constexpr size_t Width = 100; // the longest line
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

    // Appends a setting's line, its comment going on in further comment lines when it doesn't fit
    inline void Wrap(std::string& out, std::string line, std::string_view comment)
    {
        const size_t column = line.size() - 2; // where the ';' is
        bool first = true;
        while (!comment.empty())
        {
            const size_t space = comment.find(' ');
            const std::string_view word = comment.substr(0, space);
            comment.remove_prefix(space == std::string_view::npos ? comment.size() : space + 1);
            if (!first && line.size() + 1 + word.size() > Width)
            {
                out += line + "\r\n";
                line = std::string(column, ' ') + "; ";
                first = true;
            }
            if (!first)
                line += ' ';
            line += word;
            first = false;
        }
        out += line + "\r\n";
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
                valueWidth = std::max(valueWidth, std::min(row.value.size(), ValueWidth));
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
                Wrap(out, line + " ; ", row.comment);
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
    // already, or written by hand, stays as it is
    inline void Tidy()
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
            const std::string content = read();
            // (a place the user can't write to is left to the library, which writes its fallback instead)
            if ((content.find(LibraryHeader) == std::string::npos && content.find(OldHeader) == std::string::npos) || !asi_settings::UserCanWrite(path))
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
        Tidy();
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
