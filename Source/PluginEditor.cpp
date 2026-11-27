#include "PluginEditor.h"

using juce::Colour;

static const Colour kYellow  { 0xffFEDD00 };   // Pantone Yellow C
static const Colour kSteel   { 0xff5f8fd8 };
static const Colour kPanelBg { 0xff0f2147 };

//==============================================================================
BruteLook::BruteLook()
{
    setColour (juce::Label::textColourId, juce::Colours::white);
    setColour (juce::Slider::textBoxTextColourId, juce::Colours::white);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::ComboBox::backgroundColourId, Colour (0xff081329));
    setColour (juce::ComboBox::textColourId, juce::Colours::white);
    setColour (juce::ComboBox::outlineColourId, kSteel);
    setColour (juce::ComboBox::arrowColourId, kYellow);
    setColour (juce::PopupMenu::backgroundColourId, Colour (0xff081329));
    setColour (juce::PopupMenu::textColourId, juce::Colours::white);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, Colour (0xff2b4c86));
    setColour (juce::PopupMenu::highlightedTextColourId, kYellow);
}

void BruteLook::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                  float start, float end, juce::Slider&)
{
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6.f);
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const float angle = start + pos * (end - start);

    // track + value arc
    juce::Path track, value;
    track.addCentredArc (c.x, c.y, r + 2.f, r + 2.f, 0.f, start, end, true);
    value.addCentredArc (c.x, c.y, r + 2.f, r + 2.f, 0.f, start, angle, true);
    g.setColour (Colour (0xff060e1f));
    g.strokePath (track, juce::PathStrokeType (3.5f));
    g.setColour (kYellow);
    g.strokePath (value, juce::PathStrokeType (3.5f));

    // brushed steel body with a bruise
    g.setGradientFill (juce::ColourGradient (Colour (0xff5578b0), c.x - r * 0.4f, c.y - r * 0.6f,
                                             Colour (0xff0b1630), c.x + r * 0.6f, c.y + r * 0.8f, true));
    g.fillEllipse (c.x - r, c.y - r, r * 2.f, r * 2.f);
    g.setColour (Colour (0xff3b2a6b).withAlpha (0.35f));
    g.fillEllipse (c.x - r * 0.1f, c.y - r * 0.2f, r * 0.9f, r * 0.8f);
    g.setColour (Colour (0xff9dbcf0).withAlpha (0.55f));
    g.drawEllipse (c.x - r, c.y - r, r * 2.f, r * 2.f, 1.4f);

    // pointer
    juce::Path p;
    p.addTriangle (-2.5f, -r * 0.4f, 2.5f, -r * 0.4f, 0.f, -r * 0.95f);
    g.setColour (juce::Colours::white);
    g.fillPath (p, juce::AffineTransform::rotation (angle).translated (c.x, c.y));
}

//==============================================================================
BruteLineEditor::BruteLineEditor (BruteLineProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&look);

    struct Def { const char* title; const char* ord; std::vector<std::pair<const char*, const char*>> k; };
    const std::vector<Def> defs = {
        { "SATURATION",    "ord_sat",   { { "sat_drive", "DRIVE" }, { "sat_mix", "MIX" } } },
        { "DISTORTION",    "ord_dist",  { { "dist_drive", "DRIVE" }, { "dist_tone", "TONE" }, { "dist_mix", "MIX" } } },
        { "GRAIN / GLITCH","ord_grain", { { "grain_size", "SIZE" }, { "grain_density", "DENSITY" },
                                          { "grain_glitch", "GLITCH" }, { "grain_mix", "MIX" } } },
        { "DELAY",         "ord_delay", { { "delay_time", "TIME" }, { "delay_fb", "FEEDBACK" }, { "delay_mix", "MIX" } } },
        { "REVERB",        "ord_rev",   { { "rev_size", "SIZE" }, { "rev_damp", "DAMP" }, { "rev_mix", "MIX" } } }
    };

    for (auto& d : defs)
    {
        auto pn = std::make_unique<Panel>();
        pn->title = d.title;

        pn->orderLabel.setText ("ORDER", juce::dontSendNotification);
        pn->orderLabel.setJustificationType (juce::Justification::centredRight);
        addAndMakeVisible (pn->orderLabel);

        pn->order.addItemList (juce::StringArray { "1", "2", "3", "4", "5" }, 1);
        addAndMakeVisible (pn->order);
        pn->oa = std::make_unique<ComboAtt> (proc.apvts, d.ord, pn->order);

        for (auto& kv : d.k)
        {
            auto k = std::make_unique<Knob>();
            setupKnob (*k, kv.first, kv.second);
            pn->knobs.push_back (std::move (k));
        }
        panels.push_back (std::move (pn));
    }

    setupKnob (outKnob, "out_gain", "OUTPUT");
    setSize (900, 450);
}

BruteLineEditor::~BruteLineEditor()
{
    setLookAndFeel (nullptr);
}

void BruteLineEditor::setupKnob (Knob& k, const char* id, const char* name)
{
    k.s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 66, 16);
    k.s.setRotaryParameters (juce::degreesToRadians (225.f), juce::degreesToRadians (495.f), true);
    k.l.setText (name, juce::dontSendNotification);
    k.l.setJustificationType (juce::Justification::centred);
    k.l.setFont (juce::Font (juce::FontOptions (13.f, juce::Font::bold)));
    addAndMakeVisible (k.s);
    addAndMakeVisible (k.l);
    k.a = std::make_unique<SliderAtt> (proc.apvts, id, k.s);
}

void BruteLineEditor::resized()
{
    for (size_t i = 0; i < panels.size(); ++i)
    {
        auto& p = *panels[i];
        const int x = 20 + (int) i * 172;
        p.orderLabel.setBounds (x + 10, 168, 62, 24);
        p.order.setBounds (x + 78, 168, 74, 24);

        const int n = (int) p.knobs.size();
        for (int j = 0; j < n; ++j)
        {
            const int row = j / 2;
            int colX = x + 2 + (j % 2) * 80;
            if (j == n - 1 && n % 2 == 1) colX = x + 42;   // centre a lone last knob
            const int y = 210 + row * 108;
            p.knobs[(size_t) j]->l.setBounds (colX, y, 80, 16);
            p.knobs[(size_t) j]->s.setBounds (colX, y + 16, 80, 88);
        }
    }
    outKnob.l.setBounds (800, 18, 80, 16);
    outKnob.s.setBounds (800, 34, 80, 90);
}

//==============================================================================
void BruteLineEditor::paintTitle (juce::Graphics& g)
{
    juce::Font f (juce::FontOptions ("Impact", 82.f, juce::Font::plain));
    f.setExtraKerningFactor (0.05f);

    juce::GlyphArrangement ga;
    ga.addLineOfText (f, "BRUTE LINE", 26.f, 94.f);

    juce::Path text, spikes;
    juce::Random rnd (666);

    for (int i = 0; i < ga.getNumGlyphs(); ++i)
    {
        auto glyph = ga.getGlyph (i);
        if (glyph.isWhitespace()) continue;

        juce::Path gp;
        glyph.createPath (gp);
        text.addPath (gp);
        auto gb = gp.getBounds();

        // spikes rising from the top edge
        for (int k = 0; k < 3; ++k)
        {
            const float sx = gb.getX() + gb.getWidth() * ((float) k + 0.5f) / 3.f;
            const float tipX = sx + (rnd.nextFloat() - 0.5f) * 8.f;
            const float tipY = gb.getY() - (8.f + rnd.nextFloat() * 18.f);
            spikes.addTriangle (sx - 4.f, gb.getY() + 3.f, sx + 4.f, gb.getY() + 3.f, tipX, tipY);
        }
        // blood-drip spikes hanging from the base
        for (int k = 0; k < 2; ++k)
        {
            const float sx = gb.getX() + gb.getWidth() * ((float) k + 0.5f) / 2.f;
            const float tipX = sx + (rnd.nextFloat() - 0.5f) * 4.f;
            const float tipY = gb.getBottom() + (6.f + rnd.nextFloat() * 20.f);
            spikes.addTriangle (sx - 3.5f, gb.getBottom() - 3.f, sx + 3.5f, gb.getBottom() - 3.f, tipX, tipY);
        }
    }

    // shadow
    g.setColour (juce::Colours::black.withAlpha (0.65f));
    auto sh = juce::AffineTransform::translation (4.f, 5.f);
    g.fillPath (text, sh);
    g.fillPath (spikes, sh);

    // dark sharp outline, then the yellow fill
    g.setColour (Colour (0xff5a4a00));
    g.strokePath (text, juce::PathStrokeType (5.f, juce::PathStrokeType::mitered));
    g.strokePath (spikes, juce::PathStrokeType (3.f, juce::PathStrokeType::mitered));
    g.setColour (kYellow);
    g.fillPath (text);
    g.fillPath (spikes);

    g.setColour (juce::Colours::white);
    g.setFont (juce::Font (juce::FontOptions (15.f, juce::Font::bold)));
    g.drawText ("HARSH FX CHAIN", 500, 62, 220, 20, juce::Justification::centredLeft);
}

void BruteLineEditor::paint (juce::Graphics& g)
{
    // bruised steel-blue background
    g.setGradientFill (juce::ColourGradient (Colour (0xff081329), 0.f, 0.f,
                                             Colour (0xff16305f), 0.f, (float) getHeight(), false));
    g.fillAll();

    juce::Random rnd (77);
    const Colour bruise[3] = { Colour (0xff3b2a6b), Colour (0xff1f4f8a), Colour (0xff04091a) };
    for (int i = 0; i < 16; ++i)
    {
        const float bx = rnd.nextFloat() * (float) getWidth();
        const float by = rnd.nextFloat() * (float) getHeight();
        const float br = 60.f + rnd.nextFloat() * 130.f;
        const auto col = bruise[rnd.nextInt (3)];
        g.setGradientFill (juce::ColourGradient (col.withAlpha (0.38f), bx, by, col.withAlpha (0.f), bx + br, by, true));
        g.fillEllipse (bx - br, by - br, br * 2.f, br * 2.f);
    }
    g.setColour (juce::Colours::white.withAlpha (0.035f));
    for (int i = 0; i < 90; ++i)
    {
        const float sx = rnd.nextFloat() * (float) getWidth();
        const float sy = rnd.nextFloat() * (float) getHeight();
        g.drawLine (sx, sy, sx + 20.f + rnd.nextFloat() * 90.f, sy + (rnd.nextFloat() - 0.5f) * 3.f, 1.f);
    }

    paintTitle (g);

    for (size_t i = 0; i < panels.size(); ++i)
    {
        juce::Rectangle<float> r (20.f + (float) i * 172.f, 130.f, 164.f, 306.f);
        g.setColour (kPanelBg.withAlpha (0.82f));
        g.fillRoundedRectangle (r, 6.f);
        g.setColour (kSteel.withAlpha (0.75f));
        g.drawRoundedRectangle (r, 6.f, 1.6f);

        g.setColour (juce::Colours::white);
        g.setFont (juce::Font (juce::FontOptions (15.f, juce::Font::bold)));
        g.drawText (panels[i]->title, r.getX(), r.getY() + 8.f, r.getWidth(), 24.f, juce::Justification::centred);

        g.setColour (Colour (0xff9dbcf0).withAlpha (0.6f));
        for (auto cx : { r.getX() + 8.f, r.getRight() - 8.f })
            for (auto cy : { r.getY() + 8.f, r.getBottom() - 8.f })
                g.fillEllipse (cx - 2.f, cy - 2.f, 4.f, 4.f);
    }
}
