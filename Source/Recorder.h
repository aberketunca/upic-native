#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>

namespace upic
{
// Records the master output to a file without blocking the audio thread: the audio
// callback pushes into a FIFO and a background thread encodes and writes.
class Recorder
{
public:
    enum class Format { Wav, Mp3 };

    Recorder();
    ~Recorder();

    static bool mp3Supported(double sampleRate);

    // Message thread. Returns the file being written, or an empty file on failure.
    juce::File start(double sampleRate, Format format, juce::String& error);
    juce::File stop();

    // Audio thread.
    void write(const juce::AudioBuffer<float>& buffer) noexcept;

    bool isRecording() const { return active.load() != nullptr; }
    double seconds() const { return rate > 0.0 ? (double) samples.load() / rate : 0.0; }
    juce::File lastFile() const { return last; }

private:
    juce::TimeSliceThread thread { "upic writer" };
    std::unique_ptr<juce::AudioFormatWriter::ThreadedWriter> owned;
    std::atomic<juce::AudioFormatWriter::ThreadedWriter*> active { nullptr };
    std::atomic<bool> busy { false };
    std::atomic<juce::int64> samples { 0 };
    double rate = 0.0;
    juce::File last;
};
}
