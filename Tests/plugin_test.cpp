// Headless test of the real plugin class. Usage: plugin_test <output folder>
#include "../Source/Processor.h"
#include <cstdio>
using namespace tromboza;

static void writeWav (const juce::File& f, const juce::AudioBuffer<float>& b)
{
    f.deleteFile();
    juce::WavAudioFormat fmt;
    std::unique_ptr<juce::OutputStream> os = f.createOutputStream();
    if (auto w = fmt.createWriterFor (os, juce::AudioFormatWriterOptions().withSampleRate (48000).withNumChannels (2).withBitsPerSample (24)))
        w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::File out = juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : ".");
    out.createDirectory();
    int fails = 0;
    auto check = [&] (bool ok, const char* w) { printf ("%s  %s\n", ok ? "PASS" : "FAIL", w); fails += ! ok; };
    auto set = [] (TrombozaProcessor& p, int i, float v) { auto* q = p.state.getParameter (paramInfo[i].id); q->setValueNotifyingHost (q->convertTo0to1 (v)); };

    TrombozaProcessor p;
    p.setPlayConfigDetails (0, 2, 48000, 512);
    p.prepareToPlay (48000, 512);

    // --- a short original phrase per preset, played with note, CC11 and bend messages ---
    struct N { double at, len; int note, vel; };
    const N phrase[] = { { 0, .55, 53, 90 }, { .5, .3, 58, 80 }, { .75, .3, 62, 85 }, { 1.0, 1.0, 65, 110 }, { 2.1, .25, 63, 70 }, { 2.3, .25, 62, 70 }, { 2.5, .6, 60, 80 }, { 3.0, 1.5, 58, 40 } };
    juce::AudioBuffer<float> demo (2, 48000 * 114); demo.clear(); int cursor = 0; bool finite = true; float quietest = 1;
    for (int pr : { 0, 2, 3, 5, 6, 7, 8, 9, 10, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21 })
    {
        p.loadFactoryPreset (pr); p.prepareToPlay (48000, 512);
        const int shift = pr == 6 ? -19 : pr == 5 ? -12 : 0, len = 48000 * 6; float peak = 0;
        for (int s = 0; s < len; s += 512)
        {
            juce::MidiBuffer m; juce::AudioBuffer<float> b (2, 512); b.clear();
            for (auto& n : phrase)
            {
                const int on = (int) (n.at * 48000), off = (int) ((n.at + n.len) * 48000);
                if (off >= s && off < s + 512) m.addEvent (juce::MidiMessage::noteOff (1, n.note + shift), off - s);
                if (on >= s && on < s + 512) m.addEvent (juce::MidiMessage::noteOn (1, n.note + shift, (juce::uint8) n.vel), on - s);
            }
            const double t = s / 48000.0;
            m.addEvent (juce::MidiMessage::controllerEvent (1, 11, juce::jlimit (0, 127, (int) (t < 1 ? 70 + 20 * t : t < 2 ? 60 + 60 * (t - 1) : t < 3 ? 80 : 95 - 40 * (t - 3)))), 0);
            p.processBlock (b, m);
            for (int c = 0; c < 2; ++c) { for (int i = 0; i < 512; ++i) finite = finite && std::isfinite (b.getSample (c, i)); if (cursor + 512 <= demo.getNumSamples()) demo.copyFrom (c, cursor, b, c, 0, 512); }
            peak = juce::jmax (peak, b.getMagnitude (0, 512)); cursor += 512;
        }
        quietest = juce::jmin (quietest, peak);
        printf ("      %-22s peak %.2f\n", presets[pr].name, peak);
    }
    check (finite && quietest > 0.05f, "every preset plays through processBlock");
    writeWav (out.getChildFile ("Tromboza demo.wav"), demo);

    // --- state ---
    set (p, pBrass, 77); set (p, pInstrument, 3); p.unmap (pVibDepth);
    juce::MemoryBlock mb; p.getStateInformation (mb);
    TrombozaProcessor q; q.setStateInformation (mb.getData(), (int) mb.getSize());
    check (std::abs (q.state.getRawParameterValue ("brass")->load() - 77) < 0.05f && juce::roundToInt (q.state.getRawParameterValue ("instrument")->load()) == 3
           && q.mappingText (pVibDepth).isEmpty() && q.mappingText (pExpression) == "CC2 CC11", "session state and MIDI map are recalled");

    // --- MIDI learn + controller echo ---
    q.setPlayConfigDetails (0, 2, 48000, 512); q.prepareToPlay (48000, 512); q.learn (pMute);
    { juce::MidiBuffer m; juce::AudioBuffer<float> b (2, 512); m.addEvent (juce::MidiMessage::controllerEvent (1, 20, 127), 5); q.processBlock (b, m); }
    check (q.mappingText (pMute) == "CC20" && juce::roundToInt (q.engine.getParam (pMute)) == 5, "MIDI learn maps CC20 to Mute and acts at once");
    for (int i = 0; i < 12; ++i) { juce::Thread::sleep (40); juce::Timer::callPendingTimersSynchronously(); }
    check (juce::roundToInt (q.state.getRawParameterValue ("mute")->load()) == 5, "host parameter follows the controller");
    auto silentBlock = [&] { juce::MidiBuffer m; juce::AudioBuffer<float> b (2, 512); q.processBlock (b, m); };
    silentBlock();
    check (juce::roundToInt (q.engine.getParam (pMute)) == 5, "the echo of our own push changes nothing");
    set (q, pMute, 0);
    silentBlock();
    check (juce::roundToInt (q.engine.getParam (pMute)) == 0, "host automation takes over again");

    // --- a session saved before the supersaw existed ---
    {
        juce::MemoryBlock old; p.loadFactoryPreset (0); p.getStateInformation (old);
        auto xml = juce::AudioProcessor::getXmlFromBinary (old.getData(), (int) old.getSize());
        for (auto* c = xml->getFirstChildElement(); c != nullptr;) { auto* next = c->getNextElement(); const auto id = c->getStringAttribute ("id"); if (id.startsWith ("saw") || id.startsWith ("horn") || id == "players" || id == "tromboneon") xml->removeChildElement (c, true); c = next; }
        juce::AudioProcessor::copyXmlToBinary (*xml, old);
        TrombozaProcessor r; r.loadFactoryPreset (17); r.setStateInformation (old.getData(), (int) old.getSize());
        check (r.state.getRawParameterValue ("sawon")->load() < 0.5f && r.state.getRawParameterValue ("tromboneon")->load() > 0.5f && r.state.getRawParameterValue ("hornfuzz")->load() < 0.5f && r.state.getRawParameterValue ("players")->load() < 1.5f, "older sessions open with the trombone only");
    }

    {
        juce::MemoryBlock mem; p.loadFactoryPreset (19); p.getStateInformation (mem); auto xml = juce::AudioProcessor::getXmlFromBinary (mem.getData(), (int) mem.getSize());
        for (auto* c = xml->getFirstChildElement(); c != nullptr;) { auto* next = c->getNextElement(); if (c->getStringAttribute ("id").endsWith ("dirt")) xml->removeChildElement (c, true); c = next; }
        juce::AudioProcessor::copyXmlToBinary (*xml, mem); TrombozaProcessor r; r.setStateInformation (mem.getData(), (int) mem.getSize());
        check (r.state.getRawParameterValue ("horndirt")->load() > 0.5f, "sessions from before the dirt switch keep their distortion");
        r.loadFactoryPreset (0); check (r.state.getRawParameterValue ("horndirt")->load() < 0.5f, "distortion is off by default");
    }

    // --- mono output ---
    { TrombozaProcessor r; r.setPlayConfigDetails (0, 1, 44100, 256); r.prepareToPlay (44100, 256); juce::AudioBuffer<float> b (1, 4096); juce::MidiBuffer m; m.addEvent (juce::MidiMessage::noteOn (1, 58, 0.9f), 0); r.processBlock (b, m); check (b.getMagnitude (3000, 1000) > 0.01f, "mono output, and a block larger than announced"); }

    // --- window ---
    p.loadFactoryPreset (12); p.prepareToPlay (48000, 512);
    for (int i = 0; i < 90; ++i) { juce::MidiBuffer m; juce::AudioBuffer<float> b (2, 512); if (! i) m.addEvent (juce::MidiMessage::noteOn (1, 55, 0.95f), 0); p.processBlock (b, m); }
    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    for (int i = 0; i < 12; ++i) { juce::Thread::sleep (40); juce::Timer::callPendingTimersSynchronously(); }
    const auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.5f);
    const auto f = out.getChildFile ("Tromboza window.png"); f.deleteFile(); juce::FileOutputStream os (f);
    check (juce::PNGImageFormat().writeImageToStream (img, os), "window draws");
    p.loadFactoryPreset (15); p.state.state.setProperty ("page", 1, nullptr); ed.reset(); ed.reset (p.createEditor());
    for (int i = 0; i < 6; ++i) { juce::Thread::sleep (40); juce::Timer::callPendingTimersSynchronously(); }
    { const auto g = out.getChildFile ("Tromboza effects.png"); g.deleteFile(); juce::FileOutputStream o (g); check (juce::PNGImageFormat().writeImageToStream (ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.5f), o), "effects page draws"); }
    ed.reset();
    printf (fails ? "%d FAILED\n" : "ALL PASSED\n", fails);
    return fails;
}
