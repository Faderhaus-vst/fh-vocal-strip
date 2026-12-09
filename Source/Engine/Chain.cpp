#include "Chain.h"

using namespace juce;

namespace pbv
{
    void Chain::prepare (double sr, int maxBlock, int numChannels)
    {
        sampleRate = sr;
        blockSize = jmax (1, maxBlock);
        channels = jlimit (1, 2, numChannels);
        for (auto& s : slots)
        {
            if (s.dsp == nullptr)
                continue;
            s.dsp->prepare (sampleRate, blockSize, channels);
            s.dry.setSize (channels, blockSize, false, true, true);
            s.ring.setSize (channels, ringSize, false, true, true);
            s.ring.clear();
            s.ringWrite = 0;
            s.wet.reset (sampleRate, 0.02);
            s.fresh = true;
        }
        latency.store (computeLatency(), std::memory_order_relaxed);
    }

    void Chain::reset()
    {
        for (auto& s : slots)
            if (s.dsp != nullptr)
            {
                s.dsp->reset();
                s.ring.clear();
                s.fresh = true;
            }
    }

    int Chain::computeLatency() const
    {
        int sum = 0;
        for (auto& s : slots)
            if (s.dsp != nullptr)
                sum += s.dsp->latency();
        return sum;
    }

    void Chain::process (AudioBuffer<float>& buffer, const std::array<bool, maxModules>& active)
    {
        const int total = buffer.getNumSamples();
        for (int start = 0; start < total; start += blockSize)
        {
            const int n = jmin (blockSize, total - start);
            AudioBuffer<float> part (buffer.getArrayOfWritePointers(), jmin (buffer.getNumChannels(), channels), start, n);
            for (size_t t = 0; t < slots.size(); ++t)
                if (slots[t].dsp != nullptr)
                    processSlot (slots[t], part, n, active[t]);
        }
        latency.store (computeLatency(), std::memory_order_relaxed);
    }

    void Chain::processSlot (Slot& s, AudioBuffer<float>& buffer, int n, bool active)
    {
        const int numCh = buffer.getNumChannels();
        for (int ch = 0; ch < numCh; ++ch)
            s.dry.copyFrom (ch, 0, buffer, ch, 0, n);

        double inEnergy = 0.0, outEnergy = 0.0;
        for (int ch = 0; ch < numCh; ++ch)
            for (int i = 0; i < n; ++i)
                inEnergy += (double) s.dry.getSample (ch, i) * s.dry.getSample (ch, i);

        if (s.fresh)
        {
            s.wet.setCurrentAndTargetValue (active ? 1.0f : 0.0f);
            s.fresh = false;
        }
        s.wet.setTargetValue (active ? 1.0f : 0.0f);

        s.dsp->process (buffer);

        // trockenes Signal um die Latenz des Moduls verzögern (Ring läuft immer mit)
        const int lat = jlimit (0, ringSize - 1, s.dsp->latency());
        const bool fading = s.wet.isSmoothing();
        const float wetNow = s.wet.getCurrentValue();
        for (int i = 0; i < n; ++i)
        {
            const float w = fading ? s.wet.getNextValue() : wetNow;
            const int readPos = (s.ringWrite - lat + ringSize) & (ringSize - 1);
            for (int ch = 0; ch < numCh; ++ch)
            {
                s.ring.setSample (ch, s.ringWrite, s.dry.getSample (ch, i));
                if (w < 1.0f)
                {
                    const float d = s.ring.getSample (ch, readPos);
                    buffer.setSample (ch, i, w * buffer.getSample (ch, i) + (1.0f - w) * d);
                }
            }
            s.ringWrite = (s.ringWrite + 1) & (ringSize - 1);
        }

        float peak = 0.0f;
        for (int ch = 0; ch < numCh; ++ch)
        {
            peak = jmax (peak, buffer.getMagnitude (ch, 0, n));
            for (int i = 0; i < n; ++i)
                outEnergy += (double) buffer.getSample (ch, i) * buffer.getSample (ch, i);
        }

        // Pegeländerung für die Kachel (nur bei hörbarem Signal, sonst langsam gegen 0)
        float diff = 0.0f;
        if (active && inEnergy > 1.0e-7 * n && outEnergy > 1.0e-12)
            diff = (float) (10.0 * std::log10 (outEnergy / inEnergy));
        s.activitySmoothed += 0.15f * (diff - s.activitySmoothed);
        s.activity.store (s.activitySmoothed, std::memory_order_relaxed);

        // Ausgangspegel: Spitze sofort, Abfall ca. 20 dB/s
        const float peakDb = Decibels::gainToDecibels (peak, -100.0f);
        s.levelHold = jmax (peakDb, s.levelHold - 20.0f * (float) n / (float) jmax (1.0, sampleRate));
        s.level.store (s.levelHold, std::memory_order_relaxed);
    }
}
