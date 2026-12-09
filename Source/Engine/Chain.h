#pragma once

#include "Embedded.h"
#include <array>
#include <atomic>

namespace pbv
{
    /** Die feste Kette: alle Module in der Reihenfolge von modules(). Ein abgeschaltetes Modul rechnet weiter (Zustand
        bleibt aktuell, Umschalten knackst nicht) und wird über eine gleich lange Verzögerung des trockenen Signals
        überblendet - die Latenz der Kette ändert sich beim An- und Ausschalten also nicht. Die Instanzen gehören dem
        Aufrufer (StripProcessor) und leben länger als die Kette. */
    class Chain
    {
    public:
        void setModule (int type, EmbeddedModule* m)   { slots[(size_t) type].dsp = m; }
        EmbeddedModule* module (int type) const        { return slots[(size_t) type].dsp; }

        void prepare (double sampleRate, int maxBlockSize, int numChannels);
        void reset();

        /** Audio-Thread. active[t] = Modul t wirkt. */
        void process (juce::AudioBuffer<float>&, const std::array<bool, maxModules>& active);

        /** Summe der Latenzen aller Module (Stand nach dem letzten Block bzw. nach prepare). */
        int getLatency() const noexcept     { return latency.load (std::memory_order_relaxed); }
        int computeLatency() const;

        /** Für die Kacheln: Pegeländerung (dB, Ausgang - Eingang, geglättet) und Ausgangspegel (dBFS, Spitze mit Abfall). */
        float getActivityDb (int type) const noexcept { return slots[(size_t) type].activity.load (std::memory_order_relaxed); }
        float getLevelDb (int type) const noexcept    { return slots[(size_t) type].level.load (std::memory_order_relaxed); }

        double getSampleRate() const noexcept { return sampleRate; }

    private:
        struct Slot
        {
            EmbeddedModule* dsp = nullptr;
            juce::AudioBuffer<float> dry, ring;   // ring: trockenes Signal, um die Latenz des Moduls verzögert gelesen
            int ringWrite = 0;
            juce::SmoothedValue<float> wet { 1.0f };
            bool fresh = true;
            float activitySmoothed = 0.0f, levelHold = -100.0f;
            std::atomic<float> activity { 0.0f }, level { -100.0f };
        };

        void processSlot (Slot&, juce::AudioBuffer<float>&, int numSamples, bool active);

        static constexpr int ringSize = 1 << 16;
        std::array<Slot, maxModules> slots;
        double sampleRate = 0.0;
        int blockSize = 512, channels = 2;
        std::atomic<int> latency { 0 };
    };
}
