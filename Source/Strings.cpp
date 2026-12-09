// FH Vocal Strip: Wörterbuch Englisch/Deutsch (Schlüssel, Englisch, Deutsch). Anleitung: PB Kit\I18N.md.
#include "PbI18n.h"
#include "Modules/EmbeddedStrings.h"
#include <map>
#include <string>

namespace
{
const pb::i18n::Table& stripStrings()
{
    using Table = pb::i18n::Table;
    static const Table table {
        // Host-Parameter
        { "p.input",             "Input",                     "Eingang" },
        { "p.output",            "Output",                    "Ausgang" },
        { "p.moduleOn",          "On",                        "An" },

        // Oberfläche
        { "strip.presets",       "Vocal preset",              "Vocal-Preset" },
        { "strip.mode",          "Mode",                      "Modus" },
        { "strip.live",          "Live",                      "Live" },
        { "strip.record",        "Recording",                 "Aufnahme" },
        { "strip.live.hint",     "Lowest latency for singing in",          "Geringste Latenz zum Einsingen" },
        { "strip.record.hint",   "Best quality, more latency",             "Beste Qualität, mehr Latenz" },
        { "strip.latency",       "Latency",                   "Latenz" },
        { "strip.samples",       "samples",                   "Samples" },
        { "strip.on",            "On",                        "An" },
        { "strip.moduleLatency", "Module latency {0}",        "Modul-Latenz {0}" },
        { "strip.hint",          "Click a module to load it below · Live ↔ Recording keeps your preset",
                                 "Klick auf ein Modul lädt es darunter · Live ↔ Aufnahme behält dein Preset" },
        { "strip.mode.tip",      "Live: lowest latency for singing in. Recording: best quality, more latency. Not part of presets.",
                                 "Live: geringste Latenz zum Einsingen. Aufnahme: beste Qualität, mehr Latenz. Gehört nicht zum Preset." },

        // Kachelnamen (gekürzt)
        { "tile.dn",             "Denoise",                   "Denoise" },
        { "tile.gate",           "Gate",                      "Gate" },
        { "tile.tune",           "Tune",                      "Tune" },
        { "tile.eq",             "EQ 2",                      "EQ 2" },
        { "tile.deess",          "De-Esser",                  "De-Esser" },
        { "tile.comp",           "Comp",                      "Comp" },
        { "tile.sat",            "Saturation",                "Saturation" },
        { "tile.ens",            "Ensemble",                  "Ensemble" },
        { "tile.dly",            "Delay 2",                   "Delay 2" },
        { "tile.rvb",            "Reverb 2",                  "Reverb 2" },
        { "tile.lim",            "Limiter",                   "Limiter" },

        // Richtungen (Preset-Kategorien)
        { "cat.rap",             "Rap / Trap",                "Rap / Trap" },
        { "cat.pop",             "Pop / R&B",                 "Pop / R&B" },
        { "cat.rock",            "Rock / Live band",          "Rock / Live-Band" },
        { "cat.speech",          "Podcast / Speech",          "Podcast / Sprache" },

        // Presets
        { "preset.rapUpFront",   "Rap Up Front",              "Rap nach vorne" },
        { "preset.trapHardTune", "Trap Hard Tune",            "Trap Hard-Tune" },
        { "preset.rapAdlibs",    "Ad-libs",                   "Ad-libs" },
        { "preset.popShine",     "Pop Shine",                 "Pop-Glanz" },
        { "preset.rnbSmooth",    "R&B Smooth",                "R&B weich" },
        { "preset.popBallad",    "Ballad",                    "Ballade" },
        { "preset.rockPower",    "Rock Power",                "Rock kraftvoll" },
        { "preset.liveBand",     "Live Band",                 "Live-Band" },
        { "preset.podcastClean", "Podcast Clean",             "Podcast sauber" },
        { "preset.radioVoice",   "Radio Voice",               "Radiostimme" },
    };
    return table;
}
}

/** Wörterbuch: erst die eingebetteten Plugins (Strings.cpp der Plugin-Repos), dann der Strip - spätere Einträge
    überschreiben frühere. Gleiche Schlüssel mit anderem Text benennt tools/import_modules.py im Modul um. */
const pb::i18n::Table& pb::i18n::pluginStrings()
{
    static const Table table = []
    {
        Table all;
        std::map<std::string, size_t> index;
        auto tables = pbv::embeddedStrings();
        tables.push_back (&stripStrings());
        for (auto* t : tables)
            for (auto& e : *t)
            {
                const auto it = index.find (e.key);
                if (it != index.end())
                    all[it->second] = e;
                else
                {
                    index[e.key] = all.size();
                    all.push_back (e);
                }
            }
        return all;
    }();
    return table;
}
