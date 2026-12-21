#include "Processor.h"
#include "Editor.h"

using namespace tromboza;

static bool stepped (int i) { return isWhole (i); }

juce::AudioProcessorValueTreeState::ParameterLayout TrombozaProcessor::layout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    for (const auto& p : paramInfo)
    {
        const juce::ParameterID id { p.id, 1 };
        if (p.choices != nullptr)
            l.add (std::make_unique<juce::AudioParameterChoice> (id, p.name, juce::StringArray::fromTokens (p.choices, "|", ""), (int) p.def));
        else
            l.add (std::make_unique<juce::AudioParameterFloat> (id, p.name,
                       juce::NormalisableRange<float> (p.min, p.max, stepped ((int) (&p - paramInfo)) ? 1.0f : 0.01f), p.def,
                       juce::AudioParameterFloatAttributes().withLabel (p.unit)));
    }
    return l;
}

TrombozaProcessor::TrombozaProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "Tromboza", layout())
{
    for (int i = 0; i < numParams; ++i)
    {
        raw[(size_t) i] = state.getRawParameterValue (paramInfo[i].id);
        lastRaw[(size_t) i] = pushed[(size_t) i] = fromMidi[(size_t) i] = paramInfo[i].def;
    }
    for (auto& m : map) m = -1;
    map[1] = pVibDepth;  map[2] = pExpression;  map[5] = pSlideTime;  map[11] = pExpression;
    startTimerHz (30);
}

bool TrombozaProcessor::isBusesLayoutSupported (const BusesLayout& b) const
{
    const auto out = b.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void TrombozaProcessor::prepareToPlay (double sampleRate, int maxBlock)
{
    scratch.setSize (2, juce::jmax (16, maxBlock));
    for (int i = 0; i < numParams; ++i) rig.setParam (i, lastRaw[(size_t) i] = raw[(size_t) i]->load());
    rig.prepare (sampleRate);
}

// Controllers act on the engine at once, sample-accurately; the host parameter follows from the
// message thread (timerCallback). A host value only wins when it is not the echo of our own push.
void TrombozaProcessor::pullHostValues()
{
    for (size_t i = 0; i < (size_t) numParams; ++i)
    {
        const float v = raw[i]->load (std::memory_order_relaxed);
        if (juce::exactlyEqual (v, lastRaw[i])) continue;
        lastRaw[i] = v;
        if (std::abs (v - pushed[i].load()) > 0.002f * (paramInfo[i].max - paramInfo[i].min)) rig.setParam ((int) i, v);
    }
}

void TrombozaProcessor::controller (int slot, float value01)
{
    if (const int l = learning.exchange (-1); l >= 0) map[(size_t) slot] = l;
    const int target = map[(size_t) slot];
    if (target < 0) return;
    const auto& info = paramInfo[target];
    float v = info.min + value01 * (info.max - info.min);
    if (stepped (target)) v = std::round (v);
    rig.setParam (target, v);
    if (target == pExpression) rig.breathControllerUsed();
    fromMidi[(size_t) target] = v;
    dirty[(size_t) target] = true;
}

void TrombozaProcessor::timerCallback()
{
    for (size_t i = 0; i < (size_t) numParams; ++i)
        if (dirty[i].exchange (false))
            if (auto* p = state.getParameter (paramInfo[i].id))
            {
                const float v = fromMidi[i];
                pushed[i] = v;
                p->setValueNotifyingHost (p->convertTo0to1 (v));
            }
}

void TrombozaProcessor::midi (const juce::MidiMessage& m)
{
    if (m.isNoteOn()) rig.noteOn (m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff()) rig.noteOff (m.getNoteNumber());
    else if (m.isPitchWheel()) rig.pitchBend ((float) (m.getPitchWheelValue() - 8192) / 8192.0f);
    else if (m.isChannelPressure()) controller (aftertouch, (float) m.getChannelPressureValue() / 127.0f);
    else if (m.isAllNotesOff() || m.isAllSoundOff()) rig.allNotesOff();
    else if (m.isController())
    {
        const int cc = m.getControllerNumber();
        if (cc == 64 && learning.load() < 0 && map[64].load() < 0) rig.setSustain (m.getControllerValue() >= 64);
        else if (cc < 120) controller (cc, (float) m.getControllerValue() / 127.0f);
    }
}

void TrombozaProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiIn)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    pullHostValues();

    const bool stereo = buffer.getNumChannels() > 1;
    auto render = [&] (int from, int to)
    {
        while (from < to)
        {
            const int k = juce::jmin (to - from, scratch.getNumSamples());
            rig.process (scratch.getWritePointer (0), scratch.getWritePointer (1), k);
            if (stereo) for (int c = 0; c < 2; ++c) buffer.copyFrom (c, from, scratch, c, 0, k);
            else if (buffer.getNumChannels() == 1)
            {
                buffer.copyFrom (0, from, scratch.getReadPointer (0), k, 0.5f);
                buffer.addFrom (0, from, scratch, 1, 0, k, 0.5f);
            }
            from += k;
        }
    };

    int pos = 0;
    for (const auto meta : midiIn)
    {
        const int at = juce::jlimit (pos, n, meta.samplePosition);
        render (pos, at);
        pos = at;
        midi (meta.getMessage());
    }
    render (pos, n);
}

//==============================================================================
void TrombozaProcessor::unmap (int param) { for (auto& m : map) if (m == param) m = -1; }

juce::String TrombozaProcessor::mappingText (int param) const
{
    if (learning == param) return "move a control";
    juce::StringArray s;
    for (int i = 0; i < 129; ++i)
        if (map[(size_t) i] == param) s.add (i == aftertouch ? juce::String ("AT") : "CC" + juce::String (i));
    return s.joinIntoString (" ");
}

std::unique_ptr<juce::XmlElement> TrombozaProcessor::toXml()
{
    auto xml = state.copyState().createXml();
    juce::StringArray m;
    for (auto& s : map) m.add (juce::String (s.load() < 0 ? "-" : paramInfo[s.load()].id));
    xml->setAttribute ("midiMap", m.joinIntoString (","));
    return xml;
}

bool TrombozaProcessor::fromXml (const juce::XmlElement& xml, bool withMidiMap)
{
    if (! xml.hasTagName (state.state.getType())) return false;
    if (withMidiMap && xml.hasAttribute ("midiMap"))
    {
        const auto m = juce::StringArray::fromTokens (xml.getStringAttribute ("midiMap"), ",", "");
        for (int i = 0; i < 129; ++i)
        {
            int found = -1;
            for (int k = 0; k < numParams; ++k) if (m[i] == paramInfo[k].id) found = k;
            map[(size_t) i] = found;
        }
    }
    for (auto& d : dirty) d = false;
    for (auto& p : pushed) p = -1.0e6f;      // nothing of ours is pending: take every restored value
    auto tree = juce::ValueTree::fromXml (xml);
    // Saved before the dirt switches existed: distortion was simply on, so keep it on.
    if (tree.getChildWithProperty ("id", "hornfuzz").isValid() && ! tree.getChildWithProperty ("id", "horndirt").isValid())
        for (const char* id : { "horndirt", "sawdirt" })
            tree.appendChild (juce::ValueTree ("PARAM", { { "id", id }, { "value", 1.0f } }), nullptr);
    state.replaceState (tree);
    return true;
}

void TrombozaProcessor::getStateInformation (juce::MemoryBlock& d) { copyXmlToBinary (*toXml(), d); }
void TrombozaProcessor::setStateInformation (const void* data, int size) { if (auto x = getXmlFromBinary (data, size)) fromXml (*x, true); }

bool TrombozaProcessor::savePreset (const juce::File& f) { return toXml()->writeTo (f); }
bool TrombozaProcessor::loadPreset (const juce::File& f)
{
    const auto x = juce::parseXML (f);
    return x != nullptr && fromXml (*x, false);
}

void TrombozaProcessor::loadFactoryPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, numPresets)) return;
    std::array<float, numParams> v {};
    for (int i = 0; i < numParams; ++i) v[(size_t) i] = paramInfo[i].def;
    for (int i = 0; i < presets[index].n; ++i) v[(size_t) presets[index].v[i].p] = presets[index].v[i].v;
    for (auto& p : pushed) p = -1.0e6f;
    for (int i = 0; i < numParams; ++i)
        if (auto* p = state.getParameter (paramInfo[i].id))
            p->setValueNotifyingHost (p->convertTo0to1 (v[(size_t) i]));
}

juce::AudioProcessorEditor* TrombozaProcessor::createEditor() { return new TrombozaEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TrombozaProcessor(); }
