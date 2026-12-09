// Messprogramm für FH Vocal Strip: misst den ganzen StripProcessor mit allen elf eingebetteten Plugins.
//   1) Alle Werks-Presets laden (jeder Wert landet im richtigen Parameter).
//   2) Live meldet deutlich weniger Latenz als Aufnahme (Werte bei 48 kHz).
//   3) Gemeldete Latenz = gemessene: Impuls durch die Kette, je Modul einzeln und alle zusammen, in beiden Modi.
//   4) Kein NaN, keine Übersteuerung bei −6 dBFS Testsignal - jedes Preset in beiden Modi.
//   5) Modus übersteht Speichern/Laden, Presets ändern den Modus nicht.
#include "StripProcessor.h"
#include "PbTest.h"
#include <cstdio>

using namespace pbv;

namespace
{
    constexpr double sr = 48000.0;
    constexpr int block = 512;

    void setParam (StripProcessor& p, const juce::String& id, float displayValue)
    {
        if (auto* x = dynamic_cast<juce::RangedAudioParameter*> (p.params.getParameter (id)))
            x->setValueNotifyingHost (pb::PresetManager::toNormalised (*x, displayValue));
        else
            std::printf ("  (Parameter %s fehlt)\n", id.toRawUTF8());
    }

    void run (StripProcessor& p, pbtest::Buffer& b)
    {
        juce::MidiBuffer midi;
        for (int start = 0; start < b.getNumSamples(); start += block)
        {
            const int n = juce::jmin (block, b.getNumSamples() - start);
            juce::AudioBuffer<float> part (b.getArrayOfWritePointers(), b.getNumChannels(), start, n);
            p.processBlock (part, midi);
        }
    }

    /** Gesangsähnliches Testsignal mit Spitze −6 dBFS: Sägezahn mit Vibrato in Silben, dazu S-Laute (Rauschen). */
    pbtest::Buffer vocal (double seconds)
    {
        auto b = pbtest::silence (seconds, sr);
        juce::Random rnd (3);
        double phase = 0.0;
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const double t = i / sr;
            const double note = std::floor (t * 2.0);
            const double f = 196.0 * std::pow (2.0, std::fmod (note * 5.0, 12.0) / 12.0) * (1.0 + 0.012 * std::sin (2.0 * juce::MathConstants<double>::pi * 5.5 * t));
            phase += f / sr;
            phase -= std::floor (phase);
            const double pos = std::fmod (t, 0.5) / 0.5;
            const double env = pos < 0.8 ? std::sin (juce::MathConstants<double>::pi * pos / 0.8) : 0.0;
            const float s = (float) ((2.0 * phase - 1.0) * env + (pos > 0.82 && pos < 0.95 ? (rnd.nextFloat() * 2.0f - 1.0f) * 0.6f : 0.0f));
            b.setSample (0, i, s);
            b.setSample (1, i, s);
        }
        const float peak = b.getMagnitude (0, b.getNumSamples());
        b.applyGain (0.5f / peak);   // −6 dBFS
        return b;
    }

    /** Alle Module neutral, damit ein Impuls erkennbar durchkommt (jedes Modul rechnet, ändert die Lage aber nicht). */
    void neutral (StripProcessor& p)
    {
        p.presets().loadDefault();
        setParam (p, "gate_range", 0.0f);          // Gate schließt nicht
        setParam (p, "tune_mix", 0.0f);            // nur der (verzögerte) trockene Weg der Tonhöhenkorrektur
        setParam (p, "deess_threshold", 0.0f);
        setParam (p, "comp_threshold", 0.0f);
        setParam (p, "comp_automakeup", 0.0f);
        setParam (p, "sat_b1_drive", 0.0f);
        setParam (p, "sat_b2_drive", 0.0f);
        setParam (p, "sat_b3_drive", 0.0f);
        setParam (p, "ens_mix", 0.0f);
        setParam (p, "dly_mix", 0.0f);
        setParam (p, "rvb_mix", 0.0f);
        setParam (p, "lim_ceiling", 0.0f);
    }

    /** Lage des Impulses am Ausgang (Index des größten Betrags) minus Lage am Eingang. */
    int measure (StripProcessor& p)
    {
        p.reset();
        auto x = pbtest::silence (1.0, sr);
        constexpr int at = 2000;
        x.setSample (0, at, 0.25f);
        x.setSample (1, at, 0.25f);
        run (p, x);
        int peakAt = 0;
        for (int i = 0; i < x.getNumSamples(); ++i)
            if (std::abs (x.getSample (0, i)) > std::abs (x.getSample (0, peakAt)))
                peakAt = i;
        return peakAt - at;
    }

    juce::String ms (int samples) { return juce::String (1000.0 * samples / sr, 1) + " ms"; }
}

int main()
{
    // Eingebettete Plugins sind ganze Prozessoren (Parameterbaum mit Timer, Wörterbuch): Message-Thread nötig
    const juce::ScopedJuceInitialiser_GUI juceInit;
    pbtest::Report r ("FH Vocal Strip");

    StripProcessor p;
    p.setPlayConfigDetails (2, 2, sr, block);
    p.prepareToPlay (sr, block);
    const auto& presets = p.presets().getFactoryPresets();

    // 1) Presets laden: jeder Wert im richtigen Parameter
    for (size_t i = 0; i < presets.size(); ++i)
    {
        const auto& pr = presets[i];
        p.presets().loadFactory ((int) i);
        int missing = 0, wrong = 0;
        for (auto& v : pr.values)
        {
            auto* x = dynamic_cast<juce::RangedAudioParameter*> (p.params.getParameter (v.id));
            if (x == nullptr)
            {
                std::printf ("    fehlt: %s\n", v.id.toRawUTF8());
                ++missing;
                continue;
            }
            const float want = pb::PresetManager::toNormalised (*x, v.value);
            if (std::abs (x->getValue() - want) > 0.002f)
            {
                std::printf ("    falsch: %s = %.3f statt %.3f\n", v.id.toRawUTF8(), x->getValue(), want);
                ++wrong;
            }
        }
        r.check (missing == 0 && wrong == 0, "Preset " + pr.category + " / " + pr.name + " lädt (" + juce::String ((int) pr.values.size()) + " Werte)");
    }
    r.check (presets.size() >= 8, "Werks-Presets: " + juce::String ((int) presets.size()) + " in 4 Richtungen");

    // 2) Live gegen Aufnahme
    p.presets().loadFactory (0);
    p.setMode (Mode::live);
    const int liveLatency = p.getChainLatency();
    const int liveReported = p.getLatencySamples();
    p.setMode (Mode::record);
    const int recordLatency = p.getChainLatency();
    const int recordReported = p.getLatencySamples();
    std::printf ("\n  Latenz bei 48 kHz: Live %d Samples (%s), Aufnahme %d Samples (%s)\n\n",
                 liveLatency, ms (liveLatency).toRawUTF8(), recordLatency, ms (recordLatency).toRawUTF8());
    r.check (liveLatency * 3 < recordLatency, "Live (" + ms (liveLatency) + ") deutlich unter Aufnahme (" + ms (recordLatency) + ")");
    r.check (liveLatency <= (int) (0.030 * sr), "Live höchstens 30 ms (davon Tune allein 20 ms)");
    r.check (liveReported == liveLatency && recordReported == recordLatency, "dem Host gemeldet = Summe der Module (beide Modi)");

    // je Modul: Latenz in beiden Modi
    for (int t = 0; t < numModules(); ++t)
    {
        p.setMode (Mode::live);
        const int a = p.module (t).latency();
        p.setMode (Mode::record);
        const int b = p.module (t).latency();
        std::printf ("    %-6s Live %5d  Aufnahme %5d Samples\n", modules()[(size_t) t].id.toRawUTF8(), a, b);
    }
    std::printf ("\n");

    // 3) gemeldete = gemessene Latenz (Impuls), je Modul einzeln und alle zusammen
    for (auto mode : { Mode::live, Mode::record })
    {
        const juce::String modeName = mode == Mode::live ? "Live" : "Aufnahme";
        p.setMode (mode);
        neutral (p);
        for (int t = 0; t < numModules(); ++t)
        {
            for (int u = 0; u < numModules(); ++u)
                setParam (p, onId (modules()[(size_t) u]), u == t ? 1.0f : 0.0f);
            const int got = measure (p), want = p.getChainLatency();
            r.check (std::abs (got - want) <= 2, modeName + ": " + modules()[(size_t) t].id + " allein an - gemessen " + juce::String (got)
                                                 + ", gemeldet " + juce::String (want));
        }
        for (int u = 0; u < numModules(); ++u)
            setParam (p, onId (modules()[(size_t) u]), 1.0f);
        const int got = measure (p), want = p.getChainLatency();
        r.check (std::abs (got - want) <= 2, modeName + ": ganze Kette an - gemessen " + juce::String (got) + " (" + ms (got)
                                             + "), gemeldet " + juce::String (want) + " (" + ms (want) + ")");
    }

    // 4) jedes Preset in beiden Modi: kein NaN, keine Übersteuerung bei −6 dBFS
    const auto signal = vocal (4.0);
    for (auto mode : { Mode::live, Mode::record })
    {
        p.setMode (mode);
        for (size_t i = 0; i < presets.size(); ++i)
        {
            p.presets().loadFactory ((int) i);
            p.reset();
            auto x = signal;
            run (p, x);
            const float peakDb = pbtest::peakDb (x);
            r.check (pbtest::allFinite (x) && peakDb < 0.0f && peakDb > -40.0f,
                     juce::String (mode == Mode::live ? "Live" : "Aufnahme") + ": " + presets[i].name + " - Spitze "
                     + juce::String (peakDb, 1) + " dBFS, kein NaN");
        }
    }

    // 5) Modus: Presets ändern ihn nicht, Speichern/Laden behält ihn
    {
        p.setMode (Mode::record);
        p.presets().loadFactory (1);
        const bool kept = p.getMode() == Mode::record && p.getChainLatency() == recordLatency;
        juce::MemoryBlock state;
        p.getStateInformation (state);
        StripProcessor q;
        q.setPlayConfigDetails (2, 2, sr, block);
        q.prepareToPlay (sr, block);
        q.setStateInformation (state.getData(), (int) state.getSize());
        r.check (kept, "Preset laden lässt Aufnahme und ihre Latenz stehen");
        r.check (q.getMode() == Mode::record && q.getChainLatency() == p.getChainLatency(), "Modus Aufnahme übersteht Speichern/Laden");
    }

    return r.finish();
}
