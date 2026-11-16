#include "PluginProcessor.h"

ExpressMIDIProcessor::ExpressMIDIProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout ExpressMIDIProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;

    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "mode", 1 }, "Mode",
                                                         StringArray { "Standard MIDI", "MPE" }, 0));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "style", 1 }, "Style",
                                                         StringArray { "Natural", "Mellow", "Expressive", "Aggressive" }, 0));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "intensity", 1 }, "Intensity",
                                                        NormalisableRange<float> (0.f, 1.5f, 0.01f), 1.f));
    p.push_back (std::make_unique<AudioParameterInt> (ParameterID { "bendRange", 1 }, "Bend Range (semitones)", 1, 48, 2));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "humanize", 1 }, "Humanize",
                                                        NormalisableRange<float> (0.f, 1.f, 0.01f), 0.3f));
    return { p.begin(), p.end() };
}

void ExpressMIDIProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate);
    inEvents.reserve (256);
    outEvents.reserve (4096);
}

bool ExpressMIDIProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainInputChannelSet().isDisabled()
        && ! layouts.getMainOutputChannelSet().isDisabled();
}

void ExpressMIDIProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear(); // plugin purement MIDI : pas d'audio

    expr::Params p;
    p.mode      = (int) *apvts.getRawParameterValue ("mode") == 1 ? expr::Mode::MPE : expr::Mode::Standard;
    p.style     = (expr::Style) juce::jlimit (0, 3, (int) *apvts.getRawParameterValue ("style"));
    p.intensity = *apvts.getRawParameterValue ("intensity");
    p.bendRange = (int) *apvts.getRawParameterValue ("bendRange");
    p.humanize  = *apvts.getRawParameterValue ("humanize");
    engine.setParams (p);

    inEvents.clear();
    juce::MidiBuffer result;

    for (const auto meta : midi)
    {
        const auto msg = meta.getMessage();
        if (msg.isNoteOn() || msg.isNoteOff())
        {
            const auto* d = msg.getRawData();
            inEvents.push_back ({ meta.samplePosition, d[0], d[1], (uint8_t) (msg.getRawDataSize() > 2 ? d[2] : 0) });
        }
        else
        {
            result.addEvent (msg, meta.samplePosition); // tout le reste passe tel quel
        }
    }

    engine.process (inEvents, buffer.getNumSamples(), outEvents);

    const int last = juce::jmax (0, buffer.getNumSamples() - 1);
    for (const auto& e : outEvents)
    {
        const int ch = (e.status & 0x0F) + 1;
        const int pos = juce::jlimit (0, last, e.offset);

        switch (e.status & 0xF0)
        {
            case 0x90: result.addEvent (juce::MidiMessage::noteOn (ch, e.d1, (juce::uint8) e.d2), pos); break;
            case 0x80: result.addEvent (juce::MidiMessage::noteOff (ch, e.d1, (juce::uint8) e.d2), pos); break;
            case 0xB0: result.addEvent (juce::MidiMessage::controllerEvent (ch, e.d1, e.d2), pos); break;
            case 0xD0: result.addEvent (juce::MidiMessage::channelPressureChange (ch, e.d1), pos); break;
            case 0xE0: result.addEvent (juce::MidiMessage::pitchWheel (ch, e.d1 | (e.d2 << 7)), pos); break;
            default: break;
        }
    }

    midi.swapWith (result);
}

juce::AudioProcessorEditor* ExpressMIDIProcessor::createEditor()
{
    return new juce::GenericAudioProcessorEditor (*this);
}

void ExpressMIDIProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void ExpressMIDIProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ExpressMIDIProcessor();
}
