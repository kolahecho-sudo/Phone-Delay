#include "PluginProcessor.h"
#include "PluginEditor.h"

PhoneDelayProcessor::PhoneDelayProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout PhoneDelayProcessor::createLayout()
{
    using P = juce::AudioParameterFloat;
    using R = juce::NormalisableRange<float>;
    juce::AudioProcessorValueTreeState::ParameterLayout l;

    // Телефон
    l.add (std::make_unique<P> ("lowcut",   "Low Cut",   R (100.0f, 1500.0f, 0.0f, 0.5f), 300.0f));
    l.add (std::make_unique<P> ("highcut",  "High Cut",  R (1500.0f, 8000.0f, 0.0f, 0.5f), 3400.0f));
    l.add (std::make_unique<P> ("drive",    "Grit",      R (0.0f, 1.0f), 0.25f));
    l.add (std::make_unique<P> ("phonemix", "Phone Mix", R (0.0f, 1.0f), 1.0f));

    // Delay
    l.add (std::make_unique<P> ("time",     "Delay Time", R (1.0f, 2000.0f, 0.0f, 0.4f), 350.0f));
    l.add (std::make_unique<P> ("feedback", "Feedback",   R (0.0f, 0.95f), 0.4f));
    l.add (std::make_unique<P> ("delaymix", "Delay Mix",  R (0.0f, 1.0f), 0.35f));

    // Выход
    l.add (std::make_unique<P> ("output",   "Output",    R (-24.0f, 12.0f), 0.0f));
    return l;
}

void PhoneDelayProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;

    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) samplesPerBlock, 2 };
    highPass.prepare (spec);
    lowPass.prepare (spec);
    highPass.reset();
    lowPass.reset();

    dryBuffer.setSize (2, samplesPerBlock);
    delayBuffer.setSize (2, (int) (sampleRate * 2.5));
    delayBuffer.clear();
    writePos = 0;

    smoothDelaySamples.reset (sampleRate, 0.05);
    smoothDelaySamples.setCurrentAndTargetValue ((float) (apvts.getRawParameterValue ("time")->load() * 0.001 * sampleRate));
}

bool PhoneDelayProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    auto out = layouts.getMainOutputChannelSet();
    return (out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono())
           && out == layouts.getMainInputChannelSet();
}

void PhoneDelayProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples  = buffer.getNumSamples();
    const int numChannels = juce::jmin (buffer.getNumChannels(), 2);

    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    const float lowCut   = get ("lowcut");
    const float highCut  = get ("highcut");
    const float drive    = get ("drive");
    const float phoneMix = get ("phonemix");
    const float timeMs   = get ("time");
    const float feedback = get ("feedback");
    const float delayMix = get ("delaymix");
    const float outGain  = juce::Decibels::decibelsToGain (get ("output"));

    // ---------- Эффект телефона: полосовой фильтр + лёгкая перегрузка ----------
    dryBuffer.makeCopyOf (buffer, true);

    *highPass.state = *Coeffs::makeHighPass (sr, lowCut, 0.9f);
    *lowPass.state  = *Coeffs::makeLowPass  (sr, highCut, 0.9f);

    juce::dsp::AudioBlock<float> block (buffer);
    juce::dsp::ProcessContextReplacing<float> ctx (block);
    highPass.process (ctx);
    lowPass.process (ctx);

    const float g = 1.0f + drive * 10.0f;
    const float makeup = 1.0f / (1.0f + drive * 1.5f);

    for (int c = 0; c < numChannels; ++c)
    {
        auto* wet = buffer.getWritePointer (c);
        auto* dry = dryBuffer.getReadPointer (c);
        for (int i = 0; i < numSamples; ++i)
        {
            float w = std::tanh (wet[i] * g) * makeup;
            wet[i] = dry[i] * (1.0f - phoneMix) + w * phoneMix;
        }
    }

    // ---------- Delay с обратной связью ----------
    const int size = delayBuffer.getNumSamples();
    smoothDelaySamples.setTargetValue (juce::jlimit (1.0f, (float) (size - 2), timeMs * 0.001f * (float) sr));

    for (int i = 0; i < numSamples; ++i)
    {
        const float d = smoothDelaySamples.getNextValue();
        float readPos = (float) writePos - d;
        if (readPos < 0.0f) readPos += (float) size;

        const int i0 = (int) readPos;
        const int i1 = (i0 + 1) % size;
        const float frac = readPos - (float) i0;

        for (int c = 0; c < numChannels; ++c)
        {
            auto* data = buffer.getWritePointer (c);
            auto* dl   = delayBuffer.getWritePointer (c);

            const float delayed = dl[i0] * (1.0f - frac) + dl[i1] * frac;
            const float in = data[i];

            dl[writePos] = in + delayed * feedback;
            data[i] = (in + delayed * delayMix) * outGain;
        }

        if (++writePos >= size) writePos = 0;
    }
}

juce::AudioProcessorEditor* PhoneDelayProcessor::createEditor()
{
    return new PhoneDelayEditor (*this);
}

void PhoneDelayProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void PhoneDelayProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PhoneDelayProcessor();
}
