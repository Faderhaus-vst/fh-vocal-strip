#pragma once

#include "ModuleSpec.h"
#include "PbPlugin.h"

/** FH Vocal Strip: ein Modul, das ein ganzes Plugin einbettet (Prozessor-Klasse aus dem Plugin-Repo, im Build-Ordner unter
    pbv/Modules/<id>/, beim Konfigurieren per tools/import_modules.py eingebunden).

    Zwei Arten von Plugins, eine Schnittstelle (juce::AudioProcessor):
      - Kit-Plugins (pb::Processor): gerechnet wird mit processDsp() (ohne den Bypass des Kits - den macht die Kette),
        die Oberfläche ist ihr Kit-Editor ohne Rahmen.
      - eigene Plugins (Vocal Denoise, Gate, Compressor, Limiter): gerechnet wird mit processBlock(), wie in einem Host
        unter der Callback-Sperre des Plugins (sie stellen z.B. die FFT-Größe mit suspendProcessing() um);
        die Oberfläche ist ihr eigener Editor ohne Goldrahmen.
    Parameter: getParameters() des Plugins (ohne Bypass), Latenz: getLatencySamples(). */
namespace pbv
{
    class EmbeddedModule
    {
    public:
        explicit EmbeddedModule (const juce::String& moduleId);
        ~EmbeddedModule();

        void prepare (double sampleRate, int maxBlockSize, int numChannels);
        void reset();
        void process (juce::AudioBuffer<float>&);
        int latency() const;

        juce::AudioProcessor& processor() noexcept      { return *proc; }
        pb::Processor* kitProcessor() noexcept          { return dynamic_cast<pb::Processor*> (proc.get()); }
        bool isKit() const noexcept                     { return kit; }

        /** Editor ohne Rahmen (Message-Thread). Der Kopf des Editors (Name, Presets) liegt oben. */
        juce::AudioProcessorEditor* createBareEditor();

        /** Parameter des Plugins ohne Bypass. */
        const std::vector<juce::RangedAudioParameter*>& parameters() const noexcept { return params; }
        juce::RangedAudioParameter* parameter (const juce::String& id) const;

        /** Wert in Anzeige-Einheit setzen (ms, Index ...), mit Geste - für Live | Aufnahme. */
        void setValue (const juce::String& id, float displayValue);
        float getValue (const juce::String& id) const;

        const juce::String id;

    private:
        std::unique_ptr<juce::AudioProcessor> proc;
        pb::Processor* kitProc = nullptr;
        bool kit = false;
        std::vector<juce::RangedAudioParameter*> params;
        juce::MidiBuffer midi;
    };

    /** Parameter eines Plugins ohne Bypass. */
    std::vector<juce::RangedAudioParameter*> pluginParameters (juce::AudioProcessor&);
}
