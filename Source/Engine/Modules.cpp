// FH Vocal Strip: die 11 Module. Jedes ist wortwörtlich ein ganzes Plugin (Prozessor, Editor, Wörterbuch aus dem
// Plugin-Repo, beim Konfigurieren per tools/import_modules.py eingebunden), eingebettet über Engine/Embedded.h.
// Parameter und Farbe kommen aus dem Plugin selbst; der Strip legt nur fest, welche Parameter Live | Aufnahme stellt.
#include "ModuleSpec.h"
#include "Embedded.h"
#include "Modules/Embedded.h"

using namespace juce;

namespace pbv
{
    namespace
    {
        /** Live | Aufnahme je Modul (Werte in Anzeige-Einheit; Stufen im Code der Plugins nachgesehen):
              Vocal Denoise  quality   2 = Live (FFT 256 bei 48 kHz)      | 1 = Hohe Qualität (FFT 1024, feinere Auflösung)
              Vocal Gate     lookahead aus                                 | 1,5 ms (öffnet vor dem Einsatz, kein Abschneiden)
              Tune           mode      0 = Live (20 ms Vorausschau)        | 1 = Qualität (40 ms, sauberere Tonhöhe)
              EQ 2           phase     0 = ohne Latenz                     | 1 = linearphasig, lpq 1 = Mittel (4096 Taps)
              De-Esser       lookahead 0 ms                                | 3 ms (fängt S-Laute vor dem Einsatz)
              Saturation 2   os        0 = aus                             | 1 = 2x (weniger Aliasing)
              Vocal Limiter  lookahead 0,1 ms (kleinster Wert)             | 3 ms (weicher, ohne Übersteuern)
            Compressor, Ensemble, Delay und Reverb haben keine Latenz. EQ 2 im Aufnahme-Modus bewusst "Mittel" statt
            "Hoch": halbe Latenz (43 statt 85 ms) bei für Gesang ausreichender Auflösung (12 Hz). */
        std::vector<LatencySetting> latencyOf (const String& id)
        {
            if (id == "dn")    return { { "quality", 2.0f, 1.0f } };
            if (id == "gate")  return { { "lookahead", 0.0f, 1.5f } };
            if (id == "tune")  return { { "mode", 0.0f, 1.0f } };
            if (id == "eq")    return { { "phase", 0.0f, 1.0f }, { "lpq", 1.0f, 1.0f } };
            if (id == "deess") return { { "lookahead", 0.0f, 3.0f } };
            if (id == "sat")   return { { "os", 0.0f, 1.0f } };
            if (id == "lim")   return { { "lookahead", 0.1f, 3.0f } };
            return {};
        }
    }

    const std::vector<ModuleInfo>& modules()
    {
        static const std::vector<ModuleInfo> list = []
        {
            std::vector<ModuleInfo> m;
            for (auto& id : embeddedIds())
            {
                ModuleInfo info;
                info.id = id;
                info.nameKey = "m." + id;
                info.kit = embeddedIsKit (id);
                info.latency = latencyOf (id);

                // Parameter und Farbe: einmal eine Instanz anlegen und lesen
                EmbeddedModule prototype (id);
                for (auto* p : prototype.parameters())
                    if (! info.isLatencyParam (p->getParameterID()))
                        info.paramIds.add (p->getParameterID());
                if (auto* k = prototype.kitProcessor())
                    info.colour = k->getPluginColour().getARGB();
                else
                    info.colour = ds::alu::pluginColour (pb::i18n::lookup (info.nameKey, pb::Language::english)).getARGB();
                jassert (m.size() < (size_t) maxModules);
                m.push_back (std::move (info));
            }
            return m;
        }();
        return list;
    }

    int moduleIndex (const String& id)
    {
        const auto& m = modules();
        for (size_t i = 0; i < m.size(); ++i)
            if (m[i].id == id)
                return (int) i;
        return -1;
    }
}
