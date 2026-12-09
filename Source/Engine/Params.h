#pragma once

#include "PbPlugin.h"
#include "Chain.h"

/** Host-Parameter des Strips: Ein-/Ausgang, je Modul An/Aus und die Parameter der eingebetteten Plugins (verknüpft:
    ein Wert, zwei Sichten). IDs nie ändern (gespeicherte Projekte und Presets). */
namespace pbv
{
    void addParameters (pb::Layout&, const std::array<EmbeddedModule*, maxModules>& embedded);

    namespace gid
    {
        inline const char* input = "input";
        inline const char* output = "output";
    }

    /** Standard: welche Module ohne Preset an sind (Grundkette für Gesang ohne Effekte). */
    bool defaultOn (const juce::String& moduleId);
}
