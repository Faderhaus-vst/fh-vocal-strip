#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

class StripProcessor;

namespace pbv
{
    /** Editor des Strips in der gemeinsamen Hülle "Kette" (PB Kit, FhChain.h): Kopf mit Preset-Kapsel
        ("Richtung · Preset"), Kette als Kacheln, Modulleiste mit Live | Recording und Gesamt-Latenz, darunter das
        gewählte Modul in seinem eigenen Editor (Option A: das echte Plugin, keine Kompakt-Ansicht). */
    juce::AudioProcessorEditor* createStripEditor (StripProcessor&);
}
