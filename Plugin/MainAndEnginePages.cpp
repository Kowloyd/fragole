#include "PluginEditor.h"
#include "../DSP/Insert.h"
using namespace fx;
namespace ui
{
struct MainPage final : Page
{
    struct Strip final : juce::Component
    {
        FragmentsProcessor& p; int e; Control on, vol, pan, tune, a, d, s, r, lo, hi, sr, sd, out, mute, solo; juce::TextButton edit { "EDIT" }, sound, lock { "LOCK" }; std::unique_ptr<juce::ButtonParameterAttachment> la; float level = 0;
        Strip (FragmentsProcessor& q, int i, std::function<void (int)> go) : p (q), e (i), on (q, commonIdx (i, Com::on), Control::Auto, " "), vol (q, commonIdx (i, Com::volume), Control::Fader), pan (q, commonIdx (i, Com::pan)), tune (q, commonIdx (i, Com::tune)), a (q, commonIdx (i, Com::attack)), d (q, commonIdx (i, Com::decay)), s (q, commonIdx (i, Com::sustain)), r (q, commonIdx (i, Com::release)), lo (q, commonIdx (i, Com::loCut)), hi (q, commonIdx (i, Com::hiCut)), sr (q, commonIdx (i, Com::sendRev), Control::Auto, "Reverb"), sd (q, commonIdx (i, Com::sendDly), Control::Auto, "Delay"), out (q, commonIdx (i, Com::output)), mute (q, commonIdx (i, Com::mute)), solo (q, commonIdx (i, Com::solo))
        { for (auto* c : { &on, &vol, &pan, &tune, &a, &d, &s, &r, &lo, &hi, &sr, &sd, &out, &mute, &solo }) addAndMakeVisible (*c); addAndMakeVisible (edit); edit.onClick = [go, i] { go (i); };
          addAndMakeVisible (sound); sound.setTooltip ("Sound for this channel only"); sound.onClick = [this] { presetMenu (p, sound, State::Channel, e); };
          addAndMakeVisible (lock); lock.setTooltip ("Keep this channel when another sound is loaded"); lock.setClickingTogglesState (true); lock.setColour (juce::TextButton::buttonOnColourId, led); la = std::make_unique<juce::ButtonParameterAttachment> (p.parameter (commonIdx (i, Com::lock)), lock); }
        void resized() override { sound.setBounds (8, 24, 130, 24); lock.setBounds (140, 24, 46, 24); on.setBounds (8, 51, 44, 42); edit.setBounds (58, 53, 52, 20); tune.setBounds (8, 74, 60, 60); pan.setBounds (70, 74, 60, 60); a.setBounds (8, 172, 60, 60); d.setBounds (70, 172, 60, 60); s.setBounds (8, 232, 60, 60); r.setBounds (70, 232, 60, 60); lo.setBounds (8, 292, 60, 60); hi.setBounds (70, 292, 60, 60); sr.setBounds (8, 352, 60, 60); sd.setBounds (70, 352, 60, 60); mute.setBounds (14, 415, 48, 38); solo.setBounds (76, 415, 48, 38); vol.setBounds (138, 84, 30, 366); out.setBounds (8, 453, getWidth() - 16, 42); }
        void paint (juce::Graphics& g) override
        {
            drawPanel (g, getLocalBounds(), juce::String (e + 1) + "  " + engineName (e), engineColour (e)); const juce::Rectangle<int> m (174, 84, 10, 352); g.setColour (ink); g.fillRect (m);
            const float v = juce::jlimit (0.0f, 1.0f, 1.0f + juce::Decibels::gainToDecibels (level, -60.0f) / 60.0f); g.setColour (engineColour (e)); g.fillRect (m.withTrimmedTop ((int) (352 * (1 - v)))); g.setColour (dim); g.setFont (font (11)); g.drawText (p.parameter (commonIdx (e, Com::volume)).getCurrentValueAsText(), 112, 62, 74, 14, juce::Justification::centredRight);
            // Envelope shape; times are compressed so 5 ms and 20 s are both readable.
            const juce::Rectangle<float> b (10, 136, 118, 34); g.setColour (ink); g.fillRoundedRectangle (b, 3); auto val = [this] (int c) { return p.value (commonIdx (e, c)); }; auto w = [] (float t) { return 3.0f + 27.0f * std::pow (juce::jmin (1.0f, t / 20.0f), 0.3f); };
            const float x0 = b.getX() + 4, y0 = b.getBottom() - 4, h = b.getHeight() - 8, x1 = x0 + w (val (Com::attack)) - 3, x2 = x1 + w (val (Com::decay)), x3 = x2 + 20, x4 = x3 + w (val (Com::release)), ys = y0 - h * val (Com::sustain);
            juce::Path q; q.startNewSubPath (x0, y0); q.lineTo (x1, y0 - h); q.quadraticTo (x1 + (x2 - x1) * 0.3f, ys, x2, ys); q.lineTo (x3, ys); q.quadraticTo (x3 + (x4 - x3) * 0.3f, y0, x4, y0); g.setColour (engineColour (e)); g.strokePath (q, juce::PathStrokeType (1.6f)); q.closeSubPath(); g.setColour (engineColour (e).withAlpha (0.18f)); g.fillPath (q);
        }
    };
    FragmentsProcessor& p; juce::OwnedArray<Strip> strips; juce::OwnedArray<Control> glob; juce::MidiKeyboardComponent keys;
    MainPage (FragmentsProcessor& q, std::function<void (int)> go) : p (q), keys (q.keyboard, juce::MidiKeyboardComponent::horizontalKeyboard)
    {
        for (int e = 0; e < 6; ++e) addAndMakeVisible (strips.add (new Strip (q, e, go)));
        for (int i : { (int) Glo::voiceMode, (int) Glo::polyphony, (int) Glo::priority, (int) Glo::uniVoices, (int) Glo::uniDetune, (int) Glo::glide, (int) Glo::bendRange, (int) Glo::variation, (int) Glo::seed, (int) Glo::hostSync, (int) Glo::limiter }) addAndMakeVisible (glob.add (new Control (q, i)));
        keys.setAvailableRange (24, 108); keys.setOctaveForMiddleC (4); keys.setKeyWidth (24.0f); addAndMakeVisible (keys);
    }
    void resized() override { for (int e = 0; e < 6; ++e) strips[e]->setBounds (8 + e * 198, 8, 194, 496); int x = 18; for (auto* c : glob) { const int w = c->index() == Glo::voiceMode || c->index() == Glo::priority ? 136 : 98; c->setBounds (x, 530, w - 4, 76); x += w; } keys.setKeyWidth (1172.0f / 50.0f); keys.setBounds (14, 630, 1172, 108); }
    void paint (juce::Graphics& g) override { drawPanel (g, { 8, 510, 1184, 104 }, "Voices and performance"); drawPanel (g, { 8, 620, 1184, 124 }); }
    void tick() override { for (auto* s : strips) { s->sound.setButtonText (p.channelName[s->e]); s->level = p.core.meters.engine[(size_t) s->e]; s->repaint (104, 60, 88, 380); s->repaint (8, 134, 122, 38); } }
};
std::unique_ptr<Page> makeMainPage (FragmentsProcessor& p, std::function<void (int)> f) { return std::make_unique<MainPage> (p, std::move (f)); }

struct Group { const char* title; std::vector<int> ids; bool shared = false; };
static std::vector<int> range (int a, int b) { std::vector<int> v; for (int i = a; i <= b; ++i) v.push_back (i); return v; }
static std::vector<std::vector<Group>> layoutFor (int e)
{
    std::vector<std::vector<Group>> r;
    switch (e)
    {
        case 0: r = { { { "Oscillators and pitch", range (Imp::wave, Imp::pitchCurve) }, { "Reverse", { Imp::reverse } } }, { { "Transient", { Imp::transient, Imp::transTone, Imp::transTime } }, { "Body", { Imp::body, Imp::bodyTime, Imp::punch } }, { "Sub", { Imp::sub, Imp::subTime, Imp::subOct } } }, { { "Noise", { Imp::noise, Imp::noiseTime } }, { "Resonance", { Imp::resonance, Imp::damping } }, { "Tone", { Imp::drive, Imp::bright } }, { "Layers", { Imp::layers, Imp::layerTime } } } }; break;
        case 1: r = { { { "Resonator 1", { Res::model1, Res::level1 } }, { "Resonator 2", { Res::model2, Res::level2, Res::tune2 } }, { "Resonator 3", { Res::model3, Res::level3, Res::tune3 } } }, { { "Excitation", { Res::exciter, Res::excTime, Res::excHard, Res::strike } }, { "Object", { Res::resonance, Res::ring, Res::damping, Res::material, Res::bright } } }, { { "Modes", { Res::inharm, Res::stiffness, Res::density, Res::distrib, Res::tonal, Res::spread } } } }; break;
        case 2: r = { { { "Source", { Grn::source, Grn::sourceMix, Grn::position, Grn::posRnd, Grn::mod } }, { "Pitch", { Grn::pitch, Grn::pitchRnd } } }, { { "Grain", { Grn::size, Grn::shape, Grn::reverse, Grn::freeze } }, { "Stereo", { Grn::grainPan, Grn::spread } } }, { { "Cloud", { Grn::density, Grn::cloud, Grn::distrib, Grn::cluster, Grn::scatter, Grn::spray, Grn::sync } } } }; break;
        case 3: r = { { { "Sources", range (Gli::sourceA, Gli::rate) }, { "Shape", { Gli::bodyTime, Gli::transient } } }, { { "Destruction", range (Gli::bits, Gli::dist) }, { "Stereo", { Gli::stereo } } }, { { "Glitch burst", { Gli::burst, Gli::burstRate, Gli::burstAccel } }, { "Stutter", { Gli::stutter, Gli::stutTime } }, { "Glitch sequencer", { Gli::glitch, Gli::glitchRate, Gli::sync } } } }; break;
        case 4: for (int k = 0; k < 4; ++k) { static const char* n[] { "Oscillator 1", "Oscillator 2", "Oscillator 3", "Oscillator 4" }; const int a = Syn::wave1 + k * (Syn::wave2 - Syn::wave1); r.push_back ({ { n[k], range (a, a + 12) } }); }
                r.push_back ({ { "Wavetable, harmonics, pitch, noise and unison", range (Syn::table, Syn::drive) } }); r.push_back ({ { "Spectral harmonic editor", range (Syn::h1, Syn::h16) } }); break;
        default: r = { { { "Sources", { Tex::sourceA, Tex::sourceB, Tex::mix } }, { "Time", { Tex::length, Tex::evolution, Tex::drift } } }, { { "Spectrum", { Tex::density, Tex::specSpread, Tex::harmonicity, Tex::resonance, Tex::bright } } }, { { "Movement", { Tex::motion, Tex::motionRate, Tex::modDepth, Tex::width } } } }; break;
    }
    r.push_back ({ { "Level and pitch", { Com::on, Com::volume, Com::pan, Com::tune, Com::fine, Com::keyTrack, Com::velSens, Com::air }, true }, { "Amp envelope", { Com::attack, Com::decay, Com::sustain, Com::release, Com::oneShot }, true } });
    r.push_back ({ { "Filter", { Com::filter, Com::cutoff, Com::reso, Com::filterVel, Com::filterMod, Com::filterAT, Com::loCut, Com::hiCut }, true }, { "Key zone", { Com::keyLow, Com::keyHigh }, true }, { "Output", { Com::output, Com::mute, Com::solo }, true } });
    return r;
}
struct EngineView final : juce::Component
{
    struct Box { juce::Rectangle<int> r; juce::String title; std::vector<Control*> c; }; std::vector<std::vector<Box>> rows; juce::OwnedArray<Control> controls; int engine;
    EngineView (FragmentsProcessor& p, int e) : engine (e)
    { for (auto& row : layoutFor (e)) { std::vector<Box> b; for (auto& g : row) { Box x { {}, g.title, {} }; for (int id : g.ids) { const bool harm = e == 4 && ! g.shared && id >= Syn::h1; juce::String label; if (harm) label = juce::String (id - Syn::h1 + 1); else if (e == 4 && ! g.shared && id < Syn::table) label = juce::String (paramDefs()[(size_t) engineIdx (e, id)].name).substring (6); auto* c = controls.add (new Control (p, g.shared ? commonIdx (e, id) : engineIdx (e, id), harm ? Control::Fader : Control::Auto, label)); addAndMakeVisible (c); x.c.push_back (c); } b.push_back (std::move (x)); } rows.push_back (std::move (b)); } }
    void resized() override
    {
        const int gap = 6, h = (getHeight() - gap * ((int) rows.size() - 1)) / (int) rows.size(); int y = 0;
        for (auto& row : rows)
        {
            int cells = 0; for (auto& b : row) cells += (int) b.c.size(); const float unit = (float) (getWidth() - gap * ((int) row.size() - 1) - 12 * (int) row.size()) / (float) cells; float x = 0;
            for (auto& b : row) { const float w = unit * (float) b.c.size() + 12; b.r = juce::Rectangle<float> (x, (float) y, w, (float) h).toNearestInt(); auto in = b.r.withTrimmedTop (20).reduced (6, 2); const int ch = juce::jmin (in.getHeight(), 104); for (size_t i = 0; i < b.c.size(); ++i) b.c[i]->setBounds (juce::Rectangle<float> ((float) in.getX() + unit * (float) i, (float) in.getCentreY() - (float) ch * 0.5f, unit, (float) ch).reduced (2, 0).toNearestInt()); x += w + gap; }
            y += h + gap;
        }
    }
    void paint (juce::Graphics& g) override { for (auto& row : rows) for (auto& b : row) drawPanel (g, b.r, b.title, engineColour (engine)); }
};
struct EnginePage final : Page
{
    juce::OwnedArray<juce::TextButton> tabs; juce::OwnedArray<EngineView> views;
    explicit EnginePage (FragmentsProcessor& p) { for (int e = 0; e < 6; ++e) { auto* t = tabs.add (new juce::TextButton (juce::String (engineName (e)).toUpperCase())); t->setColour (juce::TextButton::buttonOnColourId, engineColour (e)); t->onClick = [this, e] { show (e); }; addAndMakeVisible (t); addChildComponent (views.add (new EngineView (p, e))); } show (0); }
    void show (int e) { for (int i = 0; i < 6; ++i) { tabs[i]->setToggleState (i == e, juce::dontSendNotification); views[i]->setVisible (i == e); } }
    void resized() override { for (int e = 0; e < 6; ++e) { tabs[e]->setBounds (8 + e * 198, 6, 194, 28); views[e]->setBounds (8, 40, 1184, getHeight() - 48); } }
};
std::unique_ptr<Page> makeEnginePage (FragmentsProcessor& p) { return std::make_unique<EnginePage> (p); }
void showEngine (Page& p, int e) { if (auto* q = dynamic_cast<EnginePage*> (&p)) q->show (e); }

struct EffectsPage final : Page
{
    FragmentsProcessor& p; juce::OwnedArray<Control> rev, dly, sends, ins, routes;
    explicit EffectsPage (FragmentsProcessor& q) : p (q)
    {
        for (int i = 0; i < Eff::count; ++i) { const juce::String n (paramDefs()[(size_t) fxIdx (i)].name); auto* c = (i <= Eff::revLevel ? rev : dly).add (new Control (p, fxIdx (i), Control::Auto, i == Eff::dlyRev ? juce::String ("To Reverb") : n.fromFirstOccurrenceOf (" ", false, false))); addAndMakeVisible (c); }
        for (int e = 0; e < 6; ++e) { for (int k = 0; k < 8; ++k) addAndMakeVisible (ins.add (new Control (p, commonIdx (e, Com::ins1Type + k)))); addAndMakeVisible (sends.add (new Control (p, commonIdx (e, Com::sendRev), Control::Auto, "Reverb"))); addAndMakeVisible (sends.add (new Control (p, commonIdx (e, Com::sendDly), Control::Auto, "Delay")));
            for (int c : { (int) Com::route, (int) Com::fbAmt, (int) Com::fbTime }) addAndMakeVisible (routes.add (new Control (p, commonIdx (e, c), Control::Auto, c == Com::route ? "Route to" : c == Com::fbAmt ? "Feedb." : "FB time"))); }
    }
    static void row (juce::OwnedArray<Control>& a, int y) { const float w = 1168.0f / (float) a.size(); for (int i = 0; i < a.size(); ++i) a[i]->setBounds (juce::Rectangle<float> (16 + w * (float) i, (float) y, w, 96).reduced (4, 0).toNearestInt()); }
    void resized() override
    {
        row (rev, 30); row (dly, 160);
        for (int e = 0; e < 6; ++e) { const int x = 14 + e * 198; for (int s = 0; s < 2; ++s) { const int y = 288 + s * 152; ins[e * 8 + s * 4]->setBounds (x, y, 182, 44); for (int k = 0; k < 3; ++k) ins[e * 8 + s * 4 + 1 + k]->setBounds (x + k * 61, y + 50, 60, 88); } routes[e * 3]->setBounds (x, 602, 182, 42); const int w = 45; sends[e * 2]->setBounds (x, 648, w, 88); sends[e * 2 + 1]->setBounds (x + w, 648, w, 88); routes[e * 3 + 1]->setBounds (x + 2 * w, 648, w, 88); routes[e * 3 + 2]->setBounds (x + 3 * w, 648, w + 2, 88); }
    }
    void paint (juce::Graphics& g) override { drawPanel (g, { 8, 6, 1184, 124 }, "Reverb"); drawPanel (g, { 8, 136, 1184, 124 }, "Delay"); for (int e = 0; e < 6; ++e) { drawPanel (g, { 8 + e * 198, 266, 194, 316 }, juce::String (engineName (e)) + " inserts", engineColour (e)); drawPanel (g, { 8 + e * 198, 588, 194, 154 }, "Route, sends, feedback", engineColour (e)); } }
    void tick() override { for (int e = 0; e < 6; ++e) for (int s = 0; s < 2; ++s) { const int t = (int) p.value (commonIdx (e, s ? Com::ins2Type : Com::ins1Type)); for (int k = 0; k < 2; ++k) ins[e * 8 + s * 4 + 1 + k]->setLabel (insertLabel (t, k)); ins[e * 8 + s * 4 + 3]->setLabel ("Mix"); } }
};
std::unique_ptr<Page> makeEffectsPage (FragmentsProcessor& p) { return std::make_unique<EffectsPage> (p); }
}
