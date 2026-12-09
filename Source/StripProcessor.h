#pragma once

#include "PbPlugin.h"
#include "Engine/Params.h"

/** Die eingebetteten Plugins entstehen vor dem Parameterbaum des Strips, damit dessen verknüpfte Parameter auf sie
    zeigen können - und sterben erst nach ihm. Darum eine eigene Basisklasse vor pb::Processor. */
struct EmbeddedHolder
{
    EmbeddedHolder();
    std::array<std::unique_ptr<pbv::EmbeddedModule>, pbv::maxModules> embedded;
    std::array<pbv::EmbeddedModule*, pbv::maxModules> embeddedPointers() const;
};

/** FH Vocal Strip: fertige Gesangskette aus elf eingebetteten Plugins in fester Reihenfolge.
    Vocal-Presets stellen die ganze Kette ein (welche Module an sind und ihre Werte). Der Schalter Live | Aufnahme
    stellt nur die Latenz-Parameter der Module um (ModuleInfo::latency) und ist kein Host-Parameter - Presets lassen
    ihn und diese Parameter unberührt. Die Latenz der Kette wird dem Host gemeldet. */
class StripProcessor : private EmbeddedHolder,
                       public pb::Processor
{
public:
    StripProcessor();
    ~StripProcessor() override;

    static pb::Layout createLayout (const std::array<pbv::EmbeddedModule*, pbv::maxModules>&);

    pbv::EmbeddedModule& module (int type) const { return *embedded[(size_t) type]; }

    juce::StringArray getEditorParameters() const override  { return {}; }
    juce::Colour getPluginColour() const override           { return juce::Colour (0xFFECEEF1); }   // neutral: Hülle "Kette"
    std::vector<pb::Preset> getFactoryPresets() const override;
    /** Editor in der gemeinsamen Hülle "Kette" (PB Kit, FhChain.h). */
    juce::AudioProcessorEditor* createEditor() override;

    void prepareDsp (double sampleRate, int maxBlockSize, int numChannels) override;
    void resetDsp() override;
    void processDsp (juce::AudioBuffer<float>&) override;
    void setStateInformation (const void* data, int sizeInBytes) override;
    void getStateInformation (juce::MemoryBlock&) override;

    //--- Live | Aufnahme (Message-Thread) --------------------------------------------------------
    pbv::Mode getMode() const noexcept { return mode; }
    /** Stellt die Latenz-Parameter aller Module um und bereitet die Kette neu vor (kurz Stille), damit die neue
        Latenz sofort stimmt und gemeldet wird. */
    void setMode (pbv::Mode);
    /** Latenz der Kette in Samples (wie gemeldet) und in ms. */
    int getChainLatency() const noexcept    { return chain.getLatency(); }
    double getChainLatencyMs() const;

    //--- Module (Message-Thread) -------------------------------------------------------------------
    bool isModuleOn (int type) const;
    void setModuleOn (int type, bool);
    float getActivityDb (int type) const    { return chain.getActivityDb (type); }
    float getLevelDb (int type) const       { return chain.getLevelDb (type); }

    /** Vorschaubilder ohne Host: Testsignal durch die Kette (Pegel und Aktivität der Kacheln füllen). */
    void runDemo();

private:
    void applyModeParameters();
    void reprepare();

    pbv::Chain chain;
    pbv::Mode mode = pbv::Mode::live;
    std::array<std::atomic<float>*, pbv::maxModules> on {};
    std::atomic<float>* inGainParam = nullptr;
    std::atomic<float>* outGainParam = nullptr;
    juce::SmoothedValue<float> inGain { 1.0f }, outGain { 1.0f };
    bool demoDone = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StripProcessor)
};
