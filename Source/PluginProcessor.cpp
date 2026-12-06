#include "PluginProcessor.h"
#include "PluginEditor.h"

juce::AudioProcessorValueTreeState::ParameterLayout UpicProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    l.add(std::make_unique<AudioParameterFloat>(ParameterID { "bars", 1 }, "Bars",
                                                NormalisableRange<float>(1.0f, 64.0f, 1.0f), 8.0f));
    l.add(std::make_unique<AudioParameterFloat>(ParameterID { "bpm", 1 }, "BPM",
                                                NormalisableRange<float>(20.0f, 300.0f, 1.0f), 120.0f));
    l.add(std::make_unique<AudioParameterBool>(ParameterID { "loop", 1 }, "Loop", false));
    l.add(std::make_unique<AudioParameterBool>(ParameterID { "hostSync", 1 }, "Host Sync", false));
    l.add(std::make_unique<AudioParameterBool>(ParameterID { "allPages", 1 }, "All Pages", true));
    l.add(std::make_unique<AudioParameterFloat>(ParameterID { "outGain", 1 }, "Output Gain",
                                                NormalisableRange<float>(-36.0f, 12.0f, 0.1f), 0.0f));
    l.add(std::make_unique<AudioParameterChoice>(ParameterID { "wave", 1 }, "Waveform",
                                                 StringArray { "SINE", "TRI", "SAW", "SQUARE", "PULSE 25", "PULSE 12", "ORGAN", "FOLD" }, 0));
    auto time = [](float lo, float hi, float) { return NormalisableRange<float>(lo, hi, 0.001f, 0.35f); };
    l.add(std::make_unique<AudioParameterFloat>(ParameterID { "attack", 1 },  "Attack",  time(0.002f, 4.0f, 0), 0.01f));
    l.add(std::make_unique<AudioParameterFloat>(ParameterID { "decay", 1 },   "Decay",   time(0.002f, 4.0f, 0), 0.2f));
    l.add(std::make_unique<AudioParameterFloat>(ParameterID { "sustain", 1 }, "Sustain", NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.8f));
    l.add(std::make_unique<AudioParameterFloat>(ParameterID { "release", 1 }, "Release", time(0.005f, 6.0f, 0), 0.15f));
    return l;
}

UpicProcessor::UpicProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "UPIC", createLayout())
{
    barsParam = apvts.getRawParameterValue("bars");
    loopParam     = apvts.getRawParameterValue("loop");
    hostSyncParam = apvts.getRawParameterValue("hostSync");
    bpmParam      = apvts.getRawParameterValue("bpm");
    waveParam     = apvts.getRawParameterValue("wave");
    allPagesParam = apvts.getRawParameterValue("allPages");
    outGainParam  = apvts.getRawParameterValue("outGain");
    attackParam   = apvts.getRawParameterValue("attack");
    decayParam    = apvts.getRawParameterValue("decay");
    sustainParam  = apvts.getRawParameterValue("sustain");
    releaseParam  = apvts.getRawParameterValue("release");
    for (auto& r : retired) r.store(nullptr);
}

UpicProcessor::~UpicProcessor()
{
    delete pendingSnap.exchange(nullptr);
    delete currentSnap;
    delete pendingLeak;
    collectRetired();
}

void UpicProcessor::collectRetired()
{
    for (auto& r : retired)
        delete r.exchange(nullptr);
}

void UpicProcessor::publishScore()
{
    collectRetired();
    delete pendingSnap.exchange(score.makeSnapshot());
}

double UpicProcessor::scoreSeconds() const
{
    return (double) barsParam->load() * 4.0 * 60.0 / (double) std::max(1.0f, bpmParam->load());
}

void UpicProcessor::prepareToPlay(double sr, int)
{
    sampleRate = sr;
    voices.prepare(sr);
    voices.setSnapshot(currentSnap);
}

bool UpicProcessor::isBusesLayoutSupported(const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void UpicProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();

    commands.drain([this](const upic::Command& c)
    {
        switch (c.type)
        {
            case upic::Command::Type::Play: isPlaying = true; break;
            case upic::Command::Type::Stop: isPlaying = false; positionSeconds = 0.0; break;
            case upic::Command::Type::Seek: positionSeconds = (double) c.value * scoreSeconds(); break;
        }
    });

    if (auto* fresh = pendingSnap.exchange(nullptr))
    {
        auto* old = currentSnap;
        currentSnap = fresh;
        voices.setSnapshot(currentSnap);
        if (old != nullptr)
        {
            bool stored = false;
            for (auto& r : retired)
            {
                upic::ScoreSnapshot* expected = nullptr;
                if (r.compare_exchange_strong(expected, old)) { stored = true; break; }
            }
            if (! stored) pendingLeak = old;   // never delete on the audio thread
        }
    }

    const double duration = scoreSeconds();
    if (lastDuration > 0.0 && std::abs(duration - lastDuration) > 1.0e-9)
        positionSeconds *= duration / lastDuration;   // a tempo change keeps the playhead at the same place in the score
    lastDuration = duration;
    const int n = buffer.getNumSamples();
    const double blockSeconds = (double) n / sampleRate;
    const bool hostSync = hostSyncParam->load() > 0.5f;
    const bool loop = loopParam->load() > 0.5f;

    if (hostSync)
    {
        isPlaying = false;
        if (auto* ph = getPlayHead())
            if (auto pos = ph->getPosition())
            {
                isPlaying = pos->getIsPlaying();
                if (auto t = pos->getTimeInSeconds())
                    positionSeconds = loop ? std::fmod(*t, duration) : *t;
            }
    }

    if (buffer.getNumChannels() >= 2)
    {
        const upic::VoiceManager::Envelope env { attackParam->load(), decayParam->load(),
                                                 sustainParam->load(), releaseParam->load() };
        voices.render(isPlaying, positionSeconds, duration, (int) waveParam->load(), env,
                      allPagesParam->load() > 0.5f, activePage.load(std::memory_order_relaxed),
                      buffer.getWritePointer(0), buffer.getWritePointer(1), n);

        const float g = juce::Decibels::decibelsToGain(outGainParam->load());
        for (int ch = 0; ch < 2; ++ch)
        {
            auto* d = buffer.getWritePointer(ch);
            for (int i = 0; i < n; ++i)
                d[i] = std::tanh(d[i] * g);
        }
    }

    if (isPlaying && ! hostSync)
        positionSeconds += blockSeconds;

    if (! hostSync && positionSeconds >= duration)
    {
        if (loop)
            positionSeconds = std::fmod(positionSeconds, duration);
        else
        {
            positionSeconds = 0.0;
            isPlaying = false;
        }
    }

    playheadNorm.store((float) (positionSeconds / duration), std::memory_order_relaxed);
    playing.store(isPlaying, std::memory_order_relaxed);
}

juce::AudioProcessorEditor* UpicProcessor::createEditor() { return new UpicEditor(*this); }

void UpicProcessor::getStateInformation(juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary(*xml, dest);
}

void UpicProcessor::setStateInformation(const void* data, int size)
{
    if (auto xml = getXmlFromBinary(data, size))
        if (xml->hasTagName(apvts.state.getType()))
            apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new UpicProcessor(); }
