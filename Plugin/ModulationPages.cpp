#include "PluginEditor.h"
using namespace fx;
namespace ui
{
static juce::String destName (int d) { if (d >= kNumParams) return "Choose target"; const auto& p = paramDefs()[(size_t) d]; return (p.group >= 0 && p.group < 6 ? juce::String (engineName (p.group)) + ": " : p.group >= 6 && p.group < 12 ? "Track " + juce::String (p.group - 5) + ": " : juce::String()) + juce::String (p.name); }
static juce::PopupMenu destMenu()
{
    juce::PopupMenu m; auto group = [] (int g) { juce::PopupMenu s, mix; for (int i = 0; i < kNumParams; ++i) if (paramDefs()[(size_t) i].group == g && isModDestination (i)) { const bool common = g >= 0 && g < 6 && i < engineIdx (g, 0); (common ? mix : s).addItem (i + 1, paramDefs()[(size_t) i].name); } if (mix.getNumItems() > 0) s.addSubMenu ("Channel", mix); return s; };
    for (int e = 0; e < 6; ++e) m.addSubMenu (engineName (e), group (e)); m.addSeparator(); m.addSubMenu ("Effects", group (12)); for (int t = 0; t < 6; ++t) m.addSubMenu ("Track " + juce::String (t + 1), group (6 + t)); m.addSubMenu ("Voices and Evolve", group (-1)); m.addSubMenu ("Morph", group (14)); return m;
}
struct ModulationPage final : Page
{
    struct Row final : juce::Component
    {
        FragmentsProcessor& p; int i; juce::ComboBox src, via; juce::TextButton dst, uni { "+/-" }, clear { "x" }; juce::Slider amt { juce::Slider::LinearBar, juce::Slider::NoTextBox }; std::unique_ptr<juce::SliderParameterAttachment> sa; Connection shown; bool first = true;
        Row (FragmentsProcessor& q, int k) : p (q), i (k)
        {
            for (int s = 0; s < Src::count; ++s) { src.addItem (s ? sourceName (s) : "-", s + 1); via.addItem (s ? sourceName (s) : "-", s + 1); }
            src.setTitle ("Source " + juce::String (k + 1)); via.setTitle ("Via " + juce::String (k + 1)); via.setTooltip ("Via: a second source that scales the amount"); uni.setTooltip ("+/- swings both ways, + only pushes one way"); amt.setTitle ("Amount " + juce::String (k + 1));
            src.onChange = [this] { edit ([this] (auto& c) { c.source = (uint8_t) juce::jmax (0, src.getSelectedId() - 1); }); }; via.onChange = [this] { edit ([this] (auto& c) { c.via = (uint8_t) juce::jmax (0, via.getSelectedId() - 1); }); }; uni.onClick = [this] { edit ([] (auto& c) { c.flags ^= Connection::Unipolar; }); }; clear.onClick = [this] { p.core.setConnection (i, {}); };
            dst.onClick = [this] { auto m = destMenu(); m.setLookAndFeel (&getLookAndFeel()); m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&dst), [safe = juce::Component::SafePointer<Row> (this)] (int r) { if (safe != nullptr && r > 0) safe->edit ([r] (auto& c) { c.dest = (uint16_t) (r - 1); }); }); };
            sa = std::make_unique<juce::SliderParameterAttachment> (p.parameter (modIdx (Mod::amt1 + k)), amt); amt.setDoubleClickReturnValue (true, 0); amt.onValueChange = [this] { repaint(); }; for (juce::Component* c : std::initializer_list<juce::Component*> { &src, &via, &dst, &uni, &clear, &amt }) addAndMakeVisible (*c); amt.setAlpha (0.001f);
        }
        template <class F> void edit (F f) { auto c = p.core.connection (i); f (c); p.core.setConnection (i, c); }
        void resized() override { src.setBounds (22, 1, 122, 21); amt.setBounds (148, 1, 92, 21); dst.setBounds (244, 1, 176, 21); via.setBounds (424, 1, 104, 21); uni.setBounds (532, 1, 28, 21); clear.setBounds (562, 1, 20, 21); }
        void paint (juce::Graphics& g) override
        {
            g.setColour (dim); g.setFont (font (10.5f)); g.drawText (juce::String (i + 1), 0, 0, 19, 23, juce::Justification::centredRight); const auto r = amt.getBounds().toFloat(); g.setColour (ink); g.fillRoundedRectangle (r, 3); const float v = (float) amt.getValue(), c = r.getCentreX(), x = c + v * (r.getWidth() * 0.5f - 2);
            g.setColour (shown.used() ? bronze : bronzeDim); g.fillRect (juce::Rectangle<float>::leftTopRightBottom (juce::jmin (c, x), r.getY() + 3, juce::jmax (c, x), r.getBottom() - 3)); if (shown.used()) { const float s = p.core.meters.source[shown.source]; g.setColour (led); g.fillRect (c + s * v * (r.getWidth() * 0.5f - 2) - 1, r.getY() + 1, 2.0f, r.getHeight() - 2); } g.setColour (text); g.drawText (juce::String (juce::roundToInt (v * 100)) + "%", r.reduced (4, 0), juce::Justification::centredRight);
        }
        void refresh() { const auto c = p.core.connection (i); if (first || ! (c == shown)) { shown = c; first = false; src.setSelectedId (c.source + 1, juce::dontSendNotification); via.setSelectedId (c.via + 1, juce::dontSendNotification); dst.setButtonText (destName (c.dest)); uni.setButtonText (c.flags & Connection::Unipolar ? "+" : "+/-"); repaint(); } else if (c.used()) repaint (amt.getBounds()); }
    };
    struct Tab { juce::String name; std::vector<std::vector<int>> rows; bool faders = false; };
    FragmentsProcessor& p; juce::OwnedArray<Row> rows; juce::OwnedArray<juce::TextButton> tabs; juce::OwnedArray<Control> controls; std::vector<std::vector<std::vector<Control*>>> cells; std::vector<Tab> defs; int shown = 0; juce::Viewport none;
    std::vector<std::pair<int, juce::Rectangle<int>>> scopes; float history[Src::count][90] {}; int head = 0;
    explicit ModulationPage (FragmentsProcessor& q) : p (q)
    {
        auto seq = [] (int a, int n) { std::vector<int> v; for (int i = 0; i < n; ++i) v.push_back (a + i); return v; };
        defs = { { "LFO 1-4", { seq (Mod::shape1, 4), seq (Mod::shape2, 4), seq (Mod::shape3, 4), seq (Mod::shape4, 4) } }, { "CUSTOM SHAPE", { seq (Mod::c1, 16) }, true }, { "ADSR 1-6", { seq (Mod::a1, 12), seq (Mod::a4, 12) } }, { "DECAY 1-6", { seq (Mod::d1, 12) } }, { "RANDOM", { [&] { auto v = seq (Mod::rrate1, 8); v.push_back (Mod::shRate); return v; }() } }, { "STEPS", { seq (Mod::s1, 16), { Mod::stepRate, Mod::stepLen } }, true }, { "FOLLOW / CLOCK / GEN", { { Mod::folSrc, Mod::folAtt, Mod::folRel, Mod::clkRate, Mod::clkWidth, Mod::genRate, Mod::genChange } } } };
        for (int t = 0; t < (int) defs.size(); ++t)
        {
            auto* b = tabs.add (new juce::TextButton (defs[(size_t) t].name)); b->setColour (juce::TextButton::buttonOnColourId, bronze); b->onClick = [this, t] { show (t); }; addAndMakeVisible (b); std::vector<std::vector<Control*>> rr;
            for (size_t r = 0; r < defs[(size_t) t].rows.size(); ++r) { std::vector<Control*> cc; const auto& ids = defs[(size_t) t].rows[r]; for (size_t k = 0; k < ids.size(); ++k) { const bool fader = defs[(size_t) t].faders && ids.size() == 16; auto* c = controls.add (new Control (p, modIdx (ids[k]), fader ? Control::Fader : Control::Auto, fader ? juce::String ((int) k + 1) : juce::String())); addChildComponent (c); cc.push_back (c); } rr.push_back (cc); }
            cells.push_back (rr);
        }
        for (int i = 0; i < kConnections; ++i) addAndMakeVisible (rows.add (new Row (p, i))); show (0);
    }
    void show (int t) { shown = t; for (auto* c : controls) c->setVisible (false); for (auto& r : cells[(size_t) t]) for (auto* c : r) c->setVisible (true); for (int i = 0; i < tabs.size(); ++i) tabs[i]->setToggleState (i == t, juce::dontSendNotification); repaint(); }
    void resized() override
    {
        for (int i = 0; i < tabs.size(); ++i) tabs[i]->setBounds (16 + i * 134, 12, 130, 24);
        for (auto& tab : cells) { const bool lfo = tab.size() == 4; const int n = (int) tab.size(), w = lfo ? 582 : 1168, h = lfo ? 122 : (246 / n); for (int r = 0; r < n; ++r) { const int x = lfo ? 16 + (r % 2) * 586 : 16, y = lfo ? 46 + (r / 2) * 122 : 46 + r * h; auto& row = tab[(size_t) r]; const float cw = juce::jmin (130.0f, (float) (lfo ? w - 110 : w) / (float) row.size()); for (size_t k = 0; k < row.size(); ++k) row[k]->setBounds (juce::Rectangle<float> ((float) x + cw * (float) k, (float) y, cw, (float) juce::jmin (h - 8, 118)).reduced (3, 0).toNearestInt()); } }
        for (int i = 0; i < kConnections; ++i) rows[i]->setBounds (14 + (i / 16) * 590, 346 + (i % 16) * 24, 584, 23);
    }
    void scope (juce::Graphics& g, int s, juce::Rectangle<int> r) { g.setColour (ink); g.fillRoundedRectangle (r.toFloat(), 3); juce::Path q; for (int i = 0; i < 90; ++i) { const float v = history[s][(head + i) % 90], x = (float) r.getX() + (float) r.getWidth() * (float) i / 89.0f, y = (float) r.getCentreY() - v * ((float) r.getHeight() * 0.45f); if (i) q.lineTo (x, y); else q.startNewSubPath (x, y); } g.setColour (bronze); g.strokePath (q, juce::PathStrokeType (1.4f)); }
    void paint (juce::Graphics& g) override
    {
        drawPanel (g, { 8, 4, 1184, 296 }); drawPanel (g, { 8, 306, 1184, 436 }, "Modulation matrix"); g.setFont (font (10.5f)); g.setColour (dim); for (int c = 0; c < 2; ++c) { const int x = 14 + c * 590; g.drawText ("Source", x + 24, 327, 100, 14, juce::Justification::centredLeft); g.drawText ("Amount", x + 148, 327, 92, 14, juce::Justification::centredLeft); g.drawText ("Target", x + 246, 327, 100, 14, juce::Justification::centredLeft); g.drawText ("Via", x + 426, 327, 60, 14, juce::Justification::centredLeft); }
        if (shown == 0) for (int k = 0; k < 4; ++k) scope (g, Src::Lfo1 + k, { 492 + (k % 2) * 586, 62 + (k / 2) * 122, 96, 60 });
        else if (shown == 5) scope (g, Src::Steps, { 300, 180, 300, 90 }); else if (shown == 4) for (int k = 0; k < 5; ++k) scope (g, Src::Random1 + k, { 20 + k * 230, 190, 220, 80 });
    }
    void tick() override { for (int s = 0; s < Src::count; ++s) history[s][head] = p.core.meters.source[(size_t) s]; head = (head + 1) % 90; for (auto* r : rows) r->refresh(); if (shown == 0 || shown == 4 || shown == 5) repaint (8, 46, 1184, 250); }
};
std::unique_ptr<Page> makeModulationPage (FragmentsProcessor& p) { return std::make_unique<ModulationPage> (p); }

struct MorphPage final : Page
{
    FragmentsProcessor& p; juce::OwnedArray<Control> ctl; struct Scene { juce::TextButton store { "STORE CURRENT" }, choose { "CHOOSE SOUND" }, recall { "EDIT" }, clear { "CLEAR" }; } sc[4]; const juce::Rectangle<int> pad { 300, 40, 600, 600 }; float mx = 0, my = 0;
    explicit MorphPage (FragmentsProcessor& q) : p (q)
    {
        for (int i = 0; i < Mor::count; ++i) addAndMakeVisible (ctl.add (new Control (p, morphIdx (i))));
        for (int k = 0; k < 4; ++k)
        {
            auto& s = sc[k]; for (auto* b : { &s.store, &s.choose, &s.recall, &s.clear }) addAndMakeVisible (*b); s.store.onClick = [this, k] { p.storeScene (k); repaint(); }; s.clear.onClick = [this, k] { p.core.clearScene (k); repaint(); }; s.recall.setTooltip ("Load this scene into the knobs, change it, then store it again"); s.recall.onClick = [this, k] { p.recallScene (k); };
            s.choose.onClick = [this, k] { juce::PopupMenu m; const auto& f = factoryPresets(); juce::StringArray cats; for (auto& x : f) cats.addIfNotAlreadyThere (x.category); for (auto& c : cats) { juce::PopupMenu q2; for (size_t i = 0; i < f.size(); ++i) if (c == f[i].category) q2.addItem ((int) i + 1, f[i].name); m.addSubMenu (c, q2); } m.setLookAndFeel (&getLookAndFeel()); m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&sc[k].choose), [safe = juce::Component::SafePointer<MorphPage> (this), k] (int r) { if (safe != nullptr && r > 0) { safe->p.storeSceneFrom (k, r - 1); safe->repaint(); } }); };
        }
    }
    static juce::Point<int> corner (int k) { static const int x[] { 0, 1, 1, 0 }, y[] { 0, 0, 1, 1 }; return { x[k], y[k] }; }
    juce::Rectangle<int> box (int k) const { const auto c = corner (k); return { c.x ? 912 : 8, c.y ? 336 : 40, 280, 200 }; }
    void resized() override
    {
        for (int k = 0; k < 4; ++k) { auto b = box (k).reduced (14, 0); sc[k].store.setBounds (b.getX(), b.getY() + 84, 122, 30); sc[k].choose.setBounds (b.getX() + 130, b.getY() + 84, 122, 30); sc[k].recall.setBounds (b.getX(), b.getY() + 122, 122, 30); sc[k].clear.setBounds (b.getX() + 130, b.getY() + 122, 122, 30); }
        for (int i = 0; i < ctl.size(); ++i) ctl[i]->setBounds (180 + i * 142, 650, 130, 86);
    }
    void set (float x, float y) { for (auto [i, v] : { std::pair<int, float> { Mor::x, x }, { Mor::y, y } }) p.parameter (morphIdx (i)).setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, v)); if (p.value (morphIdx (Mor::amount)) <= 0) p.parameter (morphIdx (Mor::amount)).setValueNotifyingHost (1); }
    // Edge sliders: morph between two neighbouring scenes only.
    juce::Rectangle<int> edgeBar (int k) const { return { 300 + k * 152, 8, 144, 26 }; }
    void setEdge (int k, float v) { v = juce::jlimit (0.0f, 1.0f, v); static const float x0[] { 0, 1, 1, 0 }, y0[] { 0, 0, 1, 1 }; const int n = (k + 1) & 3; set (x0[k] + (x0[n] - x0[k]) * v, y0[k] + (y0[n] - y0[k]) * v); }
    bool dragging = false; int edgeDrag = -1;
    void mouseDown (const juce::MouseEvent& e) override { dragging = pad.contains (e.getPosition()); edgeDrag = -1; for (int k = 0; k < 4; ++k) if (edgeBar (k).contains (e.getPosition())) { edgeDrag = k; dragging = true; } if (dragging) { for (int i : { (int) Mor::x, (int) Mor::y }) p.parameter (morphIdx (i)).beginChangeGesture(); mouseDrag (e); } }
    void mouseDrag (const juce::MouseEvent& e) override { if (edgeDrag >= 0) { const auto b = edgeBar (edgeDrag); setEdge (edgeDrag, (float) (e.x - b.getX() - 8) / (float) (b.getWidth() - 16)); } else if (dragging) set ((float) (e.x - pad.getX()) / (float) pad.getWidth(), (float) (e.y - pad.getY()) / (float) pad.getHeight()); }
    void mouseUp (const juce::MouseEvent&) override { if (dragging) for (int i : { (int) Mor::x, (int) Mor::y }) p.parameter (morphIdx (i)).endChangeGesture(); dragging = false; }
    void paint (juce::Graphics& g) override
    {
        static const char* names[] { "A", "B", "C", "D" }; const juce::uint32 cs[] { 0xffc77b4a, 0xff7fa37a, 0xff6f9bad, 0xff9685a8 };
        for (int k = 0; k < 4; ++k) { drawPanel (g, box (k), "Scene " + juce::String (names[k]), juce::Colour (cs[k])); g.setColour (p.core.sceneFilled (k) ? text : dim); g.setFont (font (18, true)); g.drawFittedText (p.core.sceneFilled (k) ? p.sceneName[k] : juce::String ("Empty"), box (k).reduced (14, 0).withY (box (k).getY() + 34).withHeight (30), juce::Justification::centredLeft, 1); }
        for (int k = 0; k < 4; ++k) { const auto r = edgeBar (k).toFloat(); const int n = (k + 1) & 3; g.setGradientFill ({ juce::Colour (cs[k]).withAlpha (0.55f), r.getX(), 0, juce::Colour (cs[n]).withAlpha (0.55f), r.getRight(), 0, false }); g.fillRoundedRectangle (r, 4); g.setColour (text); g.setFont (font (12, true)); g.drawText (juce::String (names[k]) + " / " + names[n], edgeBar (k), juce::Justification::centred); const float along = k == 0 ? mx : k == 1 ? my : k == 2 ? 1 - mx : 1 - my, away = k == 0 ? my : k == 1 ? 1 - mx : k == 2 ? 1 - my : mx; if (away < 0.02f) { g.setColour (led); g.fillRoundedRectangle (r.getX() + 6 + along * (r.getWidth() - 16), r.getY() + 3, 4, r.getHeight() - 6, 2); } }
        g.setColour (ink); g.fillRoundedRectangle (pad.toFloat(), 6); g.setColour (edge); g.drawRoundedRectangle (pad.toFloat(), 6, 1.5f); for (int i = 1; i < 4; ++i) { g.setColour (edge.withAlpha (0.5f)); g.drawVerticalLine (pad.getX() + pad.getWidth() * i / 4, (float) pad.getY() + 1, (float) pad.getBottom() - 1); g.drawHorizontalLine (pad.getY() + pad.getHeight() * i / 4, (float) pad.getX() + 1, (float) pad.getRight() - 1); }
        for (int k = 0; k < 4; ++k) { const auto c = corner (k); const bool f = p.core.sceneFilled (k); g.setColour (juce::Colour (cs[k]).withAlpha (f ? 1.0f : 0.3f)); g.setFont (font (30, true)); g.drawText (names[k], c.x ? pad.getRight() - 50 : pad.getX() + 14, c.y ? pad.getBottom() - 46 : pad.getY() + 10, 36, 36, juce::Justification::centred); }
        const bool on = p.value (morphIdx (Mor::amount)) > 0; const float x = (float) pad.getX() + mx * (float) pad.getWidth(), y = (float) pad.getY() + my * (float) pad.getHeight(); g.setColour (led.withAlpha (on ? 0.25f : 0.1f)); g.fillEllipse (x - 18, y - 18, 36, 36); g.setColour (on ? led : dim); g.fillEllipse (x - 8, y - 8, 16, 16);
        bool any = false; for (int k = 0; k < 4; ++k) any |= p.core.sceneFilled (k); if (! any) { g.setColour (dim); g.setFont (font (14)); g.drawFittedText ("Put a sound in two or more scenes, then drag here", pad.reduced (80), juce::Justification::centred, 2); }
    }
    void tick() override { const bool on = p.value (morphIdx (Mor::amount)) > 0; mx = on ? p.core.meters.morphX.load() : p.value (morphIdx (Mor::x)); my = on ? p.core.meters.morphY.load() : p.value (morphIdx (Mor::y)); repaint(); }
};
std::unique_ptr<Page> makeMorphPage (FragmentsProcessor& p) { return std::make_unique<MorphPage> (p); }
}
