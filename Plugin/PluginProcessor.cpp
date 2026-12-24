#include "PluginProcessor.h"
#include "PluginEditor.h"
using namespace fx;

static juce::String formatValue (const ParamDef& d, float v)
{
    if (d.kind == Kind::Note) return juce::MidiMessage::getMidiNoteName ((int) std::lround (v), true, true, 4);
    if (d.kind == Kind::Int) return juce::String ((int) std::lround (v));
    const juce::String u (d.unit);
    if (u == "s") return v < 1 ? juce::String (v * 1000, v < 0.1f ? 1 : 0) + " ms" : juce::String (v, 2) + " s";
    if (u == "Hz") return v >= 1000 || v <= -1000 ? juce::String (v / 1000, 2) + " kHz" : juce::String (v, v < 20 ? 2 : 0) + " Hz";
    if (u == "dB") return v <= -59.9f ? juce::String ("-inf") : juce::String (v, 1) + " dB";
    if (u.isEmpty()) return d.max == 1.0f ? juce::String (juce::roundToInt (v * 100)) + " %" : juce::String (v, 2);
    return juce::String (v, u == "ct" ? 0 : u == "x" ? 2 : 1) + " " + u;
}
static float parseValue (const juce::String& t)
{
    const float v = t.getFloatValue(); const auto s = t.trim().toLowerCase();
    if (s.endsWith ("%")) return v * 0.01f;
    if (s.endsWith ("ms")) return v * 0.001f;
    if (s.endsWith ("khz") || s.endsWith ("k")) return v * 1000;
    if (s.contains ("inf")) return -60;
    return v;
}
juce::AudioProcessorValueTreeState::ParameterLayout FragmentsProcessor::layout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l; std::unique_ptr<juce::AudioProcessorParameterGroup> group; int current = -99;
    for (auto& d : paramDefs())
    {
        if (d.group != current)
        {
            if (group) l.add (std::move (group));
            current = d.group; const juce::String n = d.group < 0 ? juce::String ("Global") : d.group == 15 ? juce::String ("Master") : d.group == 14 ? juce::String ("Morph") : d.group == 13 ? juce::String ("Modulation") : d.group == 12 ? juce::String ("Effects") : d.group < 6 ? juce::String (engineName (d.group)) : "Track " + juce::String (d.group - 5);
            group = std::make_unique<juce::AudioProcessorParameterGroup> ("g" + juce::String (d.group + 1), n, "|");
        }
        const juce::ParameterID id { d.id, 1 }; const juce::String name = (d.group < 0 || d.group >= 12 ? juce::String() : d.group < 6 ? juce::String (engineName (d.group)) + " " : "T" + juce::String (d.group - 5) + " ") + juce::String (d.name);
        if (d.kind == Kind::Bool) group->addChild (std::make_unique<juce::AudioParameterBool> (id, name, d.def > 0.5f));
        else if (d.kind == Kind::Choice) { juce::StringArray c; for (auto& s : d.choices) c.add (s); group->addChild (std::make_unique<juce::AudioParameterChoice> (id, name, c, (int) d.def)); }
        else if (d.kind == Kind::Int || d.kind == Kind::Note) group->addChild (std::make_unique<juce::AudioParameterInt> (id, name, (int) d.min, (int) d.max, (int) d.def, juce::AudioParameterIntAttributes().withStringFromValueFunction ([&d] (int v, int) { return formatValue (d, (float) v); })));
        else
        {
            juce::NormalisableRange<float> r (d.min, d.max); if (d.centre > d.min && d.centre < d.max && d.centre != 0) r.setSkewForCentre (d.centre);
            group->addChild (std::make_unique<juce::AudioParameterFloat> (id, name, r, d.def, juce::AudioParameterFloatAttributes().withStringFromValueFunction ([&d] (float v, int) { return formatValue (d, v); }).withValueFromStringFunction (parseValue)));
        }
    }
    l.add (std::move (group)); return l;
}
juce::AudioProcessor::BusesProperties FragmentsProcessor::buses()
{
    auto b = BusesProperties().withOutput ("Main", juce::AudioChannelSet::stereo(), true);
    for (int e = 0; e < kNumEngines; ++e) b = b.withOutput (engineName (e), juce::AudioChannelSet::stereo(), false);
    return b;
}
FragmentsProcessor::FragmentsProcessor() : AudioProcessor (buses()), apvts (*this, nullptr, "FRAGMENTSX", layout())
{
    for (auto& d : paramDefs()) { params.push_back (apvts.getParameter (d.id)); raw.push_back (apvts.getRawParameterValue (d.id)); jassert (params.back() != nullptr); }
    for (auto& c : ccMap) c = -1;
    for (auto& v : ccValue) v = -1.0f;
    locks.assign ((size_t) kNumParams, 0); favouritesFile().readLines (favourites); favourites.removeEmptyStrings();
    events.reserve (4096); loadSound (0); loadRhythm (0); undoStack.clear(); keyboard.addListener (this); startTimerHz (60);
}
bool FragmentsProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto m = l.getMainOutputChannelSet(); if (m != juce::AudioChannelSet::mono() && m != juce::AudioChannelSet::stereo()) return false;
    for (int i = 1; i < l.outputBuses.size(); ++i) if (! l.outputBuses[i].isDisabled() && l.outputBuses[i] != juce::AudioChannelSet::stereo()) return false;
    return true;
}
void FragmentsProcessor::prepareToPlay (double sr, int block) { for (int i = 0; i < kNumParams; ++i) core.setParam (i, raw[(size_t) i]->load()); core.prepare (sr, block); scratch.setSize (2, juce::jmax (block, 8192)); setLatencySamples (core.latency()); }

void FragmentsProcessor::processBlock (juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi)
{
    const int n = audio.getNumSamples();     for (int i = 0; i < kNumParams; ++i) core.setParam (i, raw[(size_t) i]->load (std::memory_order_relaxed));
    events.clear();
    keyFifo.read (keyFifo.getNumReady()).forEach ([this] (int i) { const auto [note, v] = keyData[(size_t) i]; if (events.size() < events.capacity()) events.push_back ({ v > 0 ? MidiEvent::NoteOn : MidiEvent::NoteOff, 0, note, v }); });
    for (const auto m : midi)
    {
        if (m.numBytes > 3) continue;                                             // sysex would allocate
        const auto msg = m.getMessage(); const int at = m.samplePosition; if (events.size() == events.capacity()) break; // never allocate here
        if (msg.isNoteOnOrOff()) hostHeld[(size_t) msg.getNoteNumber()] = msg.isNoteOn();
        if (msg.isNoteOn()) events.push_back ({ MidiEvent::NoteOn, at, msg.getNoteNumber(), msg.getFloatVelocity() });
        else if (msg.isNoteOff()) events.push_back ({ MidiEvent::NoteOff, at, msg.getNoteNumber(), 0 });
        else if (msg.isPitchWheel()) events.push_back ({ MidiEvent::Bend, at, 0, (float) (msg.getPitchWheelValue() - 8192) / 8192.0f });
        else if (msg.isChannelPressure()) events.push_back ({ MidiEvent::Pressure, at, 0, (float) msg.getChannelPressureValue() / 127.0f });
        else if (msg.isAftertouch()) events.push_back ({ MidiEvent::PolyPressure, at, msg.getNoteNumber(), (float) msg.getAfterTouchValue() / 127.0f });
        else if (msg.isAllNotesOff() || msg.isAllSoundOff()) events.push_back ({ MidiEvent::AllOff, at, 0, 0 });
        else if (msg.isController())
        {
            const int cc = msg.getControllerNumber(); const float v = (float) msg.getControllerValue() / 127.0f;
            if (cc == 64) { events.push_back ({ MidiEvent::Sustain, at, 0, v }); continue; }
            if (const int l = learn.exchange (-1); l >= 0) { for (auto& c : ccMap) if (c == l) c = -1; ccMap[(size_t) cc] = l; }
            if (ccMap[(size_t) cc] >= 0) ccValue[(size_t) cc] = v;          // applied on the message thread so the host records it
            else if (cc == 1) events.push_back ({ MidiEvent::Wheel, at, 0, v });
        }
    }
    midi.clear();
    HostTransport t;
    if (auto* ph = getPlayHead()) if (const auto pos = ph->getPosition())
        if (const auto ppq = pos->getPpqPosition()) { t.valid = true; t.playing = pos->getIsPlaying(); t.ppq = *ppq; t.bpm = pos->getBpm().orFallback (120.0); if (const auto sig = pos->getTimeSignature()) t.meter = { sig->numerator, sig->denominator }; t.barStart = pos->getPpqPositionOfLastBarStart().orFallback (0.0); }

    float* out[Instrument::kOutputs] {}; const bool mono = getMainBusNumOutputChannels() < 2;
    for (int i = 0; i < 2; ++i) out[i] = mono ? scratch.getWritePointer (i) : audio.getWritePointer (i);
    for (int e = 0; e < kNumEngines; ++e) if (auto* b = getBus (false, e + 1)) if (b->isEnabled()) { auto s = b->getBusBuffer (audio); out[2 + 2 * e] = s.getWritePointer (0); out[3 + 2 * e] = s.getWritePointer (1); }
    if (mono && n > scratch.getNumSamples()) { audio.clear(); return; }
    core.process (events.data(), (int) events.size(), out, n, t);
    if (mono) { auto* d = audio.getWritePointer (0); for (int i = 0; i < n; ++i) d[i] = 0.5f * (out[0][i] + out[1][i]); }
}
void FragmentsProcessor::pushKey (int note, float vel) { if (! mirroring) keyFifo.write (1).forEach ([&] (int i) { keyData[(size_t) i] = { note, vel }; }); }
void FragmentsProcessor::timerCallback()
{
    const juce::ScopedValueSetter<bool> guard (mirroring, true);
    for (int k = 0; k < 128; ++k) if (const bool h = hostHeld[(size_t) k]; h != shownHeld[(size_t) k]) { shownHeld[(size_t) k] = h; if (h) keyboard.noteOn (1, k, 0.8f); else keyboard.noteOff (1, k, 0); }
    for (size_t c = 0; c < 128; ++c) { const float v = ccValue[c].exchange (-1.0f); const int p = ccMap[c]; if (v >= 0 && p >= 0) params[(size_t) p]->setValueNotifyingHost (v); }
}
State FragmentsProcessor::current() { for (int i = 0; i < kNumParams; ++i) core.setParam (i, raw[(size_t) i]->load()); return State::capture (core); }
void FragmentsProcessor::apply (const State& s, bool patterns, bool sound)
{
    if (sound) for (int i = 0; i < kConnections; ++i) core.setConnection (i, s.mods[(size_t) i]);
    for (int i = 0; i < kNumParams; ++i) if (std::abs (raw[(size_t) i]->load() - s.params[(size_t) i]) > 1.0e-6f) { auto& p = *params[(size_t) i]; p.setValueNotifyingHost (p.convertTo0to1 (s.params[(size_t) i])); }
    if (patterns) { s.applyPatterns (core.patterns()); core.restartRhythm(); }
}
juce::String FragmentsProcessor::stateText (Contents what, int channel)
{
    auto st = current(); st.contents = what; st.channel = channel; juce::String s (st.toText());
    if (what != State::All) return s;
    s << "n " << presetName << "\nr " << rhythmName << "\n"; for (int e = 0; e < 6; ++e) s << "c " << e << " " << channelName[e] << "\n";
    for (int k = 0; k < 4; ++k) if (core.sceneFilled (k)) s << "w " << k << " " << sceneName[k] << "\n";
    for (int i = 0; i < kNumParams; ++i) if (locks[(size_t) i]) s << "l " << paramDefs()[(size_t) i].id << "\n";
    for (int c = 0; c < 128; ++c) if (ccMap[(size_t) c] >= 0) s << "m " << c << " " << paramDefs()[(size_t) ccMap[(size_t) c].load()].id << "\n";
    return s;
}
bool FragmentsProcessor::loadStateText (const juce::String& text, int wanted)
{
    State s; if (! s.fromText (text.toStdString()).ok) return false;
    if (wanted >= 0 && (s.contents == State::Rhythm || (s.contents == State::Channel && s.channel != wanted))) return false; // another engine's sound does not fit
    if (wanted >= 0) { apply (withChannel (current(), s, wanted), false); return true; }
    switch (s.contents)
    {
        case State::Sound: apply (withSound (current(), s), false); return true;
        case State::Rhythm: apply (withRhythm (current(), s), true); return true;
        case State::Channel: apply (withChannel (current(), s, s.channel), false); return true;
        case State::All: break;
    }
    apply (s, true); s.applyModulation (core); bool maps = false; std::fill (locks.begin(), locks.end(), (uint8_t) 0);
    for (const auto& line : juce::StringArray::fromLines (text))
    {
        if (line.startsWith ("n ")) { presetName = line.substring (2).trim(); nameChannels(); }
        else if (line.startsWith ("r ")) rhythmName = line.substring (2).trim();
        else if (line.startsWith ("l ")) { if (const int i = findParam (line.substring (2).trim().toStdString()); i >= 0) locks[(size_t) i] = 1; }
        else if (line.startsWith ("w ")) sceneName[juce::jlimit (0, 3, line.substring (2, 3).getIntValue())] = line.substring (4).trim();
        else if (line.startsWith ("c ")) channelName[juce::jlimit (0, 5, line.substring (2, 3).getIntValue())] = line.substring (4).trim();
        else if (line.startsWith ("m ")) { if (! maps) { for (auto& c : ccMap) c = -1; maps = true; } const auto t = juce::StringArray::fromTokens (line, " ", ""); const int cc = t[1].getIntValue(), p = findParam (t[2].toStdString()); if (cc >= 0 && cc < 128 && p >= 0) ccMap[(size_t) cc] = p; }
    }
    return true;
}
void FragmentsProcessor::nameChannels() { for (int e = 0; e < 6; ++e) if (value (commonIdx (e, Com::lock)) < 0.5f) channelName[e] = value (commonIdx (e, Com::on)) > 0.5f ? presetName : juce::String ("Empty"); }
void FragmentsProcessor::loadSound (int i) { if (! juce::isPositiveAndBelow (i, getNumPrograms())) return; remember(); const auto& f = factoryPresets()[(size_t) i]; apply (withSound (current(), buildSound (f)), false); presetName = f.name; program = i; nameChannels(); }
void FragmentsProcessor::loadRhythm (int i) { const auto& f = factoryRhythms(); if (! juce::isPositiveAndBelow (i, (int) f.size())) return; apply (withRhythm (current(), buildRhythm (f[(size_t) i])), true); rhythmName = f[(size_t) i].name; rhythm = i; }
void FragmentsProcessor::loadChannel (int e, int i) { if (! juce::isPositiveAndBelow (i, getNumPrograms())) return; remember(); const auto& f = factoryPresets()[(size_t) i]; apply (withChannel (current(), buildSound (f), e), false); channelName[e] = f.name; }
void FragmentsProcessor::storeScene (int k) { core.storeScene (k, current().params); sceneName[k] = presetName; }
void FragmentsProcessor::storeSceneFrom (int k, int i) { core.storeScene (k, withSound (current(), buildSound (factoryPresets()[(size_t) i])).params); sceneName[k] = factoryPresets()[(size_t) i].name; }
void FragmentsProcessor::recallScene (int k) { if (! core.sceneFilled (k)) return; remember(); auto s = current(); auto in = s; in.params = core.scene (k); auto r = withSound (s, in); r.mods = s.mods; apply (r, false); presetName = sceneName[k]; nameChannels(); }
int FragmentsProcessor::connect (int src, int dst, float amount)
{
    int slot = -1; for (int i = kConnections; --i >= 0;) { const auto c = core.connection (i); if (! c.used()) slot = i; } for (int i = 0; i < kConnections; ++i) { const auto c = core.connection (i); if (c.used() && c.source == src && c.dest == dst) slot = i; }
    if (slot < 0 || ! isModDestination (dst)) return -1; Connection c; c.source = (uint8_t) src; c.dest = (uint16_t) dst; core.setConnection (slot, c); auto& p = parameter (modIdx (Mod::amt1 + slot)); p.setValueNotifyingHost (p.convertTo0to1 (amount)); return slot;
}
// ---- undo, compare, random
FragmentsProcessor::Snapshot FragmentsProcessor::snapshot() { Snapshot s { current(), presetName, rhythmName, {} }; for (int e = 0; e < 6; ++e) s.channel[e] = channelName[e]; return s; }
void FragmentsProcessor::remember() { undoStack.push_back (snapshot()); if (undoStack.size() > 40) undoStack.erase (undoStack.begin()); redoStack.clear(); }
void FragmentsProcessor::restore (const Snapshot& s, bool patterns)
{
    auto now = current(); for (int i = 0; i < kNumParams; ++i) if (scopeOf (i) == Scope::Sound || (patterns && scopeOf (i) == Scope::Rhythm)) now.params[(size_t) i] = s.state.params[(size_t) i];
    now.mods = s.state.mods; if (patterns) { now.patterns = s.state.patterns; now.sections = s.state.sections; rhythmName = s.rhythm; }
    apply (now, patterns); presetName = s.preset; for (int e = 0; e < 6; ++e) channelName[e] = s.channel[e];
}
void FragmentsProcessor::undoSound() { if (undoStack.empty()) return; const auto to = undoStack.back(); undoStack.pop_back(); redoStack.push_back (snapshot()); restore (to, to.rhythm != rhythmName); }
void FragmentsProcessor::redoSound() { if (redoStack.empty()) return; const auto to = redoStack.back(); redoStack.pop_back(); undoStack.push_back (snapshot()); restore (to, to.rhythm != rhythmName); }
void FragmentsProcessor::compareAB() { const auto now = snapshot(); if (other) restore (*other, false); other = now; onB = ! onB; }
void FragmentsProcessor::copyToOther() { other = snapshot(); }
void FragmentsProcessor::randomise (Random what)
{
    remember(); const auto now = current(); const juce::String tag (" " + juce::String ((juce::int64) design.seed));
    switch (what)
    {
        case Random::Design: apply (designSound (now, design, locks), false); presetName = "Design" + tag; nameChannels(); break;
        case Random::Vary: apply (varySound (now, design.amount, design.seed, locks), false); presetName = presetName.upToFirstOccurrenceOf (" ~", false, false) + " ~" + juce::String ((juce::int64) design.seed); break;
        case Random::Rhythm: apply (randomRhythm (now, design.amount, design.complexity, design.seed), true); rhythmName = "Random" + tag; break;
        case Random::Everything: apply (randomEverything (now, design, locks), true); presetName = "Design" + tag; rhythmName = "Random" + tag; nameChannels(); break;
    }
}
juce::File FragmentsProcessor::favouritesFile() { return userFolder (State::Sound).getParentDirectory().getChildFile ("favourites.txt"); }
void FragmentsProcessor::toggleFavourite (const juce::String& n)
{
    favouritesFile().readLines (favourites); favourites.removeEmptyStrings(); // another instance may have changed it
    if (favourites.contains (n)) favourites.removeString (n); else favourites.add (n); const auto f = favouritesFile(); f.getParentDirectory().createDirectory(); f.replaceWithText (favourites.joinIntoString ("\n") + "\n");
}
void FragmentsProcessor::setCurrentProgram (int i) { if (i != program) loadSound (i); }
void FragmentsProcessor::getStateInformation (juce::MemoryBlock& m) { const auto s = stateText(); m.replaceAll (s.toRawUTF8(), s.getNumBytesAsUTF8()); }
void FragmentsProcessor::setStateInformation (const void* d, int n) { loadStateText (juce::String::fromUTF8 (static_cast<const char*> (d), n)); }
juce::File FragmentsProcessor::userFolder (Contents c, int channel)
{
    const auto root = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("FRAGMENTS X").getChildFile ("Presets");
    return c == State::Rhythm ? root.getChildFile ("Rhythms") : c == State::Channel ? root.getChildFile ("Channels").getChildFile (juce::String (paramDefs()[(size_t) commonIdx (channel, 0)].id).substring (0, 3)) : root.getChildFile ("Sounds");
}
juce::AudioProcessorEditor* FragmentsProcessor::createEditor() { return new FragmentsEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new FragmentsProcessor(); }
