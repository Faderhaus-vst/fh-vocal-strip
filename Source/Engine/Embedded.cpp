#include "Embedded.h"
#include "Modules/Embedded.h"

using namespace juce;

namespace pbv
{
    namespace
    {
        /** Plugins anlegen und abbauen nur mit gesperrtem Message-Thread: Parameterbaum und Wörterbuch melden sich
            dort an (Timer, Listener). Auf dem Message-Thread selbst (oder ohne MessageManager) gibt es nichts zu sperren. */
        template <typename Fn>
        void onMessageThreadLock (Fn&& fn)
        {
            auto* mm = MessageManager::getInstanceWithoutCreating();
            if (mm == nullptr || mm->isThisTheMessageThread())
            {
                fn();
                return;
            }
            const MessageManagerLock lock (Thread::getCurrentThread());
            fn();
        }
    }

    std::vector<RangedAudioParameter*> pluginParameters (AudioProcessor& p)
    {
        std::vector<RangedAudioParameter*> out;
        for (auto* x : p.getParameters())
            if (auto* r = dynamic_cast<RangedAudioParameter*> (x))
                if (x != p.getBypassParameter() && r->getParameterID() != "bypass")
                    out.push_back (r);
        return out;
    }

    EmbeddedModule::EmbeddedModule (const String& moduleId) : id (moduleId)
    {
        onMessageThreadLock ([&] { proc = createEmbedded (moduleId); });
        jassert (proc != nullptr);
        kitProc = dynamic_cast<pb::Processor*> (proc.get());
        kit = kitProc != nullptr;
        params = pluginParameters (*proc);
    }

    EmbeddedModule::~EmbeddedModule()
    {
        onMessageThreadLock ([&] { proc.reset(); });
    }

    void EmbeddedModule::prepare (double sampleRate, int maxBlockSize, int numChannels)
    {
        const int channels = jlimit (1, 2, numChannels);
        proc->setPlayConfigDetails (channels, channels, sampleRate, maxBlockSize);
        proc->prepareToPlay (sampleRate, maxBlockSize);
    }

    void EmbeddedModule::reset() { proc->reset(); }

    void EmbeddedModule::process (AudioBuffer<float>& buffer)
    {
        if (kitProc != nullptr)
        {
            kitProc->processDsp (buffer);
            return;
        }
        // wie ein Host: unter der Callback-Sperre, angehalten = Stille (z.B. während Vocal Denoise die FFT umbaut)
        const ScopedLock sl (proc->getCallbackLock());
        if (proc->isSuspended())
        {
            buffer.clear();
            return;
        }
        midi.clear();
        proc->processBlock (buffer, midi);
    }

    int EmbeddedModule::latency() const { return proc->getLatencySamples(); }

    AudioProcessorEditor* EmbeddedModule::createBareEditor() { return createEmbeddedEditor (id, *proc); }

    RangedAudioParameter* EmbeddedModule::parameter (const String& pid) const
    {
        for (auto* p : params)
            if (p->getParameterID() == pid)
                return p;
        return nullptr;
    }

    void EmbeddedModule::setValue (const String& pid, float v)
    {
        if (auto* p = parameter (pid))
        {
            const auto& r = p->getNormalisableRange();
            const float norm = p->convertTo0to1 (jlimit (r.start, r.end, v));
            if (std::abs (p->getValue() - norm) < 1.0e-7f)
                return;
            p->beginChangeGesture();
            p->setValueNotifyingHost (norm);
            p->endChangeGesture();
        }
    }

    float EmbeddedModule::getValue (const String& pid) const
    {
        if (auto* p = parameter (pid))
            return p->convertFrom0to1 (p->getValue());
        return 0.0f;
    }
}
