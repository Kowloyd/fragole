#pragma once
#include "PluginProcessor.h"
namespace ui
{
const juce::Colour ink { 0xff17191b }, panel { 0xff24272a }, panelHi { 0xff2d3134 }, edge { 0xff3b4044 }, text { 0xffd9d5cc }, dim { 0xff9a9c9b }, bronze { 0xffb98a4e }, bronzeDim { 0xff6b5334 }, led { 0xffe8a33d }, off { 0xff34383b }, red { 0xffc4553d }, alu { 0xff8c9194 };
inline juce::Font font (float h, bool bold = false) { return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain)); }
inline juce::Colour engineColour (int e) { static const juce::uint32 c[] { 0xffc77b4a, 0xffb9a15a, 0xff7fa37a, 0xffb35f52, 0xff6f9bad, 0xff9685a8 }; return juce::Colour (c[e % 6]); }

struct Look final : juce::LookAndFeel_V4
{
    Look();
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider::SliderStyle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool, bool) override;
    void drawComboBox (juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return font (12.5f); }
    void positionComboBoxText (juce::ComboBox& b, juce::Label& l) override { l.setBounds (4, 0, b.getWidth() - 18, b.getHeight()); l.setFont (getComboBoxFont (b)); }
};
void drawPanel (juce::Graphics&, juce::Rectangle<int>, const juce::String& title = {}, juce::Colour accent = bronze);

// A control generated from its ParamDef: knob, combo box, LED switch or fader. Right-click for MIDI learn.
class Control final : public juce::Component, private juce::Timer
{
public:
    enum Style { Auto, Fader };
    Control (FragmentsProcessor&, int param, Style = Auto, juce::String label = {});
    ~Control() override;
    void resized() override; void paint (juce::Graphics&) override; void mouseDown (const juce::MouseEvent&) override;
    int index() const { return param; }
    void setLabel (const juce::String& l) { if (l != label) { label = l; repaint(); } }
private:
    void timerCallback() override;
    FragmentsProcessor& proc; int param; Style style; juce::String label; std::unique_ptr<juce::Slider> slider; std::unique_ptr<juce::ComboBox> combo; std::unique_ptr<juce::ToggleButton> toggle; bool learning = false;
    std::unique_ptr<juce::SliderParameterAttachment> sa; std::unique_ptr<juce::ComboBoxParameterAttachment> ca; std::unique_ptr<juce::ButtonParameterAttachment> ba;
};
// Drag-to-edit number for pattern data that is not a host parameter.
class NumberBox final : public juce::Component
{
public:
    NumberBox (juce::String title, int lo, int hi, std::function<int()> get, std::function<void (int)> set, std::function<juce::String (int)> format = {});
    void paint (juce::Graphics&) override; void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
private:
    void put (int v) { set (juce::jlimit (lo, hi, v)); repaint(); }
    juce::String title; int lo, hi, start = 0; std::function<int()> get; std::function<void (int)> set; std::function<juce::String (int)> format;
};
}
