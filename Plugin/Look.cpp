#include "Look.h"
namespace ui
{
Look::Look()
{
    setColour (juce::ResizableWindow::backgroundColourId, ink); setColour (juce::PopupMenu::backgroundColourId, panel); setColour (juce::PopupMenu::textColourId, text); setColour (juce::PopupMenu::headerTextColourId, bronze);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, bronzeDim); setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white); setColour (juce::ComboBox::textColourId, text);
    setColour (juce::Slider::textBoxTextColourId, text); setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack); setColour (juce::TextEditor::backgroundColourId, ink); setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack); setColour (juce::TextEditor::focusedOutlineColourId, bronzeDim); setColour (juce::ScrollBar::thumbColourId, bronzeDim); setColour (juce::TextEditor::textColourId, text); setColour (juce::TextEditor::highlightColourId, bronzeDim);
    setColour (juce::MidiKeyboardComponent::whiteNoteColourId, juce::Colour (0xffc9c5bb)); setColour (juce::MidiKeyboardComponent::blackNoteColourId, juce::Colour (0xff1c1e20)); setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, led.withAlpha (0.75f)); setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, bronze.withAlpha (0.35f)); setColour (juce::MidiKeyboardComponent::shadowColourId, juce::Colours::transparentBlack);
}
void drawPanel (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& title, juce::Colour accent)
{
    const auto f = r.toFloat(); g.setGradientFill ({ panelHi, f.getX(), f.getY(), panel, f.getX(), f.getBottom(), false }); g.fillRoundedRectangle (f, 4);
    g.setColour (juce::Colours::black.withAlpha (0.45f)); g.drawRoundedRectangle (f.reduced (0.5f), 4, 1); g.setColour (juce::Colours::white.withAlpha (0.06f)); g.drawHorizontalLine (r.getY() + 1, f.getX() + 4, f.getRight() - 4);
    if (title.isNotEmpty()) { g.setColour (accent); g.setFont (font (12.0f, true)); g.drawText (title.toUpperCase(), r.getX() + 10, r.getY() + 4, r.getWidth() - 20, 16, juce::Justification::centredLeft); }
}
void Look::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    const auto b = juce::Rectangle<int> (x, y, w, h).toFloat(); const float d = juce::jmin (b.getWidth(), b.getHeight()) - 4, r = d * 0.5f, ang = a0 + pos * (a1 - a0); const auto c = b.getCentre();
    juce::Path track, val; track.addCentredArc (c.x, c.y, r, r, 0, a0, a1, true); g.setColour (off); g.strokePath (track, juce::PathStrokeType (3.0f));
    const bool bip = s.getMinimum() < 0 && std::abs (s.getMinimum() + s.getMaximum()) < 1.0e-6; const float from = bip ? 0.5f * (a0 + a1) : a0;
    val.addCentredArc (c.x, c.y, r, r, 0, juce::jmin (from, ang), juce::jmax (from, ang), true); g.setColour (s.findColour (juce::Slider::rotarySliderFillColourId)); g.strokePath (val, juce::PathStrokeType (3.0f));
    const float k = r - 5; g.setColour (juce::Colours::black.withAlpha (0.4f)); g.fillEllipse (c.x - k, c.y - k + 2, 2 * k, 2 * k);
    g.setGradientFill ({ alu, c.x, c.y - k, juce::Colour (0xff3f4447), c.x, c.y + k, false }); g.fillEllipse (c.x - k, c.y - k, 2 * k, 2 * k);                       // aluminium rim
    const float m = k - 1.8f; g.setGradientFill ({ juce::Colour (0xff2b2d2f), c.x, c.y - m, juce::Colour (0xff141516), c.x, c.y + m, false }); g.fillEllipse (c.x - m, c.y - m, 2 * m, 2 * m); // matte cap
    juce::Path p; p.addRoundedRectangle (-1.3f, -m + 1, 2.6f, m * 0.55f, 1); g.setColour (text); g.fillPath (p, juce::AffineTransform::rotation (ang).translated (c));
}
void Look::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle, juce::Slider& s)
{
    const auto b = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (2, 0); g.setColour (ink); g.fillRect (b); g.setColour (s.findColour (juce::Slider::rotarySliderFillColourId).withAlpha (0.85f)); g.fillRect (b.withTop (juce::jlimit (b.getY(), b.getBottom(), pos)));
}
void Look::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    const auto r = b.getLocalBounds().toFloat().reduced (1); const bool on = b.getToggleState(); const auto accent = b.findColour (juce::TextButton::buttonOnColourId);
    g.setColour (on ? accent.withMultipliedBrightness (down ? 0.8f : 1.0f) : (over ? edge : off)); g.fillRoundedRectangle (r, 3); g.setColour (juce::Colours::black.withAlpha (0.5f)); g.drawRoundedRectangle (r, 3, 1);
    if (b.hasKeyboardFocus (true)) { g.setColour (led); g.drawRoundedRectangle (r, 3, 1.5f); }
}
void Look::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool) { g.setFont (font (juce::jmin (13.0f, (float) b.getHeight() * 0.6f), true)); g.setColour (b.getToggleState() ? ink : text); g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (4, 0), juce::Justification::centred, 1); }
void Look::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool, bool)
{
    const auto r = b.getLocalBounds().toFloat(); const auto c = r.withSizeKeepingCentre (juce::jmin (34.0f, r.getWidth()), 17); g.setColour (ink); g.fillRoundedRectangle (c, 8.5f); g.setColour (edge); g.drawRoundedRectangle (c.reduced (0.5f), 8.5f, 1);
    const bool on = b.getToggleState(); const auto k = juce::Rectangle<float> (13, 13).withCentre ({ on ? c.getRight() - 8.5f : c.getX() + 8.5f, c.getCentreY() }); if (on) { g.setColour (led.withAlpha (0.25f)); g.fillEllipse (k.expanded (3)); } g.setColour (on ? led : alu.darker (0.5f)); g.fillEllipse (k);
}
void Look::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox&)
{ const juce::Rectangle<float> r (0, 0, (float) w, (float) h); g.setColour (ink); g.fillRoundedRectangle (r, 3); g.setColour (edge); g.drawRoundedRectangle (r.reduced (0.5f), 3, 1); juce::Path p; const float x = (float) w - 10, y = (float) h * 0.5f; p.addTriangle (x - 4, y - 2, x + 4, y - 2, x, y + 3); g.setColour (bronze); g.fillPath (p); }

Control::Control (FragmentsProcessor& p, int i, Style st, juce::String name) : proc (p), param (i), style (st), label (std::move (name))
{
    const auto& d = fx::paramDefs()[(size_t) i]; if (label.isEmpty()) label = d.name; auto& par = p.parameter (i); setTitle (label);
    const auto colour = d.group < 0 || d.group >= 12 ? bronze : engineColour (d.group % 6);
    if (d.kind == fx::Kind::Choice) { combo = std::make_unique<juce::ComboBox>(); int k = 1; for (auto& c : d.choices) combo->addItem (c, k++); ca = std::make_unique<juce::ComboBoxParameterAttachment> (par, *combo); addAndMakeVisible (*combo); combo->setTitle (label); combo->addMouseListener (this, true); }
    else if (d.kind == fx::Kind::Bool) { toggle = std::make_unique<juce::ToggleButton>(); ba = std::make_unique<juce::ButtonParameterAttachment> (par, *toggle); addAndMakeVisible (*toggle); toggle->setTitle (label); toggle->addMouseListener (this, true); }
    else
    {
        slider = std::make_unique<juce::Slider> (style == Fader ? juce::Slider::LinearBarVertical : juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox); slider->setColour (juce::Slider::rotarySliderFillColourId, colour);
        slider->setRotaryParameters (juce::MathConstants<float>::pi * 1.22f, juce::MathConstants<float>::pi * 2.78f, true); sa = std::make_unique<juce::SliderParameterAttachment> (par, *slider); slider->setDoubleClickReturnValue (true, d.def); slider->setTitle (label);
        slider->setPopupMenuEnabled (false); slider->onValueChange = [this] { repaint(); }; addAndMakeVisible (*slider); slider->addMouseListener (this, true);
    }
}
Control::~Control() { stopTimer(); }
void Control::resized()
{
    auto r = getLocalBounds();
    if (slider) { if (style == Fader) slider->setBounds (r.withTrimmedBottom (14)); else slider->setBounds (r.withTrimmedBottom (28)); }
    if (combo) combo->setBounds (r.withTrimmedBottom (18).removeFromBottom (24).reduced (2, 0));
    if (toggle) toggle->setBounds (r.withTrimmedBottom (18).removeFromBottom (24).withSizeKeepingCentre (38, 24));
}
void Control::paint (juce::Graphics& g)
{
    auto r = getLocalBounds(); g.setFont (font (11.0f)); g.setColour (learning ? led : dim); g.drawFittedText (learning ? juce::String ("MOVE A CC") : label, r.removeFromBottom (14), juce::Justification::centred, 1, 0.75f);
    if (proc.isLocked (param)) { g.setColour (red); g.fillRect ((float) getWidth() * 0.5f - juce::jmin (30.0f, (float) getWidth() * 0.36f), 3.0f, 5.0f, 5.0f); }
    for (int k = 0; k < fx::kConnections; ++k) { const auto c = proc.core.connection (k); if (c.used() && c.dest == param) { g.setColour (led); g.fillEllipse ((float) getWidth() * 0.5f + juce::jmin (26.0f, (float) getWidth() * 0.32f), 2, 6, 6); break; } } // modulated
    if (slider && style != Fader) { g.setColour (text); g.setFont (font (11.5f)); g.drawFittedText (proc.parameter (param).getCurrentValueAsText(), r.removeFromBottom (14), juce::Justification::centred, 1, 0.8f); }
}
void Control::mouseDown (const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu()) return;
    juce::PopupMenu m; const int cc = proc.ccFor (param); m.addSectionHeader (label); m.addItem (1, cc >= 0 ? "MIDI Learn (now CC " + juce::String (cc) + ")" : juce::String ("MIDI Learn")); m.addItem (2, "Clear MIDI CC", cc >= 0); m.addItem (3, "Reset to default"); m.addItem (5, "Protect from Randomize", true, proc.isLocked (param));
    if (fx::isModDestination (param)) { juce::PopupMenu q; for (int k = 1; k < fx::Src::count; ++k) q.addItem (100 + k, fx::sourceName (k)); m.addSubMenu ("Modulate with", q); bool any = false; for (int k = 0; k < fx::kConnections; ++k) { const auto c0 = proc.core.connection (k); any |= c0.used() && c0.dest == param; } m.addItem (4, "Remove modulation", any); }
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe = juce::Component::SafePointer<Control> (this)] (int r) { if (safe == nullptr) return; auto& c = *safe; auto& p = c.proc.parameter (c.param); if (r == 1) { c.proc.beginMidiLearn (c.param); c.learning = true; c.startTimerHz (8); c.repaint(); } else if (r == 2) c.proc.clearCc (c.param); else if (r == 3) p.setValueNotifyingHost (p.getDefaultValue()); else if (r == 5) { c.proc.toggleLock (c.param); c.repaint(); } else if (r == 4) { for (int k = 0; k < fx::kConnections; ++k) if (c.proc.core.connection (k).dest == c.param) c.proc.core.setConnection (k, {}); c.repaint(); } else if (r > 100) { c.proc.connect (r - 100, c.param, 0.25f); c.repaint(); } });
}
void Control::timerCallback() { if (proc.learningParam() != param) { learning = false; stopTimer(); repaint(); } }

NumberBox::NumberBox (juce::String t, int a, int b, std::function<int()> g, std::function<void (int)> s, std::function<juce::String (int)> f) : title (std::move (t)), lo (a), hi (b), get (std::move (g)), set (std::move (s)), format (std::move (f)) { setMouseCursor (juce::MouseCursor::UpDownResizeCursor); }
void NumberBox::paint (juce::Graphics& g)
{
    auto r = getLocalBounds(); if (title.isNotEmpty()) { g.setColour (dim); g.setFont (font (10.5f)); g.drawFittedText (title, r.removeFromTop (12), juce::Justification::centred, 1, 0.8f); }
    const auto f = r.toFloat().reduced (1); g.setColour (ink); g.fillRoundedRectangle (f, 3); g.setColour (edge); g.drawRoundedRectangle (f.reduced (0.5f), 3, 1); g.setColour (text); g.setFont (font (12.0f)); const int v = get(); g.drawFittedText (format ? format (v) : juce::String (v), r.reduced (2, 0), juce::Justification::centred, 1, 0.75f);
}
void NumberBox::mouseDown (const juce::MouseEvent&) { start = get(); }
void NumberBox::mouseDrag (const juce::MouseEvent& e) { put (start + (int) std::lround (-e.getDistanceFromDragStartY() * juce::jmax (0.12, (hi - lo) / 250.0))); }
void NumberBox::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) { put (get() + (w.deltaY > 0 ? 1 : -1)); }
}
