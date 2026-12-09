#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <vector>

/** FH Vocal Strip: Beschreibung der Module (die eingebetteten Plugins, eingebunden per tools/import_modules.py).

    Die Kette ist fest: alle Module in der Reihenfolge von modules(), jedes kann an oder aus sein. Die Parameter der
    Module sind die Parameter der Plugins selbst (Engine/Embedded.h); der Strip legt sie als verknüpfte Host-Parameter
    "<modul>_<id>" an - außer den Latenz-Parametern, die der Schalter Live | Aufnahme verwaltet. */
namespace pbv
{
    constexpr int maxModules = 11;

    /** Live | Aufnahme: ein Parameter eines Moduls, der die Latenz bestimmt, mit seinem Wert je Modus (Anzeige-Einheit:
        ms, Index bei Auswahl). Diese Parameter sind keine Host-Parameter des Strips: Presets lassen sie unberührt. */
    struct LatencySetting
    {
        juce::String param;
        float live = 0.0f, record = 0.0f;
    };

    enum class Mode { live = 0, record = 1 };

    struct ModuleInfo
    {
        juce::String id;            // "tune"
        juce::String nameKey;       // "m.tune"
        juce::uint32 colour = 0;    // Plugin-Farbe pc
        bool kit = false;           // pb::Processor (Kit) oder eigener juce::AudioProcessor
        std::vector<LatencySetting> latency;
        juce::StringArray paramIds; // Parameter des Plugins ohne Bypass, ohne Latenz-Parameter (= Host-Parameter)

        bool isLatencyParam (const juce::String& p) const
        {
            for (auto& l : latency)
                if (l.param == p)
                    return true;
            return false;
        }
    };

    /** Alle Module in der Reihenfolge der Kette (Index = Modultyp). */
    const std::vector<ModuleInfo>& modules();
    int moduleIndex (const juce::String& id);
    inline int numModules() { return (int) modules().size(); }

    /** Volle Parameter-ID "<modul>_<param>". */
    inline juce::String paramId (const ModuleInfo& m, const juce::String& p) { return m.id + "_" + p; }
    inline juce::String onId (const ModuleInfo& m) { return m.id + "_on"; }
}
