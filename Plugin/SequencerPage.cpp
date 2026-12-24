#include "PluginEditor.h"
using namespace fx;
namespace ui
{
struct SequencerPage final : Page
{
    enum Lane { Velocity, Probability, Ratchet, Condition, Pitch, Pan, Micro, DecayL, numLanes };
    FragmentsProcessor& p; int sel = 0, lane = 0, section = 0, playing[6] { -1, -1, -1, -1, -1, -1 }, songSection = -1; double beat = -1; int hits = 5, eLen = 16, eRot = 0;
    juce::OwnedArray<Control> on, pat, lock, gen, evo, trk; juce::OwnedArray<NumberBox> head, euclid, sect; juce::OwnedArray<juce::TextButton> lanes; juce::ComboBox type; juce::TextButton generate { "GENERATE UNLOCKED" }, apply { "APPLY" }, left { "< ROTATE" }, right { "ROTATE >" }, clear { "CLEAR" }, copy { "COPY" }, paste { "PASTE" }, fresh { "NEW" }, undoB { "UNDO" }, redoB { "REDO" }, rec { "REC" }; Control song, meter, fit; bool paintOn = true; std::array<Step, kSteps> clip {}; TrackHeader clipHead; bool hasClip = false;
    static constexpr int gx = 206, gw = 30, gy = 26, gh = 38, ly = 300, lh = 84;

    // Undo covers every pattern and the arrangement, not sounds.
    struct Snapshot { std::vector<State::Pat> patterns; std::array<Section, kSections> sections; }; std::vector<Snapshot> undo, redo; juce::uint32 lastTouch = 0; int seenHits = 0;
    Snapshot snapshot() { auto s = State::capture (p.core); return { std::move (s.patterns), s.sections }; }
    void remember (bool merge = false) { const auto now = juce::Time::getMillisecondCounter(); if (merge && now - lastTouch < 700) { lastTouch = now; return; } lastTouch = now; undo.push_back (snapshot()); if (undo.size() > 60) undo.erase (undo.begin()); redo.clear(); }
    void step (std::vector<Snapshot>& from, std::vector<Snapshot>& to) { if (from.empty()) return; to.push_back (snapshot()); State s; s.patterns = from.back().patterns; s.sections = from.back().sections; from.pop_back(); s.applyPatterns (bank()); repaint(); }
    void newRhythm()
    {
        remember(); const int bar = p.core.meter().steps(), len = juce::jlimit (1, kSteps, bar * juce::jmax (1, 16 / bar)); for (int t = 0; t < 6; ++t) if (p.value (trackIdx (t, Trk::lock)) < 0.5f) { bank().clearPattern (t, edited (t)); auto h = bank().header (t, edited (t)); h.length = (uint8_t) len; h.gate = 60; bank().setHeader (t, edited (t), h); }
        p.rhythmName = "My Rhythm"; repaint();
    }
    PatternBank& bank() { return p.core.patterns(); }
    int patternOf (int t) { if (songSection >= 0) { const int q = bank().section (songSection).pattern[(size_t) t]; if (q > 0 && q != 255) return q - 1; } return (int) p.value (trackIdx (t, Trk::pattern)) - 1; }
    int edited (int t) { return (int) p.value (trackIdx (t, Trk::pattern)) - 1; }
    template <class F> void editHead (F f) { remember (true); auto h = bank().header (sel, edited (sel)); f (h); bank().setHeader (sel, edited (sel), h); repaint(); }
    template <class F> void editSection (F f) { remember (true); auto s = bank().section (section); f (s); bank().setSection (section, s); repaint(); }
    explicit SequencerPage (FragmentsProcessor& q) : p (q), song (q, Glo::songMode), meter (q, Glo::meter, Control::Auto, "Time signature"), fit (q, Glo::meterFit, Control::Auto, "Fit to bar")
    {
        for (int t = 0; t < 6; ++t) { addAndMakeVisible (on.add (new Control (q, trackIdx (t, Trk::on), Control::Auto, " "))); addAndMakeVisible (lock.add (new Control (q, trackIdx (t, Trk::lock), Control::Auto, " "))); addChildComponent (pat.add (new Control (q, trackIdx (t, Trk::pattern)))); for (int k : { (int) Trk::note, (int) Trk::velocity, (int) Trk::prob, (int) Trk::rndVel, (int) Trk::rndPitch, (int) Trk::rndPan, (int) Trk::rndDecay }) addChildComponent (trk.add (new Control (q, trackIdx (t, k)))); }
        for (int i = Glo::genComplex; i <= Glo::genTrip; ++i) addAndMakeVisible (gen.add (new Control (q, i))); for (int i = Glo::evoAmount; i <= Glo::evoStable; ++i) addAndMakeVisible (evo.add (new Control (q, i, Control::Auto, juce::String (paramDefs()[(size_t) i].name).substring (7))));
        auto num = [this] (juce::OwnedArray<NumberBox>& a, const char* n, int lo, int hi, std::function<int()> g, std::function<void (int)> s, std::function<juce::String (int)> f = {}) { addAndMakeVisible (a.add (new NumberBox (n, lo, hi, std::move (g), std::move (s), std::move (f)))); };
        auto h = [this] { return bank().header (sel, edited (sel)); };
        num (head, "Length", 1, 32, [h] { return (int) h().length; }, [this] (int v) { editHead ([v] (auto& x) { x.length = (uint8_t) v; }); }); num (head, "Division", 0, kDivisions - 1, [h] { return (int) h().division; }, [this] (int v) { editHead ([v] (auto& x) { x.division = (uint8_t) v; }); }, [] (int v) { return juce::String (divisionName (v)); });
        num (head, "Swing", 0, 100, [h] { return (int) h().swing; }, [this] (int v) { editHead ([v] (auto& x) { x.swing = (uint8_t) v; }); }, [] (int v) { return juce::String (v) + "%"; }); num (head, "Direction", 0, 3, [h] { return (int) h().direction; }, [this] (int v) { editHead ([v] (auto& x) { x.direction = (uint8_t) v; }); }, [] (int v) { static const char* n[] { "Forward", "Reverse", "Ping-pong", "Random" }; return juce::String (n[v]); });
        num (head, "Start step", 0, 31, [h] { return (int) h().rotation; }, [this] (int v) { editHead ([v] (auto& x) { x.rotation = (uint8_t) v; }); }, [] (int v) { return juce::String (v + 1); }); num (head, "Gate", 1, 131, [h] { return (int) h().gate; }, [this] (int v) { editHead ([v] (auto& x) { x.gate = (uint8_t) v; }); }, [] (int v) { return v <= 100 ? juce::String (v) + "%" : juce::String (v - 99) + " steps"; });
        num (head, "Reset", 0, 16, [h] { return (int) h().resetBars; }, [this] (int v) { editHead ([v] (auto& x) { x.resetBars = (uint8_t) v; }); }, [] (int v) { return v == 0 ? juce::String ("Off") : juce::String (v) + (v == 1 ? " bar" : " bars"); });
        num (euclid, "Hits", 0, 32, [this] { return hits; }, [this] (int v) { hits = v; }); num (euclid, "Steps", 1, 32, [this] { return eLen; }, [this] (int v) { eLen = v; }); num (euclid, "Rotate", 0, 31, [this] { return eRot; }, [this] (int v) { eRot = v; });
        num (sect, "Bars", 0, 64, [this] { return (int) bank().section (section).bars; }, [this] (int v) { editSection ([v] (auto& s) { s.bars = (uint8_t) v; }); }, [] (int v) { return v ? juce::String (v) : juce::String ("Empty"); }); num (sect, "Repeats", 1, 16, [this] { return (int) bank().section (section).repeats; }, [this] (int v) { editSection ([v] (auto& s) { s.repeats = (uint8_t) v; }); }); num (sect, "Evolve", 0, 100, [this] { return (int) bank().section (section).evolve; }, [this] (int v) { editSection ([v] (auto& s) { s.evolve = (uint8_t) v; }); }, [] (int v) { return juce::String (v) + "%"; });
        for (int t = 0; t < 6; ++t) num (sect, engineName (t), -1, kPatterns, [this, t] { const int v = bank().section (section).pattern[(size_t) t]; return v == 255 ? -1 : v; }, [this, t] (int v) { editSection ([v, t] (auto& s) { s.pattern[(size_t) t] = (uint8_t) (v < 0 ? 255 : v); }); }, [] (int v) { return v < 0 ? juce::String ("Silent") : v == 0 ? juce::String ("Keep") : "Pat " + juce::String (v); });
        static const char* ln[] { "VELOCITY", "PROBABILITY", "RATCHET", "CONDITION", "PITCH", "PAN", "TIMING", "DECAY" }; for (int i = 0; i < numLanes; ++i) { auto* b = lanes.add (new juce::TextButton (ln[i])); b->onClick = [this, i] { lane = i; refresh(); }; b->setColour (juce::TextButton::buttonOnColourId, bronze); addAndMakeVisible (b); }
        for (int i = 0; i < 6; ++i) type.addItem (sectionName (i), i + 1); type.onChange = [this] { editSection ([this] (auto& s) { s.type = (uint8_t) juce::jmax (0, type.getSelectedId() - 1); }); }; type.setTitle ("Section type"); addAndMakeVisible (type); addAndMakeVisible (song); addAndMakeVisible (meter); addAndMakeVisible (fit);
        for (auto* b : { &generate, &apply, &left, &right, &clear, &copy, &paste }) addAndMakeVisible (*b);
        generate.setTooltip ("Writes a new pattern into every track that is not locked, and moves the seed on by one");
        generate.onClick = [this] { remember(); auto& s = p.parameter (Glo::seed); const int next = ((int) p.value (Glo::seed) + 1) % 10000; s.setValueNotifyingHost (s.convertTo0to1 ((float) next)); for (int i = Glo::genComplex; i <= Glo::genTrip; ++i) p.core.setParam (i, p.value (i)); const auto g = genSettings (p.core); for (int t = 0; t < 6; ++t) if (p.value (trackIdx (t, Trk::lock)) < 0.5f) generatePattern (bank(), t, edited (t), (uint64_t) next, g); repaint(); };
        apply.onClick = [this] { remember(); bank().euclid (sel, edited (sel), hits, eLen, eRot, 110); repaint(); }; left.onClick = [this] { remember(); bank().rotate (sel, edited (sel), -1); repaint(); }; right.onClick = [this] { remember(); bank().rotate (sel, edited (sel), 1); repaint(); }; clear.onClick = [this] { remember(); bank().clearPattern (sel, edited (sel)); repaint(); };
        copy.onClick = [this] { for (int s = 0; s < kSteps; ++s) clip[(size_t) s] = bank().step (sel, edited (sel), s); clipHead = bank().header (sel, edited (sel)); hasClip = true; }; paste.onClick = [this] { if (! hasClip) return; remember(); for (int s = 0; s < kSteps; ++s) bank().setStep (sel, edited (sel), s, clip[(size_t) s]); bank().setHeader (sel, edited (sel), clipHead); repaint(); };
        for (auto* b : { &fresh, &undoB, &redoB, &rec }) addAndMakeVisible (*b); fresh.setTooltip ("Empty patterns on all unlocked tracks, one or more bars long"); fresh.onClick = [this] { newRhythm(); }; undoB.onClick = [this] { step (undo, redo); }; redoB.onClick = [this] { step (redo, undo); };
        rec.setClickingTogglesState (true); rec.setColour (juce::TextButton::buttonOnColourId, red); rec.setTooltip ("Play keys to write hits into the selected track"); rec.onClick = [this] { const bool on = rec.getToggleState(); if (on) { remember(); if (p.value (Glo::seqRun) < 0.5f && p.core.meters.beat < 0) p.parameter (Glo::seqRun).setValueNotifyingHost (1); } p.core.armRecording (on ? sel : -1); };
        refresh();
    }
    ~SequencerPage() override { p.core.armRecording (-1); }
    void refresh() { if (p.core.recordingTrack() >= 0) p.core.armRecording (sel); for (int i = 0; i < numLanes; ++i) lanes[i]->setToggleState (i == lane, juce::dontSendNotification); for (int t = 0; t < 6; ++t) { pat[t]->setVisible (t == sel); for (int k = 0; k < 7; ++k) trk[t * 7 + k]->setVisible (t == sel); } type.setSelectedId (bank().section (section).type + 1, juce::dontSendNotification); repaint(); }
    void resized() override
    {
        for (int t = 0; t < 6; ++t) { on[t]->setBounds (114, gy + t * gh + 6, 42, 38); lock[t]->setBounds (158, gy + t * gh + 6, 42, 38); }
        for (int i = 0; i < numLanes; ++i) lanes[i]->setBounds (14 + (i % 2) * 94, ly - 2 + (i / 2) * 22, 92, 20);
        for (int t = 0; t < 6; ++t) { pat[t]->setBounds (18, 420, 62, 74); for (int k = 0; k < 7; ++k) trk[t * 7 + k]->setBounds (450 + k * 66, 420, 64, 74); } for (int i = 0; i < head.size(); ++i) head[i]->setBounds (84 + i * 53, 436, 51, 38);
        for (int i = 0; i < 3; ++i) euclid[i]->setBounds (934 + i * 50, 414, 46, 33); apply.setBounds (1088, 423, 94, 23); left.setBounds (934, 449, 74, 22); right.setBounds (1011, 449, 74, 22); clear.setBounds (1088, 449, 30, 22); copy.setBounds (1120, 449, 30, 22); paste.setBounds (1152, 449, 30, 22); fresh.setBounds (934, 473, 60, 24); undoB.setBounds (997, 473, 60, 24); redoB.setBounds (1060, 473, 60, 24); rec.setBounds (1123, 473, 59, 24); clear.setButtonText ("CLR"); copy.setButtonText ("CPY"); paste.setButtonText ("PST");
        for (int i = 0; i < gen.size(); ++i) gen[i]->setBounds (14 + i * 60, 526, 58, 74); generate.setBounds (682, 562, 154, 30); meter.setBounds (680, 512, 80, 42); fit.setBounds (758, 512, 80, 42); for (int i = 0; i < evo.size(); ++i) evo[i]->setBounds (860 + i * 82, 526, 78, 74);
        song.setBounds (1086, 622, 100, 40); type.setBounds (18, 706, 112, 26); for (int i = 0; i < sect.size(); ++i) sect[i]->setBounds (i < 3 ? 138 + i * 66 : 356 + (i - 3) * 112, 694, i < 3 ? 62 : 108, 38);
    }
    juce::Rectangle<int> cell (int t, int s) const { return { gx + s * gw + (s / 4) * 2, gy + t * gh, gw - 2, gh - 3 }; }
    juce::Rectangle<int> bar (int s) const { return { gx + s * gw + (s / 4) * 2, ly, gw - 2, lh }; }
    juce::Rectangle<int> block (int i) const { return { 18 + (i % 16) * 66, 630 + (i / 16) * 30, 63, 28 }; }
    int stepAtX (int x) const { for (int s = 0; s < kSteps; ++s) if (x < bar (s).getRight()) return s; return kSteps - 1; }
    static void range (int l, int& lo, int& hi) { static const int r[8][2] { { 1, 127 }, { 0, 100 }, { 1, 8 }, { 0, 11 }, { -24, 24 }, { -100, 100 }, { -50, 50 }, { -100, 100 } }; lo = r[l][0]; hi = r[l][1]; }
    static int laneValue (const Step& s, int l) { switch (l) { case Velocity: return s.velocity; case Probability: return s.probability; case Ratchet: return s.ratchet(); case Condition: return s.condition(); case Pitch: return s.pitch; case Pan: return s.pan; case Micro: return s.micro; default: return s.decay; } }
    static void setLane (Step& s, int l, int v) { switch (l) { case Velocity: s.velocity = (uint8_t) v; break; case Probability: s.probability = (uint8_t) v; break; case Ratchet: s.setRatchet (v); break; case Condition: s.setCondition (v); break; case Pitch: s.pitch = (int8_t) v; break; case Pan: s.pan = (int8_t) v; break; case Micro: s.micro = (int8_t) v; break; default: s.decay = (int8_t) v; } }
    void dragLane (const juce::MouseEvent& e) { const int s = stepAtX (e.x); int lo, hi; range (lane, lo, hi); Step st = bank().step (sel, edited (sel), s); setLane (st, lane, juce::jlimit (lo, hi, (int) std::lround (lo + (hi - lo) * (1.0 - (double) (e.y - ly) / lh)))); bank().setStep (sel, edited (sel), s, st); repaint (0, ly - 20, getWidth(), lh + 24); }
    enum Drag { None, Grid, LaneDrag } drag = None;
    void mouseDown (const juce::MouseEvent& e) override
    {
        drag = None; for (int i = 0; i < kSections; ++i) if (block (i).contains (e.getPosition())) { section = i; refresh(); return; }
        if (e.y >= ly && e.y < ly + lh && e.x >= gx) { remember(); drag = LaneDrag; dragLane (e); return; }
        const int t = (e.y - gy) / gh; if (e.y < gy || t > 5) return; if (t != sel) { sel = t; refresh(); } if (e.x < gx) return; remember();
        const int s = stepAtX (e.x), q = edited (t); Step st = bank().step (t, q, s);
        if (e.mods.isPopupMenu()) { juce::PopupMenu m; m.addItem (1, "Flam", true, st.flags & Step::Flam); m.addItem (2, "Ghost note", true, st.flags & Step::Ghost); m.showMenuAsync ({}, [safe = juce::Component::SafePointer<SequencerPage> (this), t, q, s] (int r) { if (safe == nullptr || r == 0) return; auto x = safe->bank().step (t, q, s); x.flags ^= r == 1 ? Step::Flam : Step::Ghost; x.flags |= Step::On; safe->bank().setStep (t, q, s, x); safe->repaint(); }); return; }
        paintOn = ! st.on(); st.flags ^= Step::On; bank().setStep (t, q, s, st); drag = Grid; repaint();
    }
    void mouseDrag (const juce::MouseEvent& e) override { if (drag == LaneDrag) dragLane (e); else if (drag == Grid && e.x >= gx) { const int s = stepAtX (e.x); Step st = bank().step (sel, edited (sel), s); if (st.on() != paintOn) { st.flags ^= Step::On; bank().setStep (sel, edited (sel), s, st); repaint(); } } }
    void paint (juce::Graphics& g) override
    {
        drawPanel (g, { 8, 4, 1184, 258 }); drawPanel (g, { 8, 268, 1184, 122 }); drawPanel (g, { 8, 396, 912, 104 }, "Track " + juce::String (sel + 1) + " : " + engineName (sel), engineColour (sel)); drawPanel (g, { 926, 396, 266, 104 }, "Euclid and pattern tools"); drawPanel (g, { 8, 506, 836, 98 }, "Generative rhythm"); drawPanel (g, { 850, 506, 342, 98 }, "Evolve"); drawPanel (g, { 8, 608, 1184, 134 }, "Master arrangement");
        g.setFont (font (10.5f)); g.setColour (dim); g.drawText ("ON", 114, 9, 42, 12, juce::Justification::centred); g.drawText ("LOCK", 158, 9, 42, 12, juce::Justification::centred); for (int s = 0; s < kSteps; ++s) { const float m = metricStrength (s, shownMeter); g.setColour (m > 0.7f ? led : m > 0.5f ? text : dim); g.drawText (juce::String (s + 1), cell (0, s).withY (9).withHeight (13), juce::Justification::centred); }
        for (int t = 0; t < 6; ++t)
        {
            const int q = edited (t); const auto h = bank().header (t, q); const auto col = engineColour (t); if (t == sel) { g.setColour (col.withAlpha (0.12f)); g.fillRect (12, gy + t * gh - 1, 1176, gh - 1); g.setColour (col); g.fillRect (12, gy + t * gh - 1, 3, gh - 1); }
            g.setColour (text); g.setFont (font (12.0f, true)); g.drawFittedText (engineName (t), 20, gy + t * gh + 3, 92, 15, juce::Justification::centredLeft, 1); g.setColour (dim); g.setFont (font (10.5f)); g.drawText ("P" + juce::String (q + 1) + "  " + divisionName (h.division), 20, gy + t * gh + 18, 92, 13, juce::Justification::centredLeft);
            for (int s = 0; s < kSteps; ++s)
            {
                const auto r = cell (t, s).toFloat(); const Step st = bank().step (t, q, s); const bool in = s < h.length; g.setColour (in ? (metricStrength (s, shownMeter) > 0.7f ? off.brighter (0.12f) : off) : ink.brighter (0.03f)); g.fillRoundedRectangle (r, 2.5f);
                if (st.on())
                {
                    const float v = (float) st.velocity / 127.0f; auto a = r.reduced (2); g.setColour (col.withAlpha (in ? 0.35f + 0.3f * (float) st.probability * 0.01f : 0.15f)); g.fillRoundedRectangle (a, 2); g.setColour (col.withAlpha (in ? (st.flags & Step::Ghost ? 0.5f : 1.0f) : 0.3f)); const int n = st.ratchet(); const float w = a.getWidth() / (float) n; for (int k = 0; k < n; ++k) g.fillRect (juce::Rectangle<float> (a.getX() + w * (float) k, a.getBottom() - a.getHeight() * v, w - (n > 1 ? 1.0f : 0.0f), a.getHeight() * v));
                    g.setColour (ink); if (st.flags & Step::Flam) g.fillEllipse (a.getX() + 2, a.getY() + 2, 5, 5); if (st.condition() > 0) g.fillRect (a.getRight() - 7, a.getY() + 2, 5.0f, 5.0f);
                }
                if (playing[t] == s && patternOf (t) == q) { g.setColour (led); g.drawRoundedRectangle (r.reduced (0.7f), 2.5f, 1.6f); }
            }
        }
        const auto lh2 = bank().header (sel, edited (sel)); int lo, hi; range (lane, lo, hi);
        for (int s = 0; s < kSteps; ++s)
        {
            const auto r = bar (s).toFloat(); const Step st = bank().step (sel, edited (sel), s); g.setColour (ink); g.fillRect (r); const int v = laneValue (st, lane); const float f = (float) (v - lo) / (float) (hi - lo), z = lo < 0 ? 0.5f : 0.0f, y1 = r.getBottom() - r.getHeight() * juce::jmax (f, z), y2 = r.getBottom() - r.getHeight() * juce::jmin (f, z);
            g.setColour (engineColour (sel).withAlpha (st.on() && s < lh2.length ? 0.95f : 0.25f)); g.fillRect (r.getX(), y1, r.getWidth(), juce::jmax (1.5f, y2 - y1)); if (st.on()) { g.setColour (text); g.setFont (font (10.0f)); g.drawFittedText (lane == Condition ? juce::String (conditionName (v)) : juce::String (v), juce::Rectangle<float> (r.getX(), r.getY() - 15, r.getWidth(), 13).toNearestInt(), juce::Justification::centred, 1, 0.6f); }
        }
        for (int i = 0; i < kSections; ++i)
        {
            const auto s = bank().section (i); const auto r = block (i).toFloat(); static const juce::uint32 cs[] { 0xff5d7a86, 0xffb98a4e, 0xff7fa37a, 0xff8a6f9c, 0xffb35f52, 0xff6f7375 }; g.setColour (s.bars ? juce::Colour (cs[s.type % 6]).withAlpha (0.8f) : ink); g.fillRoundedRectangle (r, 3);
            if (s.bars) { g.setColour (ink); g.setFont (font (10.5f, true)); auto q = block (i).reduced (4, 2); g.drawFittedText (sectionName (s.type), q.removeFromTop (13), juce::Justification::centredLeft, 1, 0.8f); g.setFont (font (10)); g.drawText (juce::String (s.bars) + " bars" + (s.repeats > 1 ? " x" + juce::String (s.repeats) : juce::String()), q, juce::Justification::centredLeft); }
            if (i == section) { g.setColour (text); g.drawRoundedRectangle (r.reduced (0.7f), 3, 1.4f); } if (i == songSection) { g.setColour (led); g.fillRect (r.getX(), r.getBottom() - 3, r.getWidth(), 3.0f); }
        }
    }
    void tick() override
    {
        undoB.setEnabled (! undo.empty()); redoB.setEnabled (! redo.empty()); undoB.setAlpha (undo.empty() ? 0.45f : 1.0f); redoB.setAlpha (redo.empty() ? 0.45f : 1.0f); if (const int h = p.core.recordedHits(); h != seenHits) { seenHits = h; repaint(); }
        beat = p.core.meters.beat; int old[6]; std::copy (playing, playing + 6, old); const int os = songSection; double local = beat; songSection = -1;
        const auto sig = p.core.meter(); const double bar = sig.beats(); if (! (sig == shownMeter)) { shownMeter = sig; repaint(); }
        if (beat >= 0 && p.value (Glo::songMode) > 0.5f) { const auto l = p.core.sequencer().locate (beat, bar); songSection = l.section; local = l.section >= 0 ? l.local : beat; }
        for (int t = 0; t < 6; ++t) playing[t] = beat < 0 ? -1 : p.core.sequencer().stepAt (t, patternOf (t), local, bar, (int) p.value (Glo::meterFit));
        if (! std::equal (playing, playing + 6, old) || os != songSection || --slow < 0) { slow = 10; repaint(); }
    }
    int slow = 0; Meter shownMeter;
};
std::unique_ptr<Page> makeSequencerPage (FragmentsProcessor& p) { return std::make_unique<SequencerPage> (p); }
}
