#include "PluginEditor.h"

static const juce::Colour kOrange (0xffff9f1c);

//==============================================================================
KnobLookAndFeel::KnobLookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId,    juce::Colours::white);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
}

void KnobLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h,
                                        float pos, float startA, float endA, juce::Slider&)
{
    auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto c = bounds.getCentre();
    const float angle = startA + pos * (endA - startA);
    const float thick = 4.0f;

    // дорожка
    juce::Path track;
    track.addCentredArc (c.x, c.y, radius, radius, 0.0f, startA, endA, true);
    g.setColour (juce::Colour (0xff2e323a));
    g.strokePath (track, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // значение
    juce::Path value;
    value.addCentredArc (c.x, c.y, radius, radius, 0.0f, startA, angle, true);
    g.setColour (kOrange);
    g.strokePath (value, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // корпус ручки
    const float kr = radius - 9.0f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff535a66), c.x, c.y - kr,
                                             juce::Colour (0xff1e2127), c.x, c.y + kr, false));
    g.fillEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f);
    g.setColour (juce::Colour (0xff0d0f13));
    g.drawEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f, 1.5f);

    // указатель
    juce::Path pointer;
    pointer.addRoundedRectangle (-1.8f, -kr + 3.0f, 3.6f, kr * 0.45f, 1.8f);
    g.setColour (juce::Colours::white);
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (c.x, c.y));
}

//==============================================================================
PhoneDelayEditor::PhoneDelayEditor (PhoneDelayProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    addKnob (lowCut,   "lowcut",   "LOW CUT",   " Hz");
    addKnob (highCut,  "highcut",  "HIGH CUT",  " Hz");
    addKnob (grit,     "drive",    "GRIT",      "");
    addKnob (phoneMix, "phonemix", "PHONE MIX", "");
    addKnob (time,     "time",     "TIME",      " ms");
    addKnob (feedback, "feedback", "FEEDBACK",  "");
    addKnob (delayMix, "delaymix", "DELAY MIX", "");
    addKnob (output,   "output",   "OUTPUT",    " dB");

    setSize (760, 410);
    startTimerHz (20);   // обновление экрана телефона
}

PhoneDelayEditor::~PhoneDelayEditor()
{
    for (auto* k : { &lowCut, &highCut, &grit, &phoneMix, &time, &feedback, &delayMix, &output })
        k->slider.setLookAndFeel (nullptr);
}

void PhoneDelayEditor::addKnob (Knob& k, const juce::String& id, const juce::String& text, const juce::String& suffix)
{
    k.slider.setLookAndFeel (&knobLook);
    k.slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                                  juce::MathConstants<float>::pi * 2.75f, true);
    k.slider.setTextValueSuffix (suffix);
    k.slider.setNumDecimalPlacesToDisplay (suffix.isEmpty() ? 2 : (suffix == " dB" ? 1 : 0));
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 18);
    addAndMakeVisible (k.slider);

    k.label.setText (text, juce::dontSendNotification);
    k.label.setJustificationType (juce::Justification::centred);
    k.label.setFont (juce::Font (juce::FontOptions (12.0f, juce::Font::bold)));
    k.label.setColour (juce::Label::textColourId, juce::Colour (0xffb8bec9));
    addAndMakeVisible (k.label);

    k.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k.slider);
}

//==============================================================================
void PhoneDelayEditor::drawPhone (juce::Graphics& g, juce::Rectangle<float> r)
{
    // тень
    g.setColour (juce::Colour (0x66000000));
    g.fillRoundedRectangle (r.translated (0.0f, 6.0f), 30.0f);

    // корпус
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4b6fa8), r.getX(), r.getY(),
                                             juce::Colour (0xff1f3556), r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle (r, 30.0f);
    g.setColour (juce::Colour (0xff12213a));
    g.drawRoundedRectangle (r.reduced (0.5f), 30.0f, 2.0f);

    // динамик
    g.setColour (juce::Colour (0xff0d1626));
    g.fillRoundedRectangle (r.getCentreX() - 22.0f, r.getY() + 13.0f, 44.0f, 5.0f, 2.5f);

    // рамка экрана
    auto bezel = juce::Rectangle<float> (r.getX() + 16.0f, r.getY() + 30.0f, r.getWidth() - 32.0f, 104.0f);
    g.setColour (juce::Colour (0xff11151c));
    g.fillRoundedRectangle (bezel, 12.0f);

    // зелёный LCD
    auto lcd = bezel.reduced (8.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffb2d27a), lcd.getX(), lcd.getY(),
                                             juce::Colour (0xff8fb35a), lcd.getX(), lcd.getBottom(), false));
    g.fillRoundedRectangle (lcd, 6.0f);

    const auto ink = juce::Colour (0xff1c2a12);
    const auto mono = juce::Font::getDefaultMonospacedFontName();
    auto area = lcd.reduced (6.0f, 4.0f);

    // «антенна»-палочки сигнала в углу
    g.setColour (ink);
    for (int i = 0; i < 4; ++i)
    {
        const float bh = 3.0f + 2.5f * (float) i;
        g.fillRect (area.getRight() - 24.0f + (float) i * 6.0f, area.getY() + 11.0f - bh, 4.0f, bh);
    }

    g.setFont (juce::Font (juce::FontOptions (mono, 11.0f, juce::Font::bold)));
    g.drawText ("PHONE DELAY", area.removeFromTop (14.0f), juce::Justification::centredLeft);

    g.setFont (juce::Font (juce::FontOptions (mono, 28.0f, juce::Font::bold)));
    g.drawText (juce::String (juce::roundToInt (param ("time"))) + " ms",
                area.removeFromTop (38.0f), juce::Justification::centred);

    g.setFont (juce::Font (juce::FontOptions (mono, 11.0f, juce::Font::bold)));
    g.drawText ("FB " + juce::String (juce::roundToInt (param ("feedback") * 100.0f))
                + "%  MIX " + juce::String (juce::roundToInt (param ("delaymix") * 100.0f)) + "%",
                area, juce::Justification::centred);

    // кнопки вызова/сброса и навигация
    const float cy = r.getY() + 146.0f;
    g.setColour (juce::Colour (0xff2e7d32));
    g.fillRoundedRectangle (r.getX() + 22.0f, cy, 26.0f, 22.0f, 10.0f);
    g.setColour (juce::Colour (0xffc62828));
    g.fillRoundedRectangle (r.getRight() - 48.0f, cy, 26.0f, 22.0f, 10.0f);

    auto nav = juce::Rectangle<float> (r.getCentreX() - 26.0f, cy - 2.0f, 52.0f, 26.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff8aa4cc), nav.getX(), nav.getY(),
                                             juce::Colour (0xff2c4468), nav.getX(), nav.getBottom(), false));
    g.fillEllipse (nav);
    g.setColour (juce::Colour (0xff12213a));
    g.drawEllipse (nav, 1.5f);

    // клавиатура 3x4
    const char* keys[] = { "1", "2", "3", "4", "5", "6", "7", "8", "9", "*", "0", "#" };
    const float kw = (r.getWidth() - 44.0f) / 3.0f;
    for (int i = 0; i < 12; ++i)
    {
        const int col = i % 3, row = i / 3;
        juce::Rectangle<float> kb (r.getX() + 22.0f + (float) col * kw + 3.0f,
                                   r.getY() + 186.0f + (float) row * 34.0f, kw - 6.0f, 26.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffdfe3ea), kb.getX(), kb.getY(),
                                                 juce::Colour (0xff9aa3b2), kb.getX(), kb.getBottom(), false));
        g.fillRoundedRectangle (kb, 10.0f);
        g.setColour (juce::Colour (0xff12213a));
        g.drawRoundedRectangle (kb, 10.0f, 1.2f);
        g.setColour (juce::Colour (0xff1a2233));
        g.setFont (juce::Font (juce::FontOptions (14.0f, juce::Font::bold)));
        g.drawText (keys[i], kb, juce::Justification::centred);
    }
}

void PhoneDelayEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff23262e), 0.0f, 0.0f,
                                             juce::Colour (0xff14161a), 0.0f, (float) getHeight(), false));
    g.fillAll();

    // заголовок
    g.setColour (juce::Colours::white);
    g.setFont (juce::Font (juce::FontOptions (24.0f, juce::Font::bold)));
    g.drawText ("PHONE DELAY", 20, 10, 300, 34, juce::Justification::centredLeft);
    g.setColour (juce::Colour (0xff7d8594));
    g.setFont (juce::Font (juce::FontOptions (12.0f)));
    g.drawText ("lo-fi telephone + echo", 245, 10, 495, 34, juce::Justification::centredRight);

    // панели
    g.setColour (juce::Colour (0xff262a31));
    g.fillRoundedRectangle (245.0f, 55.0f, 495.0f, 160.0f, 12.0f);
    g.fillRoundedRectangle (245.0f, 225.0f, 495.0f, 160.0f, 12.0f);

    g.setColour (kOrange);
    g.setFont (juce::Font (juce::FontOptions (12.0f, juce::Font::bold)));
    g.drawText ("PHONE FILTER", 262, 62, 200, 16, juce::Justification::centredLeft);
    g.drawText ("DELAY & OUTPUT", 262, 232, 200, 16, juce::Justification::centredLeft);

    drawPhone (g, phoneArea.toFloat());
}

void PhoneDelayEditor::resized()
{
    auto place = [] (Knob& k, int col, int panelY)
    {
        const int x = 262 + col * 118;
        k.label.setBounds (x, panelY + 26, 110, 14);
        k.slider.setBounds (x, panelY + 40, 110, 116);
    };

    place (lowCut,   0, 55);
    place (highCut,  1, 55);
    place (grit,     2, 55);
    place (phoneMix, 3, 55);

    place (time,     0, 225);
    place (feedback, 1, 225);
    place (delayMix, 2, 225);
    place (output,   3, 225);
}
