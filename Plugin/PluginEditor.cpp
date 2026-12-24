#include "PluginEditor.h"
using namespace fx;
struct FragmentsEditor::Face final : juce::Component
{
    FragmentsEditor& ed; FragmentsProcessor& proc; juce::TextButton tab[7], play { "PLAY" }; std::unique_ptr<juce::ButtonParameterAttachment> pa; juce::ComboBox speed; std::unique_ptr<juce::ComboBoxParameterAttachment> spa;
    // Page 7 is the sound browser. It has no tab: the sound name in the header opens it.
    struct Row { juce::TextButton prev { "<" }, name, next { ">" }, save { "SAVE" }, load { "LOAD" }; } rows[2]; // 0 sound, 1 rhythm
    ui::Control master, tempo; std::unique_ptr<ui::Page> page[8]; int shown = 0, before = 0; float ml = 0, mr = 0, gr = 1; int voices = 0;
    Face (FragmentsEditor& e, FragmentsProcessor& p) : ed (e), proc (p), master (p, Glo::master, ui::Control::Auto, "Master"), tempo (p, Glo::tempo)
    {
        static const char* names[] { "MAIN", "ENGINES", "SEQ", "FX", "MOD", "MORPH", "DESIGN" };
        for (int i = 0; i < 7; ++i) { addAndMakeVisible (tab[i]); tab[i].setButtonText (names[i]); tab[i].setColour (juce::TextButton::buttonOnColourId, ui::bronze); tab[i].onClick = [this, i] { ed.showPage (i); }; }
        for (int k = 0; k < 2; ++k)
        {
            auto& r = rows[k]; const auto what = k ? State::Rhythm : State::Sound; for (auto* b : { &r.prev, &r.name, &r.next, &r.save, &r.load }) addAndMakeVisible (*b);
            auto step = [this, k] (int d) { if (k == 0) { const int n = proc.getNumPrograms(); proc.loadSound ((proc.getCurrentProgram() + d + n) % n); } else { const int n = (int) factoryRhythms().size(); proc.loadRhythm ((proc.rhythmIndex() + d + n) % n); } };
            r.prev.onClick = [step] { step (-1); }; r.next.onClick = [step] { step (1); }; r.name.onClick = [this, what, &r] { if (what == State::Rhythm) ui::presetMenu (proc, r.name, what); else if (shown == 7) ed.showPage (before); else { before = shown; ed.showPage (7); } }; r.save.onClick = [this, what] { ui::savePreset (proc, what); }; r.load.onClick = [this, what] { ui::loadPreset (proc, what); };
        }
        for (int i = 0; i < 3; ++i) speed.addItem (juce::StringArray { "1/2x", "1x", "2x" }[i], i + 1);
        spa = std::make_unique<juce::ComboBoxParameterAttachment> (p.parameter (Glo::speed), speed); speed.setTitle ("Pattern speed"); speed.setTooltip ("Half time, normal or double time. Changes on the next bar line"); addAndMakeVisible (speed);
        addAndMakeVisible (play); play.setClickingTogglesState (true); play.setColour (juce::TextButton::buttonOnColourId, ui::led); pa = std::make_unique<juce::ButtonParameterAttachment> (p.parameter (Glo::seqRun), play); addAndMakeVisible (master); addAndMakeVisible (tempo);
        page[0] = ui::makeMainPage (p, [this] (int e2) { ed.showEngine (e2); }); page[1] = ui::makeEnginePage (p); page[2] = ui::makeSequencerPage (p); page[3] = ui::makeEffectsPage (p); page[4] = ui::makeModulationPage (p); page[5] = ui::makeMorphPage (p); page[6] = ui::makeDesignPage (p); page[7] = ui::makeBrowserPage (p); for (auto& q : page) addChildComponent (*q);
    }
    void resized() override
    {
        int x = 188; for (int i = 0; i < 7; ++i) { const int w[] { 48, 72, 42, 34, 46, 62, 66 }; tab[i].setBounds (x, 20, w[i], 30); x += w[i] + 3; }
        for (int k = 0; k < 2; ++k) { const int y = 7 + k * 30; auto& r = rows[k]; r.prev.setBounds (642, y, 24, 26); r.name.setBounds (668, y, 184, 26); r.next.setBounds (854, y, 24, 26); r.save.setBounds (882, y, 44, 26); r.load.setBounds (928, y, 46, 26); }
        play.setBounds (978, 7, 54, 28); speed.setBounds (979, 39, 52, 23); tempo.setBounds (1032, 2, 52, 68); master.setBounds (1086, 2, 52, 68); for (auto& q : page) q->setBounds (0, 72, W, H - 72);
    }
    void paint (juce::Graphics& g) override
    {
        g.setGradientFill ({ juce::Colour (0xff202325), 0, 0, ui::ink, 0, (float) H, false }); g.fillAll(); ui::drawPanel (g, { 6, 0, W - 12, 70 });
        g.setColour (ui::text); g.setFont (ui::font (23, true)); g.drawText ("FRAGMENTS", 20, 14, 150, 26, juce::Justification::centredLeft); g.setColour (ui::bronze); g.drawText ("X", 166, 14, 24, 26, juce::Justification::centredLeft);
        g.setColour (ui::dim); g.setFont (ui::font (11)); g.drawText ("Voices " + juce::String (voices) + " / 16    " + juce::String (proc.core.meters.num.load()) + "/" + juce::String (proc.core.meters.den.load()) + (gr < 0.98f ? "    Limiting" : ""), 20, 42, 200, 14, juce::Justification::centredLeft);
        g.setFont (ui::font (11, true)); g.setColour (ui::bronze); g.drawText ("SOUND", 584, 7, 54, 26, juce::Justification::centredRight); g.drawText ("RHYTHM", 580, 37, 58, 26, juce::Justification::centredRight);
        for (int c = 0; c < 2; ++c) { const juce::Rectangle<int> m (1144 + c * 14, 10, 10, 50); g.setColour (ui::ink); g.fillRect (m); const float v = juce::jlimit (0.0f, 1.0f, 1.0f + juce::Decibels::gainToDecibels (c ? mr : ml, -60.0f) / 60.0f); g.setColour (v > 0.97f ? ui::red : ui::led); g.fillRect (m.withTrimmedTop ((int) (50 * (1 - v)))); }
    }
    void tick() { auto& m = proc.core.meters; ml = m.left; mr = m.right; gr = m.reduction; voices = m.voices; rows[0].name.setButtonText (proc.presetName); rows[1].name.setButtonText (proc.rhythmName); repaint (0, 0, 188, 70); repaint (1140, 0, 60, 70); page[shown]->tick(); }
};
FragmentsEditor::FragmentsEditor (FragmentsProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&look); face = std::make_unique<Face> (*this, p); addAndMakeVisible (*face); setResizable (true, true); setResizeLimits (W * 3 / 4, H * 3 / 4, W * 3 / 2, H * 3 / 2); getConstrainer()->setFixedAspectRatio ((double) W / H); showPage (0); setSize (W, H); startTimerHz (30);
}
namespace ui { void closeDialogs(); }
FragmentsEditor::~FragmentsEditor() { stopTimer(); ui::closeDialogs(); face.reset(); setLookAndFeel (nullptr); }
void FragmentsEditor::paint (juce::Graphics& g) { g.fillAll (ui::ink); }
void FragmentsEditor::resized() { face->setBounds (0, 0, W, H); face->setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) W)); }
void FragmentsEditor::showPage (int i) { face->shown = i; for (int k = 0; k < 8; ++k) { face->page[k]->setVisible (k == i); if (k < 7) face->tab[k].setToggleState (k == i, juce::dontSendNotification); } }
void FragmentsEditor::showEngine (int e) { ui::showEngine (*face->page[1], e); showPage (1); }
void FragmentsEditor::timerCallback() { face->tick(); }
namespace ui
{
static juce::File folder (State::Contents w, int c) { return FragmentsProcessor::userFolder (w, c); }
static void setName (FragmentsProcessor& p, State::Contents w, int c, const juce::String& n) { if (w == State::Rhythm) p.rhythmName = n; else if (w == State::Channel) p.channelName[c] = n; else { p.presetName = n; for (int e = 0; e < 6; ++e) if (p.value (commonIdx (e, Com::lock)) < 0.5f) p.channelName[e] = p.value (commonIdx (e, Com::on)) > 0.5f ? n : juce::String ("Empty"); } }
static void loadFile (FragmentsProcessor& p, const juce::File& f, State::Contents w, int c)
{ if (p.loadStateText (f.loadFileAsString(), c)) setName (p, w, c, f.getFileNameWithoutExtension()); else juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Preset not loaded", c >= 0 ? f.getFileName() + " is not a sound for the " + engineName (c) + " channel." : f.getFileName() + " is not a FRAGMENTS X preset."); }
void presetMenu (FragmentsProcessor& p, juce::Component& target, State::Contents w, int c)
{
    juce::PopupMenu m; std::vector<std::pair<juce::String, int>> items; juce::StringArray cats; std::vector<juce::String> names;
    if (w == State::Rhythm) for (size_t i = 0; i < factoryRhythms().size(); ++i) { items.push_back ({ factoryRhythms()[i].category, (int) i }); names.push_back (factoryRhythms()[i].name); }
    else for (size_t i = 0; i < factoryPresets().size(); ++i) { names.push_back (factoryPresets()[i].name); items.push_back ({ factoryPresets()[i].category, (int) i }); }
    if (w == State::Channel) { const auto ok = presetsForChannel (c); m.addSectionHeader (juce::String (engineName (c)) + " sounds"); juce::StringArray groups; for (int i : ok) groups.addIfNotAlreadyThere (items[(size_t) i].first); for (auto& k : groups) { juce::PopupMenu s; for (int i : ok) if (items[(size_t) i].first == k) s.addItem (i + 1, names[(size_t) i], true, p.channelName[c] == names[(size_t) i]); m.addSubMenu (k, s); } }
    else { const auto now = w == State::Rhythm ? p.rhythmName : p.presetName; for (auto& i : items) cats.addIfNotAlreadyThere (i.first); for (auto& k : cats) { juce::PopupMenu s; for (auto& i : items) if (i.first == k) s.addItem (i.second + 1, names[(size_t) i.second], true, now == names[(size_t) i.second]); m.addSubMenu (k, s); } }
    auto files = folder (w, c).findChildFiles (juce::File::findFiles, true, "*.fxpreset"); files.sort(); juce::PopupMenu u; for (int i = 0; i < files.size(); ++i) u.addItem (1000 + i, files[i].getFileNameWithoutExtension()); m.addSeparator(); m.addSubMenu ("User", u, files.size() > 0);
    if (w == State::Channel) { m.addSeparator(); m.addItem (901, "Save this channel..."); m.addItem (902, "Load from file..."); }
    m.setLookAndFeel (&target.getLookAndFeel()); m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&target), [safe = juce::Component::SafePointer<juce::Component> (&target), &p, files, w, c] (int r) { if (safe == nullptr || r == 0) return; if (r == 901) savePreset (p, w, c); else if (r == 902) loadPreset (p, w, c); else if (r >= 1000) loadFile (p, files[r - 1000], w, c); else if (w == State::Rhythm) p.loadRhythm (r - 1); else if (w == State::Channel) p.loadChannel (c, r - 1); else p.loadSound (r - 1); });
}
static std::unique_ptr<juce::FileChooser>& chooser() { static std::unique_ptr<juce::FileChooser> f; return f; }
void savePreset (FragmentsProcessor& p, State::Contents w, int c)
{
    const auto dir = folder (w, c); dir.createDirectory(); const auto name = w == State::Rhythm ? p.rhythmName : w == State::Channel ? p.channelName[c] : p.presetName; chooser() = std::make_unique<juce::FileChooser> (w == State::Rhythm ? "Save rhythm" : w == State::Channel ? "Save channel sound" : "Save sound", dir.getChildFile (name + ".fxpreset"), "*.fxpreset");
    chooser()->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting, [&p, w, c] (const juce::FileChooser& f) { auto r = f.getResult(); if (r == juce::File()) return; r = r.withFileExtension ("fxpreset"); if (r.replaceWithText (p.stateText (w, c))) setName (p, w, c, r.getFileNameWithoutExtension()); else juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Preset not saved", "Could not write to " + r.getFullPathName()); });
}
void loadPreset (FragmentsProcessor& p, State::Contents w, int c)
{
    chooser() = std::make_unique<juce::FileChooser> ("Load preset", folder (w, c), "*.fxpreset");
    chooser()->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [&p, w, c] (const juce::FileChooser& f) { const auto r = f.getResult(); if (r != juce::File()) loadFile (p, r, w, c); });
}
void loadUserSound (FragmentsProcessor& p, const juce::File& f) { loadFile (p, f, State::Sound, -1); }
void closeDialogs() { chooser().reset(); }
}
