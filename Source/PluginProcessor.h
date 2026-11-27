#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <vector>

class BruteLineProcessor : public juce::AudioProcessor
{
public:
    BruteLineProcessor();
    ~BruteLineProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Brute Line"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 5.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    juce::AudioProcessorValueTreeState apvts;

private:
    void fxSat   (juce::AudioBuffer<float>&, float drive, float mix);
    void fxDist  (juce::AudioBuffer<float>&, float drive, float tone, float mix);
    void fxGrain (juce::AudioBuffer<float>&, float sizeMs, float density, float glitch, float mix);
    void fxDelay (juce::AudioBuffer<float>&, float timeMs, float feedback, float mix);
    void fxRev   (juce::AudioBuffer<float>&, float size, float damp, float mix);

    double sr = 44100.0;

    // distortion
    float distLP[2] {};

    // grain / glitch
    struct Grain { bool on = false; float pos = 0.f, inc = 1.f; int len = 1, age = 0; };
    std::array<std::vector<float>, 2> gBuf;
    int gW = 0, gSize = 1;
    Grain grains[8];
    int stutLen = 1, stutStart = 0, stutLeft = 0, stutPos = 0;
    juce::Random rng;

    // delay
    std::array<std::vector<float>, 2> dBuf;
    int dW = 0, dSize = 1;
    float dLP[2] {};
    juce::SmoothedValue<float> dTime;

    // reverb
    juce::Reverb reverb;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BruteLineProcessor)
};
