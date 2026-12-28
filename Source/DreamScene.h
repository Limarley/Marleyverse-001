#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace dream
{
// The palette: smoked Orchid-like violet plastic under a midnight sky
inline const juce::Colour violet { 0xff56308a }, deep { 0xff2a0f52 }, ink { 0xff0b0416 }, lilac { 0xffb9a2e8 },
                          pink { 0xffe06aa6 }, peach { 0xffffd2b0 }, sky { 0xff7a9be0 }, mint { 0xff9fe3cb },
                          orange { 0xffff8a3d }, red { 0xffee3344 }, cream { 0xfff1e6ea };

juce::Font label (float height);
juce::Font pixel (float height);
juce::Font screen (float height);

// Sky, clouds, floor, door and the instrument body. Static, painted once per size.
class Scene : public juce::Component
{
public:
    Scene();
    void paint (juce::Graphics&) override;
    static juce::Rectangle<float> body() { return { 44.0f, 132.0f, 1112.0f, 640.0f }; }
private:
    juce::Image clouds;
};

// The eye that watches the pointer, blinks, and widens with the sound.
class Eye : public juce::Component, private juce::Timer
{
public:
    explicit Eye (std::function<float()> level);
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override;
    std::function<float()> getLevel;
    juce::Point<float> gaze;
    float pupil = 0.4f, lid = 1.0f;
    int untilBlink = 90, blink = 0;
};
}
