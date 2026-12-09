#include "Params.h"

using namespace juce;

namespace pbv
{
    namespace
    {
        /** Host-Parameter, der einen Parameter eines eingebetteten Plugins spiegelt. Gespeichert ist der Wert nur
            dort (getValue liest ihn), Änderungen laufen in beide Richtungen:
              Host/Preset/Undo -> setValue -> Plugin-Parameter (mit Benachrichtigung, damit dessen Parameterbaum und
                                              Editor es mitbekommen)
              Editor des Plugins -> Listener -> Benachrichtigung und Gesten dieses Parameters (Host, Presets) */
        struct LinkedParam : RangedAudioParameter, private AudioProcessorParameter::Listener
        {
            LinkedParam (const String& fullId, const String& moduleKeyIn, RangedAudioParameter& target)
                : RangedAudioParameter (ParameterID { fullId, 1 }, target.getName (128)), inner (target), moduleKey (moduleKeyIn)
            {
                inner.addListener (this);
            }
            ~LinkedParam() override { inner.removeListener (this); }

            float getValue() const override             { return inner.getValue(); }
            void setValue (float v) override
            {
                const ScopedValueSetter<bool> svs (echo(), true);
                inner.setValueNotifyingHost (v);
            }
            float getDefaultValue() const override      { return inner.getDefaultValue(); }
            int getNumSteps() const override            { return inner.getNumSteps(); }
            bool isDiscrete() const override            { return inner.isDiscrete(); }
            bool isBoolean() const override             { return inner.isBoolean(); }
            String getText (float v, int len) const override        { return inner.getText (v, len); }
            float getValueForText (const String& t) const override { return inner.getValueForText (t); }
            String getLabel() const override            { return inner.getLabel(); }
            StringArray getAllValueStrings() const override { return inner.getAllValueStrings(); }
            bool isOrientationInverted() const override { return inner.isOrientationInverted(); }
            bool isAutomatable() const override         { return inner.isAutomatable(); }
            const NormalisableRange<float>& getNormalisableRange() const override { return inner.getNormalisableRange(); }
            String getName (int maximumStringLength) const override
            {
                return (pb::tr (moduleKey) + " " + inner.getName (128)).substring (0, maximumStringLength);
            }

            void parameterValueChanged (int, float v) override
            {
                if (! echo())
                    sendValueChangedMessageToListeners (v);
            }
            void parameterGestureChanged (int, bool starting) override
            {
                if (starting) beginChangeGesture(); else endChangeGesture();
            }

            /** Gerade läuft unser eigenes setValue (gleicher Thread): Rückmeldung des Plugins nicht noch einmal melden. */
            static bool& echo() { thread_local bool flag = false; return flag; }

            RangedAudioParameter& inner;
            String moduleKey;
        };

        /** An/Aus eines Moduls: Name "<Modul> An" in der aktuellen Sprache. */
        struct OnParam : AudioParameterBool
        {
            OnParam (const String& fullId, const String& moduleKeyIn, bool def)
                : AudioParameterBool (ParameterID { fullId, 1 }, "p.moduleOn", def,
                                      AudioParameterBoolAttributes().withStringFromValueFunction ([] (bool v, int)
                                                                    { return pb::tr (v ? "kit.on" : "kit.off"); })),
                  moduleKey (moduleKeyIn) {}

            String getName (int maximumStringLength) const override
            {
                return (pb::tr (moduleKey) + " " + pb::tr ("p.moduleOn")).substring (0, maximumStringLength);
            }

            String moduleKey;
        };
    }

    bool defaultOn (const String& id)
    {
        return id == "gate" || id == "eq" || id == "deess" || id == "comp" || id == "lim";
    }

    void addParameters (pb::Layout& layout, const std::array<EmbeddedModule*, maxModules>& embedded)
    {
        layout.add (pb::dbParam (gid::input, "p.input", -18.0f, 18.0f, 0.0f));
        layout.add (pb::dbParam (gid::output, "p.output", -18.0f, 18.0f, 0.0f));

        for (int t = 0; t < numModules(); ++t)
        {
            const auto& m = modules()[(size_t) t];
            layout.add (std::make_unique<OnParam> (onId (m), m.nameKey, defaultOn (m.id)));
            auto* e = embedded[(size_t) t];
            jassert (e != nullptr);
            for (auto& pid : m.paramIds)
                if (auto* inner = e->parameter (pid))
                    layout.add (std::make_unique<LinkedParam> (paramId (m, pid), m.nameKey, *inner));
        }
    }
}
