#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Model/ScoreDocument.h"
#include "DSP/VoiceManager.h"
#include "DSP/SketchEngine.h"
#include "DSP/GlitchFX.h"
#include "DSP/MasterFX.h"
#include "DSP/SpectralFilter.h"
#include "Recorder.h"
#include "DSP/Wavetable.h"

namespace upic
{
// Single-producer (UI) / single-consumer (audio) command queue. Fixed storage,
// no allocation on either side.
struct Command
{
    enum class Type : uint8_t { Play, Stop, Seek } type = Type::Stop;
    float value = 0.0f;
};

class CommandQueue
{
public:
    bool push(Command c)
    {
        const auto w = fifo.write(1);
        if (w.blockSize1 == 0) return false;
        slots[(size_t) w.startIndex1] = c;
        return true;
    }

    template <typename F> void drain(F&& f)
    {
        const auto r = fifo.read(fifo.getNumReady());
        for (int i = 0; i < r.blockSize1; ++i) f(slots[(size_t) (r.startIndex1 + i)]);
        for (int i = 0; i < r.blockSize2; ++i) f(slots[(size_t) (r.startIndex2 + i)]);
    }

private:
    static constexpr int capacity = 64;
    juce::AbstractFifo fifo { capacity };
    std::array<Command, capacity> slots {};
};
}

class UpicProcessor : public juce::AudioProcessor
{
public:
    UpicProcessor();
    ~UpicProcessor() override;

    // Message thread: send the current score to the audio thread.
    void publishScore();

    // Message thread: replace the drawn wavetable (wtSize samples).
    void setWavetable(const float* raw);
    const std::array<float, upic::wtSize>& wavetableRaw() const { return tableRaw; }

    void prepareToPlay(double sampleRate, int blockSize) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "UPIC Native"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    upic::ScoreDocument score;      // owned by the message thread
    upic::CommandQueue commands;    // UI -> audio

    float durationSecondsForUI() const { return (float) scoreSeconds(); }
    float barsForUI() const { return barsParam->load(); }
    double scoreSeconds() const;     // length of one page
    float bpmForUI() const { return bpmParam->load(); }

    std::atomic<float> playheadNorm { 0.0f };   // 0..1 over the whole song
    std::atomic<int>   playPage { 0 };          // page the playhead is in
    std::atomic<float> playLocal { 0.0f };      // 0..1 within that page
    std::atomic<int>   pageCount { upic::defaultPages };
    std::atomic<bool>  playing { false };
    std::atomic<int>   activePage { 0 };
    std::atomic<int>   scoreRevision { 0 };   // bumped when the score is replaced by loading state
    upic::Recorder     recorder;
    double currentSampleRate() const { return sampleRate; }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // Snapshot hand-off. UI stores into pendingSnap; audio swaps it in and
    // returns the old one through retired for the UI to delete.
    std::atomic<upic::ScoreSnapshot*> pendingSnap { nullptr };
    std::array<std::atomic<upic::ScoreSnapshot*>, 8> retired {};
    upic::ScoreSnapshot* currentSnap = nullptr;
    void collectRetired();
    upic::VoiceManager voices;
    upic::SketchEngine sketch;
    upic::GlitchFX glitch;
    upic::SpectralFilter specFilter;
    int cachedFft = -1, cachedWin = -1, cachedOverlap = -1;
    upic::Chorus chorus;
    upic::FDNReverb reverb;

    // Wavetable hand-off: UI writes shared mips under a version counter (odd = writing),
    // audio copies into localMips when it sees a new even version.
    std::array<float, upic::wtSize> tableRaw {};
    std::array<std::atomic<float>, upic::wtLevels * upic::wtSize> sharedMips;
    std::atomic<uint32_t> tableVersion { 0 };
    std::array<float, upic::wtLevels * upic::wtSize> localMips {};
    uint32_t localVersion = 0;
    bool haveTable = false;
    std::atomic<float>* harmParam = nullptr;
    std::atomic<float>* rollParam = nullptr;
    std::atomic<float>* phaseParam = nullptr;
    std::atomic<float>* fftParam = nullptr;
    std::atomic<float>* windowParam = nullptr;
    std::atomic<float>* overlapParam = nullptr;
    std::atomic<float>* fxModeParam = nullptr;
    std::atomic<float>* fxAmountParam = nullptr;
    std::atomic<float>* fxMixParam = nullptr;
    std::atomic<float>* fxCutoffParam = nullptr;
    std::atomic<float>* fxQParam = nullptr;
    std::atomic<float>* chorusParam = nullptr;
    std::atomic<float>* reverbParam = nullptr;
    std::atomic<float>* driftParam = nullptr;
    std::atomic<float>* chopParam = nullptr;
    upic::ScoreSnapshot* pendingLeak = nullptr;

    std::atomic<float>* attackParam = nullptr;
    std::atomic<float>* decayParam = nullptr;
    std::atomic<float>* sustainParam = nullptr;
    std::atomic<float>* releaseParam = nullptr;
    std::atomic<float>* waveParam = nullptr;
    std::atomic<float>* allPagesParam = nullptr;
    std::atomic<float>* outGainParam = nullptr;

    double sampleRate = 44100.0;
    double positionSeconds = 0.0;
    bool isPlaying = false;

    std::atomic<float>* barsParam = nullptr;
    double lastDuration = 0.0;
    std::atomic<float>* loopParam = nullptr;
    std::atomic<float>* hostSyncParam = nullptr;
    std::atomic<float>* bpmParam = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(UpicProcessor)
};
