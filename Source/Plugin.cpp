#include "StripProcessor.h"
#include "Ui/StripView.h"

using namespace juce;
using namespace pbv;

EmbeddedHolder::EmbeddedHolder()
{
    for (int t = 0; t < numModules(); ++t)
        embedded[(size_t) t] = std::make_unique<EmbeddedModule> (modules()[(size_t) t].id);
}

std::array<EmbeddedModule*, maxModules> EmbeddedHolder::embeddedPointers() const
{
    std::array<EmbeddedModule*, maxModules> p {};
    for (size_t t = 0; t < p.size(); ++t)
        p[t] = embedded[t].get();
    return p;
}

StripProcessor::StripProcessor() : EmbeddedHolder(), pb::Processor (createLayout (embeddedPointers()))
{
    for (int t = 0; t < numModules(); ++t)
    {
        chain.setModule (t, embedded[(size_t) t].get());
        on[(size_t) t] = params.getRawParameterValue (onId (modules()[(size_t) t]));
    }
    inGainParam = params.getRawParameterValue (gid::input);
    outGainParam = params.getRawParameterValue (gid::output);
    applyModeParameters();

    // Vorschaubilder: Preset und Modus über Umgebungsvariablen
    const auto preset = SystemStats::getEnvironmentVariable ("PB_STRIP_PRESET", {});
    if (preset.isNotEmpty())
        presets().loadFactory (preset.getIntValue());
    if (SystemStats::getEnvironmentVariable ("PB_STRIP_MODE", {}) == "record")
    {
        mode = Mode::record;
        applyModeParameters();
    }
}

StripProcessor::~StripProcessor() = default;

pb::Layout StripProcessor::createLayout (const std::array<EmbeddedModule*, maxModules>& e)
{
    pb::Layout layout;
    addParameters (layout, e);
    return layout;
}

AudioProcessorEditor* StripProcessor::createEditor()
{
    if (SystemStats::getEnvironmentVariable ("PB_DEMO", {}).isNotEmpty())
        runDemo();
    return createStripEditor (*this);
}

//==============================================================================
void StripProcessor::applyModeParameters()
{
    for (int t = 0; t < numModules(); ++t)
        for (auto& l : modules()[(size_t) t].latency)
            embedded[(size_t) t]->setValue (l.param, mode == Mode::live ? l.live : l.record);
}

void StripProcessor::reprepare()
{
    const double sr = getSampleRate();
    if (sr <= 0.0)
        return;
    suspendProcessing (true);
    prepareToPlay (sr, jmax (1, getBlockSize()));
    suspendProcessing (false);
}

void StripProcessor::setMode (Mode m)
{
    if (m == mode)
        return;
    mode = m;
    applyModeParameters();
    reprepare();
}

double StripProcessor::getChainLatencyMs() const
{
    const double sr = chain.getSampleRate();
    return sr > 0.0 ? 1000.0 * chain.getLatency() / sr : 0.0;
}

bool StripProcessor::isModuleOn (int type) const { return on[(size_t) type]->load() > 0.5f; }

void StripProcessor::setModuleOn (int type, bool b)
{
    if (auto* p = params.getParameter (onId (modules()[(size_t) type])))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (b ? 1.0f : 0.0f);
        p->endChangeGesture();
    }
}

//==============================================================================
void StripProcessor::prepareDsp (double newSampleRate, int maxBlockSize, int numChannels)
{
    chain.prepare (newSampleRate, maxBlockSize, numChannels);
    inGain.reset (newSampleRate, 0.05);
    outGain.reset (newSampleRate, 0.05);
    inGain.setCurrentAndTargetValue (Decibels::decibelsToGain (inGainParam->load()));
    outGain.setCurrentAndTargetValue (Decibels::decibelsToGain (outGainParam->load()));

    // Latenz gleich melden: ein stiller Block füllt die Latenzangaben aller Module
    AudioBuffer<float> silence (jlimit (1, 2, numChannels), jmin (64, jmax (1, maxBlockSize)));
    silence.clear();
    std::array<bool, maxModules> active {};
    chain.process (silence, active);
    chain.reset();
    setDspLatency (chain.getLatency());
}

void StripProcessor::resetDsp() { chain.reset(); }

void StripProcessor::processDsp (AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    inGain.setTargetValue (Decibels::decibelsToGain (inGainParam->load()));
    inGain.applyGain (buffer, n);

    std::array<bool, maxModules> active {};
    for (int t = 0; t < numModules(); ++t)
        active[(size_t) t] = on[(size_t) t]->load() > 0.5f;
    chain.process (buffer, active);

    outGain.setTargetValue (Decibels::decibelsToGain (outGainParam->load()));
    outGain.applyGain (buffer, n);
    setDspLatency (chain.getLatency());
}

//==============================================================================
void StripProcessor::getStateInformation (MemoryBlock& dest)
{
    params.state.setProperty ("mode", mode == Mode::record ? "record" : "live", nullptr);
    // Zustand der eingebetteten Plugins, der kein Host-Parameter ist (Latenz-Parameter, Rauschprofil ...):
    // ihr eigener Zustand je Modul, beim Laden nach den Parametern zurückgegeben
    auto plugins = params.state.getOrCreateChildWithName ("EMBEDDED", nullptr);
    for (int t = 0; t < numModules(); ++t)
    {
        MemoryBlock block;
        embedded[(size_t) t]->processor().getStateInformation (block);
        plugins.setProperty (modules()[(size_t) t].id, block.toBase64Encoding(), nullptr);
    }
    pb::Processor::getStateInformation (dest);
}

void StripProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    pb::Processor::setStateInformation (data, sizeInBytes);
    const auto plugins = params.state.getChildWithName ("EMBEDDED");
    for (int t = 0; t < numModules(); ++t)
        if (plugins.hasProperty (modules()[(size_t) t].id))
        {
            MemoryBlock block;
            if (block.fromBase64Encoding (plugins.getProperty (modules()[(size_t) t].id).toString()))
                embedded[(size_t) t]->processor().setStateInformation (block.getData(), (int) block.getSize());
        }
    mode = params.state.getProperty ("mode", "live").toString() == "record" ? Mode::record : Mode::live;
    applyModeParameters();
    reprepare();
}

//==============================================================================
void StripProcessor::runDemo()
{
    if (demoDone)
        return;
    demoDone = true;
    double sr = getSampleRate();
    if (sr <= 0.0)
    {
        sr = 48000.0;
        prepareToPlay (sr, 512);
    }
    // Gesangsähnliches Testsignal: Sägezahn mit Vibrato und Silbenhüllkurve, dazu etwas Rauschen und S-Laute
    const int total = (int) (3.0 * sr);
    AudioBuffer<float> b (2, 512);
    MidiBuffer midi;
    Random rnd (7);
    double phase = 0.0;
    for (int start = 0; start + 512 <= total; start += 512)
    {
        for (int i = 0; i < 512; ++i)
        {
            const double t = (start + i) / sr;
            const double f = 220.0 * std::pow (2.0, (std::floor (t * 2.0) == 1.0 ? 3.0 : 0.0) / 12.0) * (1.0 + 0.01 * std::sin (2.0 * MathConstants<double>::pi * 5.5 * t));
            phase += f / sr;
            phase -= std::floor (phase);
            const double syllable = 0.5 - 0.5 * std::cos (2.0 * MathConstants<double>::pi * std::fmod (t, 0.5) / 0.5);
            const float s = (float) ((2.0 * phase - 1.0) * 0.35 * syllable + (rnd.nextFloat() - 0.5f) * (std::fmod (t, 0.5) > 0.42 ? 0.3f : 0.01f));
            b.setSample (0, i, s);
            b.setSample (1, i, s);
        }
        processBlock (b, midi);
    }
}

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new StripProcessor(); }
