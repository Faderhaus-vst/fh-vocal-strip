#include "StripView.h"
#include "../StripProcessor.h"
#include "FhChain.h"
#include "PbLayout.h"

using namespace juce;

namespace pbv
{
    namespace
    {
        namespace chain = pb::chain;
        namespace pro = pb::pro;

        /** Kachel je Modul: Kurzname (Wörterbuch) und Farbe. Farben aus palette.json der Profi-Linie; Denoise und
            Ensemble haben dort noch keine und bekommen die vorläufigen Farben aus dem Vocal-Strip-Handoff. */
        struct TileLook
        {
            const char* id;
            const char* shortKey;
            pro::Accent accent;
        };

        pro::Accent fixed (uint32 dark, uint32 light) { return { Colour (dark), Colour (light), Colour (light) }; }

        const TileLook& tileLook (const String& id)
        {
            static const std::vector<TileLook> list {
                { "dn",    "tile.dn",    fixed (0xff9fb4c8, 0xff4f6d89) },
                { "gate",  "tile.gate",  pro::accentFor ("Gate 2") },
                { "tune",  "tile.tune",  pro::accentFor ("Tune") },
                { "eq",    "tile.eq",    pro::accentFor ("EQ 2") },
                { "deess", "tile.deess", pro::accentFor ("De-Esser") },
                { "comp",  "tile.comp",  pro::accentFor ("Compressor 2") },
                { "sat",   "tile.sat",   pro::accentFor ("Saturation 2") },
                { "ens",   "tile.ens",   fixed (0xffc9a6ff, 0xff7a55c0) },
                { "dly",   "tile.dly",   pro::accentFor ("Delay 2") },
                { "rvb",   "tile.rvb",   pro::accentFor ("Reverb 2") },
                { "lim",   "tile.lim",   pro::accentFor ("Limiter 2") },
            };
            for (auto& t : list)
                if (id == t.id)
                    return t;
            return list.front();
        }

        /** ms als Zahl ohne Einheit: unter 10 mit einer Stelle, sonst ganzzahlig ("20", "1.5"). */
        String msNumber (double ms)
        {
            return ms < 0.05 ? String ("0") : ms < 10.0 ? pro::fmt::number (ms, 1) : pro::fmt::number (std::round (ms), 0);
        }

        //==============================================================================
        class StripEditor : public chain::Shell
        {
        public:
            explicit StripEditor (StripProcessor& p) : chain::Shell (p), proc (p)
            {
                setChainLineY (48.0f);
                barSlot().addAndMakeVisible (modeSwitch);
                modeSwitch.onChange = [this] (int i) { switchMode (i == 0 ? Mode::live : Mode::record); };
                pb::setTooltipKey (modeSwitch, "strip.mode.tip");

                setFooterEntries ({ chain::FooterEntry::param (gid::input, "p.input"),
                                    chain::FooterEntry::param (gid::output, "p.output"),
                                    chain::FooterEntry::separator() });
                setHintKey ("strip.hint");
                setPresetFormatter ([this]
                {
                    auto& pm = proc.presets();
                    const auto cat = pb::tr (pm.getCurrentCategory());
                    const auto name = pm.getCurrentDisplayName();
                    return cat.isNotEmpty() ? cat + String::fromUTF8 (" \xc2\xb7 ") + name : name;
                });

                shownMs = startMs = targetMs = proc.getChainLatencyMs();
                refreshTexts();
                // Vorschaubilder: Modul über PB_STRIP_VIEW=<modul-id> wählen (sonst Tune)
                const int t = moduleIndex (SystemStats::getEnvironmentVariable ("PB_STRIP_VIEW", "tune"));
                select (t >= 0 ? t : moduleIndex ("tune"));
            }

            ~StripEditor() override
            {
                showPlugin (nullptr, {});   // eingebetteten Editor vor allem anderen abbauen
            }

            //--- Kette -----------------------------------------------------------------------------
            std::vector<chain::Tile> getTiles() override
            {
                const bool dark = look().dark;
                std::vector<chain::Tile> tiles;
                for (int i = 0; i < numModules(); ++i)
                {
                    const auto& mi = modules()[(size_t) i];
                    const auto& tl = tileLook (mi.id);
                    chain::Tile t;
                    t.id = mi.id;
                    t.name = pb::tr (tl.shortKey);
                    t.colour = chain::moduleColour (tl.accent, dark);
                    t.on = proc.isModuleOn (i);
                    const float act = proc.getActivityDb (i);
                    t.value = t.on ? pro::fmt::db (std::abs (act) < 0.05f ? 0.0f : act) : pb::tr ("kit.off");
                    // Arbeit des Moduls: Pegeländerung (bis 12 dB voll), sonst etwas vom Ausgangspegel
                    const float level = jlimit (0.0f, 1.0f, (proc.getLevelDb (i) + 60.0f) / 60.0f);
                    t.activity = jmax (std::abs (act) / 12.0f, 0.35f * level);
                    tiles.push_back (t);
                }
                return tiles;
            }

            int getSelectedTile() const override  { return selected; }
            void tileClicked (int i) override     { select (i); }
            void tileDotClicked (int i) override  { proc.setModuleOn (i, ! proc.isModuleOn (i)); }

            chain::ModuleBar getModuleBar() override
            {
                chain::ModuleBar b;
                if (! isPositiveAndBelow (selected, numModules()))
                    return b;
                const auto& mi = modules()[(size_t) selected];
                b.colour = chain::moduleColour (tileLook (mi.id).accent, look().dark);
                b.title = pb::tr (mi.nameKey);
                const double sr = proc.getSampleRate() > 0.0 ? proc.getSampleRate() : 48000.0;
                b.meta = pb::tr ("strip.moduleLatency", msNumber (1000.0 * proc.module (selected).latency() / sr) + " ms");
                b.showOnTag = true;
                b.on = proc.isModuleOn (selected);
                b.big = pro::fmt::number (shownMs, 1) + " ms";
                b.sub = String (proc.getChainLatency()) + " " + pb::tr ("strip.samples");
                return b;
            }

            void moduleBarOnClicked() override
            {
                if (isPositiveAndBelow (selected, numModules()))
                    proc.setModuleOn (selected, ! proc.isModuleOn (selected));
            }

            //--- Live | Recording --------------------------------------------------------------------
            void switchMode (Mode m)
            {
                if (m == proc.getMode())
                    return;
                const double sr = proc.getSampleRate() > 0.0 ? proc.getSampleRate() : 48000.0;
                std::vector<int> before;
                for (int t = 0; t < numModules(); ++t)
                    before.push_back (proc.module (t).latency());
                proc.setMode (m);
                // Kacheln, deren Latenz sich ändert: 1,5 s Hinweis "20 → 40 ms" und einmal Puls
                for (int t = 0; t < numModules(); ++t)
                {
                    const int after = proc.module (t).latency();
                    if (after != before[(size_t) t])
                        showTileHint (modules()[(size_t) t].id, msNumber (1000.0 * before[(size_t) t] / sr) + String::fromUTF8 (" \xe2\x86\x92 ")
                                                                    + msNumber (1000.0 * after / sr) + " ms");
                }
                animateTo (proc.getChainLatencyMs());
            }

            /** Gesamt-Latenz zählt animiert zum neuen Wert (~250 ms). */
            void animateTo (double ms)
            {
                startMs = shownMs;
                targetMs = ms;
                animStart = Time::getMillisecondCounterHiRes();
            }

            void tick() override
            {
                modeSwitch.setSelected (proc.getMode() == Mode::live ? 0 : 1);
                const double target = proc.getChainLatencyMs();
                if (std::abs (target - targetMs) > 0.01)
                    animateTo (target);
                const double t = jlimit (0.0, 1.0, (Time::getMillisecondCounterHiRes() - animStart) / 250.0);
                const double ease = 1.0 - std::pow (1.0 - t, 3.0);
                shownMs = startMs + (targetMs - startMs) * ease;
            }

            void refreshTexts() override
            {
                modeSwitch.setItems ({ { pb::tr ("strip.live"), Colour (0xff4cd07d) }, { pb::tr ("strip.record"), Colour (0xffff5a4e) } });
                modeSwitch.setSelected (proc.getMode() == Mode::live ? 0 : 1);
                setBarSlotWidth (modeSwitch.preferredWidth());
                modeSwitch.setBounds (0, 0, modeSwitch.preferredWidth(), 44);
                if (isPositiveAndBelow (selected, numModules()))
                    setPluginColour (chain::moduleColour (tileLook (modules()[(size_t) selected].id).accent, look().dark));
            }

            //--- Plugin-Bereich ----------------------------------------------------------------------
            void select (int t)
            {
                if (! isPositiveAndBelow (t, numModules()) || (t == selected && currentPlugin() != nullptr))
                    return;
                selected = t;
                showPlugin (nullptr, {});
                showPlugin (std::unique_ptr<AudioProcessorEditor> (createWithoutDemo (proc.module (t))),
                            chain::moduleColour (tileLook (modules()[(size_t) t].id).accent, look().dark),
                            ds::aluMetrics::headerH + ds::aluMetrics::seamH);
            }

            /** Vorschaubilder (PB_DEMO): eingebettet sollen die Plugins die Werte des Strips zeigen, keine eigenen. */
            static AudioProcessorEditor* createWithoutDemo (EmbeddedModule& mod)
            {
                const auto demo = SystemStats::getEnvironmentVariable ("PB_DEMO", {});
               #if JUCE_WINDOWS
                if (demo.isNotEmpty()) _putenv_s ("PB_DEMO", "");
                auto* e = mod.createBareEditor();
                if (demo.isNotEmpty()) _putenv_s ("PB_DEMO", demo.toRawUTF8());
               #else
                if (demo.isNotEmpty()) unsetenv ("PB_DEMO");
                auto* e = mod.createBareEditor();
                if (demo.isNotEmpty()) setenv ("PB_DEMO", demo.toRawUTF8(), 1);
               #endif
                return e;
            }

            StripProcessor& proc;
            chain::Segmented modeSwitch;
            int selected = -1;
            double shownMs = 0.0, startMs = 0.0, targetMs = 0.0, animStart = 0.0;
        };
    }

    AudioProcessorEditor* createStripEditor (StripProcessor& p)
    {
        return new StripEditor (p);
    }
}
