#include "PluginEditor.h"
#include <complex>
using namespace fx;
namespace ui
{
struct DesignPage final : Page
{
    FragmentsProcessor& p; juce::OwnedArray<juce::TextButton> chars, engines; juce::TextButton kick { "KICK" }; juce::OwnedArray<juce::Slider> sliders; juce::StringArray labels { "Amount", "Character blend", "Spread", "Complexity", "Brightness", "Resonance", "Density", "Decay" };
    juce::TextButton make { "DESIGN SOUND" }, vary { "VARY SOUND" }, rhythm { "RANDOM RHYTHM" }, all { "RANDOM EVERYTHING" }, undo { "UNDO" }, redo { "REDO" }, ab { "A" }, copy { "COPY TO OTHER" }, dice { "NEW SEED" }; NumberBox seed; juce::OwnedArray<Control> master; juce::ToggleButton hold;
    std::array<float, 513> spectrum {}; std::array<float, 200> hit {}; bool fresh = true;

    explicit DesignPage (FragmentsProcessor& q) : p (q), seed ("Seed", 1, 9999, [this] { return (int) p.design.seed; }, [this] (int v) { p.design.seed = (uint64_t) v; })
    {
        for (int i = 0; i < kCharacters; ++i) { auto* b = chars.add (new juce::TextButton (juce::String (characterName (i)).toUpperCase())); b->setClickingTogglesState (true); b->setColour (juce::TextButton::buttonOnColourId, bronze); b->setToggleState ((p.design.characters >> i & 1) != 0, juce::dontSendNotification); b->onClick = [this, i, b] { const uint32_t bit = 1u << i; if (b->getToggleState()) p.design.characters |= bit; else p.design.characters &= ~bit; }; addAndMakeVisible (b); }
        for (int e = 0; e < 6; ++e) { auto* b = engines.add (new juce::TextButton (engineName (e))); b->setClickingTogglesState (true); b->setColour (juce::TextButton::buttonOnColourId, engineColour (e)); b->setToggleState ((p.design.engines >> e & 1) != 0, juce::dontSendNotification); b->setTooltip ("Use this engine. With none selected the characters choose"); b->onClick = [this, e, b] { const uint32_t bit = 1u << e; if (b->getToggleState()) p.design.engines |= bit; else p.design.engines &= ~bit; }; addAndMakeVisible (b); }
        kick.setClickingTogglesState (true); kick.setColour (juce::TextButton::buttonOnColourId, led); kick.setToggleState (p.design.kick, juce::dontSendNotification); kick.setTooltip ("Allow a kick or bass drum. Off gives fragments only"); kick.onClick = [this] { p.design.kick = kick.getToggleState(); }; addAndMakeVisible (kick);
        for (int i = 0; i < 8; ++i) { auto* s = sliders.add (new juce::Slider (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox)); s->setRange (0, 1); s->setValue (*field (i), juce::dontSendNotification); s->setColour (juce::Slider::rotarySliderFillColourId, bronze); s->setRotaryParameters (juce::MathConstants<float>::pi * 1.22f, juce::MathConstants<float>::pi * 2.78f, true); s->setTitle (labels[i]); s->onValueChange = [this, i, s] { *field (i) = (float) s->getValue(); repaint (8, 150, 780, 156); }; addAndMakeVisible (s); }
        for (auto* b : { &make, &vary, &rhythm, &all, &undo, &redo, &ab, &copy, &dice }) addAndMakeVisible (*b); addAndMakeVisible (seed);
        make.setTooltip ("Builds a sound from the characters. Same seed, same sound"); vary.setTooltip ("Moves the current sound a little; Amount sets how far"); rhythm.setTooltip ("New patterns on unlocked tracks, sound unchanged"); all.setTooltip ("New sound and new rhythm"); ab.setTooltip ("Switch between two versions of the sound"); copy.setTooltip ("Copy what you hear to the other slot");
        using R = FragmentsProcessor::Random; make.onClick = [this] { p.randomise (R::Design); }; vary.onClick = [this] { p.randomise (R::Vary); }; rhythm.onClick = [this] { p.randomise (R::Rhythm); }; all.onClick = [this] { p.randomise (R::Everything); };
        undo.onClick = [this] { p.undoSound(); }; redo.onClick = [this] { p.redoSound(); }; ab.onClick = [this] { p.compareAB(); }; copy.onClick = [this] { p.copyToOther(); }; dice.onClick = [this] { p.design.seed = (uint64_t) juce::Random::getSystemRandom().nextInt ({ 1, 10000 }); seed.repaint(); };
        hold.setTitle ("New seed every time"); hold.setToggleState (true, juce::dontSendNotification); addAndMakeVisible (hold);
        for (auto* b : { &make, &vary, &rhythm, &all }) { auto run = b->onClick; b->onClick = [this, run] { if (hold.getToggleState()) dice.onClick(); run(); }; }
        for (int i = 0; i < Mst::count; ++i) addAndMakeVisible (master.add (new Control (p, masterIdx (i))));
    }
    float* field (int i) { auto& d = p.design; float* f[] { &d.amount, &d.blend, &d.random, &d.complexity, &d.brightness, &d.resonance, &d.density, &d.decay }; return f[i]; }
    void resized() override
    {
        for (int i = 0; i < 12; ++i) chars[i]->setBounds (18 + (i % 6) * 127, 30 + (i / 6) * 34, 123, 30);
        for (int e = 0; e < 6; ++e) engines[e]->setBounds (18 + e * 109, 106, 105, 26); kick.setBounds (18 + 6 * 109, 106, 105, 26);
        for (int i = 0; i < 8; ++i) sliders[i]->setBounds (22 + i * 95, 160, 86, 92);
        make.setBounds (806, 32, 182, 42); vary.setBounds (996, 32, 182, 42); rhythm.setBounds (806, 82, 182, 42); all.setBounds (996, 82, 182, 42); seed.setBounds (806, 136, 90, 40); dice.setBounds (904, 148, 84, 28); hold.setBounds (996, 148, 40, 28);
        undo.setBounds (806, 194, 88, 32); redo.setBounds (900, 194, 88, 32); ab.setBounds (996, 194, 60, 32); copy.setBounds (1062, 194, 116, 32);
        for (int i = 0; i < master.size(); ++i) master[i]->setBounds (16 + i * 117, 556, 113, 110);
    }
    void paint (juce::Graphics& g) override
    {
        drawPanel (g, { 8, 6, 780, 300 }, "Sound character"); drawPanel (g, { 794, 6, 398, 300 }, "Randomize"); drawPanel (g, { 8, 312, 780, 212 }, "Spectrum"); drawPanel (g, { 794, 312, 398, 212 }, "Last hit"); drawPanel (g, { 8, 530, 1184, 212 }, "Master");
        g.setFont (font (11.5f)); for (int i = 0; i < 8; ++i) { const auto b = sliders[i]->getBounds(); g.setColour (text); g.drawText (juce::String (juce::roundToInt (*field (i) * 100)) + " %", b.getX() - 4, b.getBottom(), b.getWidth() + 8, 15, juce::Justification::centred); g.setColour (dim); g.drawFittedText (labels[i], b.getX() - 4, b.getBottom() + 15, b.getWidth() + 8, 15, juce::Justification::centred, 1); }
        g.setColour (dim); g.drawText ("New seed every time", 1038, 148, 140, 28, juce::Justification::centredLeft); int n = 0; for (auto l : p.locks) n += l; g.drawFittedText (n > 0 ? juce::String (n) + (n == 1 ? " control is protected. " : " controls are protected. ") + "Right-click a control to change that." : juce::String ("Right-click any control to protect it from Randomize. LOCK on a channel protects the whole channel."), 806, 240, 372, 54, juce::Justification::topLeft, 3);
        const juce::Rectangle<float> a (18, 336, 760, 178); g.setColour (ink); g.fillRoundedRectangle (a, 4); g.setFont (font (10)); auto xOf = [&] (double hz) { return a.getX() + (float) (std::log (hz / 25.0) / std::log (800.0)) * a.getWidth(); };
        for (int hz : { 50, 100, 200, 500, 1000, 2000, 5000, 10000 }) { g.setColour (edge); g.drawVerticalLine ((int) xOf (hz), a.getY() + 2, a.getBottom() - 14); g.setColour (dim); g.drawText (hz < 1000 ? juce::String (hz) : juce::String (hz / 1000) + "k", (int) xOf (hz) - 20, (int) a.getBottom() - 14, 40, 12, juce::Justification::centred); }
        const double rate = p.getSampleRate() > 0 ? p.getSampleRate() : 48000.0; juce::Path q; bool open = false; for (int i = 1; i < 513; ++i) { const double hz = i * rate / 1024.0; if (hz < 25 || hz > 20000) continue; const float y = juce::jmap (juce::jlimit (-90.0f, 0.0f, spectrum[(size_t) i]), -90.0f, 0.0f, a.getBottom() - 16, a.getY() + 4); if (! open) { q.startNewSubPath (xOf (hz), a.getBottom() - 16); open = true; } q.lineTo (xOf (hz), y); } if (open) { q.lineTo (q.getCurrentPosition().x, a.getBottom() - 16); q.closeSubPath(); g.setColour (bronze.withAlpha (0.55f)); g.fillPath (q); g.setColour (led); g.strokePath (q, juce::PathStrokeType (1.0f)); }
        const juce::Rectangle<float> t (804, 336, 378, 178); g.setColour (ink); g.fillRoundedRectangle (t, 4); juce::Path w; for (int i = 0; i < 200; ++i) { const float x = t.getX() + t.getWidth() * (float) i / 199.0f, y = t.getBottom() - 16 - juce::jmin (1.0f, hit[(size_t) i]) * (t.getHeight() - 22); if (i) w.lineTo (x, y); else w.startNewSubPath (x, y); } g.setColour (led); g.strokePath (w, juce::PathStrokeType (1.5f)); g.setColour (dim); g.drawText ("0", (int) t.getX() + 4, (int) t.getBottom() - 14, 40, 12, juce::Justification::centredLeft); g.drawText (juce::String (juce::roundToInt (3600.0 * 1000.0 / rate)) + " ms", (int) t.getRight() - 64, (int) t.getBottom() - 14, 60, 12, juce::Justification::centredRight);
        const float gr = juce::Decibels::gainToDecibels (p.core.meters.glue.load(), -30.0f); g.setColour (dim); g.setFont (font (11)); g.drawText ("Glue reduction " + juce::String (gr, 1) + " dB", 980, 534, 200, 16, juce::Justification::centredRight);
    }
    // Radix-2 FFT, small enough not to need another module.
    static void fft (std::array<std::complex<float>, 1024>& x)
    {
        for (size_t i = 1, j = 0; i < 1024; ++i) { size_t bit = 512; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) std::swap (x[i], x[j]); }
        for (size_t len = 2; len <= 1024; len <<= 1) { const float ang = -2 * juce::MathConstants<float>::pi / (float) len; const std::complex<float> wl (std::cos (ang), std::sin (ang)); for (size_t i = 0; i < 1024; i += len) { std::complex<float> w (1); for (size_t k = 0; k < len / 2; ++k) { const auto u = x[i + k], v = x[i + k + len / 2] * w; x[i + k] = u + v; x[i + k + len / 2] = u - v; w *= wl; } } }
    }
    void tick() override
    {
        std::array<float, 4096> s; const int pos = p.core.meters.scopePos.load (std::memory_order_acquire); for (int i = 0; i < 4096; ++i) s[(size_t) i] = p.core.meters.scope[(size_t) ((pos + i) & 4095)].load (std::memory_order_relaxed);
        std::array<std::complex<float>, 1024> x; for (size_t i = 0; i < 1024; ++i) x[i] = s[3072 + i] * (0.5f - 0.5f * std::cos (2 * juce::MathConstants<float>::pi * (float) i / 1023.0f)); fft (x);
        for (size_t i = 0; i < 513; ++i) { const float db = juce::Decibels::gainToDecibels (std::abs (x[i]) / 256.0f, -100.0f); spectrum[i] = fresh ? db : juce::jmax (db, spectrum[i] - 2.5f); }
        fresh = false;
        // Envelope of the latest attack that lies fully inside the buffer.
        float before = 0; int start = -1; for (int i = 0; i < 480; i += 16) { float pk = 0; for (int k = 0; k < 16; ++k) pk = juce::jmax (pk, std::abs (s[(size_t) (i + k)])); if (pk > 0.05f && pk > 4 * before) { start = i; break; } before = juce::jmax (pk, before * 0.9f); }
        if (start >= 0) for (int i = 0; i < 200; ++i) { float pk = 0; for (int k = 0; k < 18; ++k) { const int at = start + i * 18 + k; if (at < 4096) pk = juce::jmax (pk, std::abs (s[(size_t) at])); } hit[(size_t) i] = pk; }
        undo.setEnabled (p.canUndo()); redo.setEnabled (p.canRedo()); undo.setAlpha (p.canUndo() ? 1.0f : 0.45f); redo.setAlpha (p.canRedo() ? 1.0f : 0.45f); ab.setButtonText (p.showingB() ? "B" : "A"); repaint (8, 312, 1184, 240);
    }
};
std::unique_ptr<Page> makeDesignPage (FragmentsProcessor& p) { return std::make_unique<DesignPage> (p); }

struct BrowserPage final : Page, private juce::ListBoxModel
{
    struct Item { juce::String name, category, tags; int factory = -1; juce::File file; };
    FragmentsProcessor& p; std::vector<Item> items; std::vector<int> found; juce::ListBox list; juce::TextEditor search; juce::OwnedArray<juce::TextButton> cats, engines; juce::TextButton fav { "FAVOURITES" }, listen { "PLAY ON CLICK" }, save { "SAVE SOUND" }, load { "LOAD FILE" }; juce::String category; int engine = -1, sounding = 0;
    explicit BrowserPage (FragmentsProcessor& q) : p (q)
    {
        list.setModel (this); list.setRowHeight (28); list.setColour (juce::ListBox::backgroundColourId, ink); list.setTitle ("Sounds"); addAndMakeVisible (list); search.setTextToShowWhenEmpty ("Search name, category, engine or character", dim); search.setFont (font (15)); search.onTextChange = [this] { filter(); }; search.setTitle ("Search"); addAndMakeVisible (search);
        juce::StringArray names { "All" }; for (auto& f : factoryPresets()) names.addIfNotAlreadyThere (f.category); names.add ("User");
        for (auto& n : names) { auto* b = cats.add (new juce::TextButton (n)); b->setColour (juce::TextButton::buttonOnColourId, bronze); b->onClick = [this, n] { category = n == "All" ? juce::String() : n; filter(); }; addAndMakeVisible (b); }
        for (int e = 0; e < 6; ++e) { auto* b = engines.add (new juce::TextButton (engineName (e))); b->setColour (juce::TextButton::buttonOnColourId, engineColour (e)); b->onClick = [this, e] { engine = engine == e ? -1 : e; filter(); }; addAndMakeVisible (b); }
        fav.setClickingTogglesState (true); fav.setColour (juce::TextButton::buttonOnColourId, led); fav.onClick = [this] { filter(); }; listen.setClickingTogglesState (true); listen.setColour (juce::TextButton::buttonOnColourId, led); listen.setTooltip ("Plays one note when a sound is loaded and the sequencer is stopped"); listen.setToggleState (true, juce::dontSendNotification); save.onClick = [this] { savePreset (p, State::Sound); }; load.onClick = [this] { loadPreset (p, State::Sound); };
        for (auto* b : { &fav, &listen, &save, &load }) addAndMakeVisible (*b); gather(); filter();
    }
    ~BrowserPage() override { list.setModel (nullptr); if (sounding > 0) p.keyboard.noteOff (1, 60, 0); }
    void gather()
    {
        items.clear(); const auto& f = factoryPresets(); std::array<std::vector<bool>, 6> uses; for (int e = 0; e < 6; ++e) { uses[(size_t) e].resize (f.size()); for (int i : presetsForChannel (e)) uses[(size_t) e][(size_t) i] = true; }
        for (size_t i = 0; i < f.size(); ++i) { Item k { f[i].name, f[i].category, {}, (int) i, {} }; for (int e = 0; e < 6; ++e) if (uses[(size_t) e][i]) k.tags << engineName (e) << ", "; for (int c = 0; c < kCharacters; ++c) if (f[i].characters >> c & 1) k.tags << characterName (c) << ", "; k.tags = k.tags.dropLastCharacters (2); items.push_back (k); }
        for (auto& u : FragmentsProcessor::userFolder (State::Sound).findChildFiles (juce::File::findFiles, true, "*.fxpreset")) items.push_back ({ u.getFileNameWithoutExtension(), "User", "", -1, u });
    }
    void visibilityChanged() override { if (isVisible()) { gather(); filter(); } }
    void filter()
    {
        const auto words = juce::StringArray::fromTokens (search.getText().toLowerCase(), " ", ""); found.clear();
        for (size_t i = 0; i < items.size(); ++i) { const auto& k = items[i]; if (category.isNotEmpty() && k.category != category) continue; if (engine >= 0 && ! k.tags.contains (engineName (engine))) continue; if (fav.getToggleState() && ! p.isFavourite (k.name)) continue; const auto hay = (k.name + " " + k.category + " " + k.tags).toLowerCase(); bool ok = true; for (auto& w : words) ok &= w.isEmpty() || hay.contains (w); if (ok) found.push_back ((int) i); }
        for (auto* b : cats) b->setToggleState (b->getButtonText() == (category.isEmpty() ? juce::String ("All") : category), juce::dontSendNotification); for (int e = 0; e < 6; ++e) engines[e]->setToggleState (e == engine, juce::dontSendNotification); list.updateContent(); list.repaint(); repaint();
    }
    void resized() override { search.setBounds (232, 14, 560, 30); fav.setBounds (800, 14, 120, 30); listen.setBounds (926, 14, 130, 30); save.setBounds (1062, 14, 62, 30); save.setButtonText ("SAVE"); load.setBounds (1128, 14, 56, 30); load.setButtonText ("LOAD"); for (int i = 0; i < cats.size(); ++i) cats[i]->setBounds (18, 34 + i * 34, 198, 30); for (int e = 0; e < 6; ++e) engines[e]->setBounds (18, 420 + e * 34, 198, 30); list.setBounds (232, 74, 952, 660); }
    void paint (juce::Graphics& g) override { drawPanel (g, { 8, 6, 216, 380 }, "Category"); drawPanel (g, { 8, 392, 216, 350 }, "Uses engine"); drawPanel (g, { 228, 6, 964, 736 }); g.setColour (dim); g.setFont (font (11.5f)); g.drawText (juce::String ((int) found.size()) + " of " + juce::String ((int) items.size()) + " sounds. Loading one never changes the rhythm.", 236, 50, 700, 18, juce::Justification::centredLeft); }
    int getNumRows() override { return (int) found.size(); }
    void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected) override
    {
        if (! juce::isPositiveAndBelow (row, (int) found.size())) return; const auto& k = items[(size_t) found[(size_t) row]]; const bool now = k.name == p.presetName;
        if (selected || now) { g.setColour (now ? bronzeDim : panelHi); g.fillRect (0, 0, w, h - 1); } const bool f = p.isFavourite (k.name); juce::Path star; star.addStar ({ 18.0f, (float) h * 0.5f }, 5, 3.6f, 8.0f); g.setColour (f ? led : edge); g.fillPath (star);
        g.setColour (text); g.setFont (font (14, now)); g.drawText (k.name, 38, 0, 250, h, juce::Justification::centredLeft); g.setColour (dim); g.setFont (font (12)); g.drawText (k.category, 292, 0, 220, h, juce::Justification::centredLeft); g.drawFittedText (k.tags, 516, 0, w - 526, h, juce::Justification::centredLeft, 1);
    }
    void open (int row) { if (! juce::isPositiveAndBelow (row, (int) found.size())) return; const auto k = items[(size_t) found[(size_t) row]]; if (k.factory >= 0) p.loadSound (k.factory); else loadUserSound (p, k.file); if (listen.getToggleState() && p.core.meters.beat < 0) { if (sounding > 0) p.keyboard.noteOff (1, 60, 0); p.keyboard.noteOn (1, 60, 0.9f); sounding = 12; } list.repaint(); }
    void listBoxItemClicked (int row, const juce::MouseEvent& e) override { if (e.x < 34 && juce::isPositiveAndBelow (row, (int) found.size())) { p.toggleFavourite (items[(size_t) found[(size_t) row]].name); if (fav.getToggleState()) filter(); else list.repaintRow (row); return; } open (row); }
    void returnKeyPressed (int row) override { open (row); }
    void tick() override { if (sounding > 0 && --sounding == 0) p.keyboard.noteOff (1, 60, 0); }
};
std::unique_ptr<Page> makeBrowserPage (FragmentsProcessor& p) { return std::make_unique<BrowserPage> (p); }
}
