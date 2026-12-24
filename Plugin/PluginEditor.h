#pragma once
#include "Look.h"
namespace ui
{
struct Page : juce::Component { virtual void tick() {} };
std::unique_ptr<Page> makeMainPage (FragmentsProcessor&, std::function<void (int)> editEngine);
std::unique_ptr<Page> makeEnginePage (FragmentsProcessor&);
void showEngine (Page&, int engine);
std::unique_ptr<Page> makeSequencerPage (FragmentsProcessor&);
std::unique_ptr<Page> makeEffectsPage (FragmentsProcessor&);
std::unique_ptr<Page> makeModulationPage (FragmentsProcessor&);
std::unique_ptr<Page> makeMorphPage (FragmentsProcessor&);
std::unique_ptr<Page> makeDesignPage (FragmentsProcessor&);
std::unique_ptr<Page> makeBrowserPage (FragmentsProcessor&);
void loadUserSound (FragmentsProcessor&, const juce::File&);
// Menus and file dialogs for sounds, rhythms and single channels, shared by header and channel strips.
void presetMenu (FragmentsProcessor&, juce::Component& target, fx::State::Contents, int channel = -1);
void savePreset (FragmentsProcessor&, fx::State::Contents, int channel = -1);
void loadPreset (FragmentsProcessor&, fx::State::Contents, int channel = -1);
}
class FragmentsEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit FragmentsEditor (FragmentsProcessor&);
    ~FragmentsEditor() override;
    void resized() override; void paint (juce::Graphics&) override;
    void showPage (int); void showEngine (int);
    static constexpr int W = 1200, H = 820;
private:
    struct Face; void timerCallback() override;
    FragmentsProcessor& proc; ui::Look look; std::unique_ptr<Face> face; juce::TooltipWindow tips { this, 600 };
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FragmentsEditor)
};
