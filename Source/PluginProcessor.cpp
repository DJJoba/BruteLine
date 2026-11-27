#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <algorithm>
#include <cmath>

using APVTS = juce::AudioProcessorValueTreeState;

APVTS::ParameterLayout BruteLineProcessor::createLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;

    auto f = [&p] (const char* id, const char* name, float lo, float hi, float def, float skew = 1.f)
    {
        p.push_back (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { id, 1 }, name,
            juce::NormalisableRange<float> (lo, hi, 0.f, skew), def));
    };
    auto o = [&p] (const char* id, const char* name, int def)
    {
        p.push_back (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID { id, 1 }, name,
            juce::StringArray { "1", "2", "3", "4", "5" }, def));
    };

    f ("sat_drive",     "Saturation Drive",  0.f, 1.f, 0.30f);
    f ("sat_mix",       "Saturation Mix",    0.f, 1.f, 0.40f);
    f ("dist_drive",    "Distortion Drive",  0.f, 1.f, 0.40f);
    f ("dist_tone",     "Distortion Tone",   0.f, 1.f, 0.60f);
    f ("dist_mix",      "Distortion Mix",    0.f, 1.f, 0.35f);
    f ("grain_size",    "Grain Size (ms)",   20.f, 400.f, 80.f, 0.5f);
    f ("grain_density", "Grain Density",     0.f, 1.f, 0.30f);
    f ("grain_glitch",  "Glitch Amount",     0.f, 1.f, 0.20f);
    f ("grain_mix",     "Grain/Glitch Mix",  0.f, 1.f, 0.00f);
    f ("delay_time",    "Delay Time (ms)",   20.f, 1000.f, 320.f, 0.5f);
    f ("delay_fb",      "Delay Feedback",    0.f, 0.95f, 0.40f);
    f ("delay_mix",     "Delay Mix",         0.f, 1.f, 0.25f);
    f ("rev_size",      "Reverb Size",       0.f, 1.f, 0.60f);
    f ("rev_damp",      "Reverb Damping",    0.f, 1.f, 0.50f);
    f ("rev_mix",       "Reverb Mix",        0.f, 1.f, 0.25f);
    f ("out_gain",      "Output (dB)",       -24.f, 12.f, 0.f);

    o ("ord_sat",   "Saturation Order", 0);
    o ("ord_dist",  "Distortion Order", 1);
    o ("ord_grain", "Grain Order",      2);
    o ("ord_delay", "Delay Order",      3);
    o ("ord_rev",   "Reverb Order",     4);

    return { p.begin(), p.end() };
}

BruteLineProcessor::BruteLineProcessor()
    : AudioProcessor (BusesProperties()
          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "BRUTELINE", createLayout())
{
}

bool BruteLineProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainInputChannelSet()  == juce::AudioChannelSet::stereo()
        && l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void BruteLineProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;

    gSize = (int) (sr * 2.5);
    for (auto& b : gBuf) b.assign ((size_t) gSize, 0.f);
    gW = 0;
    for (auto& g : grains) g.on = false;
    stutLeft = 0;

    dSize = (int) (sr * 2.0) + 4;
    for (auto& b : dBuf) b.assign ((size_t) dSize, 0.f);
    dW = 0;
    dLP[0] = dLP[1] = 0.f;
    dTime.reset (sr, 0.08);
    dTime.setCurrentAndTargetValue (320.f);

    distLP[0] = distLP[1] = 0.f;

    reverb.setSampleRate (sr);
    reverb.reset();
}

//==============================================================================
void BruteLineProcessor::fxSat (juce::AudioBuffer<float>& b, float drive, float mix)
{
    if (mix <= 0.001f) return;
    const float gain = 1.f + drive * 14.f;
    const float bias = 0.12f * drive;
    const float biasT = std::tanh (bias);
    const float makeup = 1.f / std::sqrt (gain);

    for (int c = 0; c < 2; ++c)
    {
        auto* d = b.getWritePointer (c);
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const float x = d[i];
            const float w = (std::tanh (x * gain + bias) - biasT) * makeup;
            d[i] = x + (w - x) * mix;
        }
    }
}

void BruteLineProcessor::fxDist (juce::AudioBuffer<float>& b, float drive, float tone, float mix)
{
    if (mix <= 0.001f) return;
    const float gain = std::pow (10.f, drive * 2.f);              // 0 .. 40 dB
    const float fc   = 400.f * std::pow (30.f, tone);             // 400 Hz .. 12 kHz
    const float a    = 1.f - std::exp (-juce::MathConstants<float>::twoPi * fc / (float) sr);

    for (int c = 0; c < 2; ++c)
    {
        auto* d = b.getWritePointer (c);
        float lp = distLP[c];
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const float x = d[i];
            float y = juce::jlimit (-1.f, 1.f, x * gain);
            y = 1.5f * y - 0.5f * y * y * y;                      // hard clip with a sharp knee
            lp += a * (y - lp);
            d[i] = x + (lp * 0.6f - x) * mix;
        }
        distLP[c] = lp;
    }
}

void BruteLineProcessor::fxGrain (juce::AudioBuffer<float>& b, float sizeMs, float density,
                                  float glitch, float mix)
{
    if (mix <= 0.001f) return;

    const int n = b.getNumSamples();
    float* d[2] = { b.getWritePointer (0), b.getWritePointer (1) };
    const int len = juce::jmax (64, (int) (sizeMs * 0.001 * sr));
    const float pGrain  = density > 0.001f ? (2.f + density * 58.f) / (float) sr : 0.f;
    const float pGlitch = glitch * 8.f / (float) sr;
    const float twoPi = juce::MathConstants<float>::twoPi;

    for (int i = 0; i < n; ++i)
    {
        for (int c = 0; c < 2; ++c) gBuf[(size_t) c][(size_t) gW] = d[c][i];

        // spawn a grain
        if (pGrain > 0.f && rng.nextFloat() < pGrain)
        {
            for (auto& g : grains)
            {
                if (g.on) continue;
                static const float rates[4] = { -1.f, 0.5f, 2.f, 1.5f };
                g.on = true;
                g.len = len;
                g.age = 0;
                g.inc = (rng.nextFloat() < glitch * 0.5f) ? rates[rng.nextInt (4)] : 1.f;
                float p = (float) (gW - (len * 2 + rng.nextInt (len + 1)));
                while (p < 0.f) p += (float) gSize;
                g.pos = p;
                break;
            }
        }

        // start a stutter / freeze loop
        if (stutLeft <= 0 && rng.nextFloat() < pGlitch)
        {
            stutLen = juce::jmax (32, (int) (sr * (0.02 + 0.12 * rng.nextFloat())));
            stutStart = (gW - stutLen + gSize) % gSize;
            stutLeft = stutLen * (2 + rng.nextInt (6));
            stutPos = 0;
        }

        float wet[2] = { 0.f, 0.f };
        for (auto& g : grains)
        {
            if (! g.on) continue;
            const float w = 0.5f * (1.f - std::cos (twoPi * (float) g.age / (float) g.len));
            const int i0 = (int) g.pos;
            const float fr = g.pos - (float) i0;
            const int i1 = (i0 + 1) % gSize;
            for (int c = 0; c < 2; ++c)
            {
                const auto& buf = gBuf[(size_t) c];
                wet[c] += w * (buf[(size_t) i0] * (1.f - fr) + buf[(size_t) i1] * fr);
            }
            g.pos += g.inc;
            if (g.pos < 0.f) g.pos += (float) gSize;
            if (g.pos >= (float) gSize) g.pos -= (float) gSize;
            if (++g.age >= g.len) g.on = false;
        }

        for (int c = 0; c < 2; ++c)
        {
            float s = d[c][i];
            if (stutLeft > 0)
            {
                const float loop = gBuf[(size_t) c][(size_t) ((stutStart + stutPos) % gSize)];
                s += (loop - s) * mix;
            }
            d[c][i] = s + wet[c] * mix * 0.6f;
        }

        if (stutLeft > 0) { --stutLeft; stutPos = (stutPos + 1) % stutLen; }
        gW = (gW + 1) % gSize;
    }
}

void BruteLineProcessor::fxDelay (juce::AudioBuffer<float>& b, float timeMs, float fb, float mix)
{
    if (mix <= 0.001f) return;
    dTime.setTargetValue (timeMs);

    float* d[2] = { b.getWritePointer (0), b.getWritePointer (1) };
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const float t = dTime.getNextValue() * 0.001f * (float) sr;
        float rp = (float) dW - t;
        while (rp < 0.f) rp += (float) dSize;
        const int i0 = (int) rp;
        const float fr = rp - (float) i0;
        const int i1 = (i0 + 1) % dSize;

        float out[2];
        for (int c = 0; c < 2; ++c)
            out[c] = dBuf[(size_t) c][(size_t) i0] * (1.f - fr) + dBuf[(size_t) c][(size_t) i1] * fr;

        for (int c = 0; c < 2; ++c)
        {
            const float in = d[c][i];
            dLP[c] += 0.4f * (out[1 - c] * fb - dLP[c]);          // ping-pong, darkened feedback
            dBuf[(size_t) c][(size_t) dW] = in + std::tanh (dLP[c]);
            d[c][i] = in + out[c] * mix;
        }
        dW = (dW + 1) % dSize;
    }
}

void BruteLineProcessor::fxRev (juce::AudioBuffer<float>& b, float size, float damp, float mix)
{
    if (mix <= 0.001f) return;
    juce::Reverb::Parameters p;
    p.roomSize   = size;
    p.damping    = damp;
    p.wetLevel   = mix * 0.33f;
    p.dryLevel   = 0.5f * (1.f - 0.5f * mix);
    p.width      = 1.f;
    p.freezeMode = 0.f;
    reverb.setParameters (p);
    reverb.processStereo (b.getWritePointer (0), b.getWritePointer (1), b.getNumSamples());
}

//==============================================================================
void BruteLineProcessor::processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    if (b.getNumChannels() < 2) return;

    auto g = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };

    const int ord[5] = { (int) g ("ord_sat"), (int) g ("ord_dist"), (int) g ("ord_grain"),
                         (int) g ("ord_delay"), (int) g ("ord_rev") };
    int idx[5] = { 0, 1, 2, 3, 4 };
    std::stable_sort (idx, idx + 5, [&ord] (int a, int c) { return ord[a] < ord[c]; });

    for (int k = 0; k < 5; ++k)
    {
        switch (idx[k])
        {
            case 0: fxSat   (b, g ("sat_drive"), g ("sat_mix")); break;
            case 1: fxDist  (b, g ("dist_drive"), g ("dist_tone"), g ("dist_mix")); break;
            case 2: fxGrain (b, g ("grain_size"), g ("grain_density"), g ("grain_glitch"), g ("grain_mix")); break;
            case 3: fxDelay (b, g ("delay_time"), g ("delay_fb"), g ("delay_mix")); break;
            case 4: fxRev   (b, g ("rev_size"), g ("rev_damp"), g ("rev_mix")); break;
        }
    }

    b.applyGain (juce::Decibels::decibelsToGain (g ("out_gain")));
}

//==============================================================================
juce::AudioProcessorEditor* BruteLineProcessor::createEditor() { return new BruteLineEditor (*this); }

void BruteLineProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void BruteLineProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new BruteLineProcessor(); }
