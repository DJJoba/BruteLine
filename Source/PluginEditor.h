#pragma once
#include "PluginProcessor.h"

struct BruteLook : public juce::LookAndFeel_V4
{
    BruteLook();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    juce::Font getLabelFont (juce::Label& l) override { return l.getFont().boldened(); }
    juce::Font getComboBoxFont (juce::ComboBox&) override
    {
        return juce::Font (juce::FontOptions (14.f, juce::Font::bold));
    }
};

class BruteLineEditor : public juce::AudioProcessorEditor
{
public:
    explicit BruteLineEditor (BruteLineProcessor&);
    ~BruteLineEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAtt  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    struct Knob
    {
        juce::Slider s;
        juce::Label l;
        std::unique_ptr<SliderAtt> a;
    };

    struct Panel
    {
        juce::String title;
        juce::Label orderLabel;
        juce::ComboBox order;
        std::unique_ptr<ComboAtt> oa;
        std::vector<std::unique_ptr<Knob>> knobs;
    };

    void setupKnob (Knob&, const char* id, const char* name);
    void paintTitle (juce::Graphics&);

    BruteLineProcessor& proc;
    BruteLook look;
    std::vector<std::unique_ptr<Panel>> panels;
    Knob outKnob;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BruteLineEditor)
};
