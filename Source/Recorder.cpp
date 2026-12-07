#include "Recorder.h"

#if UPIC_HAVE_MP3
extern "C" {
#include "../third_party/shine/shine.h"
}
#endif

namespace upic
{
#if UPIC_HAVE_MP3
// Writes 192 kbps MP3 using the bundled shine encoder.
class Mp3Writer : public juce::AudioFormatWriter
{
public:
    Mp3Writer(juce::OutputStream* out, double rateHz)
        : AudioFormatWriter(out, "MP3", rateHz, 2, 16)
    {
        shine_config_t cfg;
        cfg.wave.channels = 2;
        cfg.wave.samplerate = (int) rateHz;
        shine_set_config_mpeg_defaults(&cfg.mpeg);
        cfg.mpeg.mode = SHINE_JOINT_STEREO;
        cfg.mpeg.bitrate = 192;
        encoder = shine_initialise(&cfg);
        perPass = encoder != nullptr ? shine_samples_per_pass(encoder) : 1152;
        pcm.assign((size_t) perPass * 2, 0);
    }

    ~Mp3Writer() override
    {
        if (encoder == nullptr) return;
        if (filled > 0)
        {
            std::fill(pcm.begin() + (long) filled * 2, pcm.end(), (int16_t) 0);
            encodePass();
        }
        int n = 0;
        if (auto* d = shine_flush(encoder, &n); d != nullptr && n > 0)
            output->write(d, (size_t) n);
        output->flush();
        shine_close(encoder);
    }

    bool ok() const { return encoder != nullptr; }

    bool write(const int** samplesToWrite, int numSamples) override
    {
        if (encoder == nullptr) return false;
        for (int i = 0; i < numSamples; ++i)
        {
            pcm[(size_t) filled * 2]     = (int16_t) (samplesToWrite[0][i] >> 16);
            pcm[(size_t) filled * 2 + 1] = (int16_t) (samplesToWrite[1][i] >> 16);
            if (++filled == perPass) { encodePass(); filled = 0; }
        }
        return true;
    }

private:
    void encodePass()
    {
        int n = 0;
        if (auto* d = shine_encode_buffer_interleaved(encoder, pcm.data(), &n); d != nullptr && n > 0)
            output->write(d, (size_t) n);
    }

    shine_t encoder = nullptr;
    int perPass = 1152, filled = 0;
    std::vector<int16_t> pcm;
};
#endif

Recorder::Recorder() { thread.startThread(); }

Recorder::~Recorder()
{
    stop();
    thread.stopThread(2000);
}

bool Recorder::mp3Supported(double sr)
{
#if UPIC_HAVE_MP3
    const int r = juce::roundToInt(sr);
    return r == 32000 || r == 44100 || r == 48000;
#else
    juce::ignoreUnused(sr);
    return false;
#endif
}

juce::File Recorder::start(double sampleRate, Format format, juce::String& error)
{
    stop();

    if (format == Format::Mp3 && ! mp3Supported(sampleRate))
    {
        error = "mp3 needs a 32, 44.1 or 48 khz output. saved as wav instead.";
        format = Format::Wav;
    }

    auto dir = juce::File::getSpecialLocation(juce::File::userMusicDirectory).getChildFile("UPIC Recordings");
    if (! dir.createDirectory().wasOk())
    {
        error = "could not create the recordings folder";
        return {};
    }

    const auto stamp = juce::Time::getCurrentTime().formatted("%Y%m%d-%H%M%S");
    const auto file = dir.getNonexistentChildFile("upic-" + stamp, format == Format::Mp3 ? ".mp3" : ".wav", false);

    auto stream = file.createOutputStream();
    if (stream == nullptr)
    {
        error = "could not open " + file.getFileName();
        return {};
    }

    std::unique_ptr<juce::AudioFormatWriter> writer;
    if (format == Format::Wav)
    {
        juce::WavAudioFormat wav;
        writer.reset(wav.createWriterFor(stream.get(), sampleRate, 2, 24, {}, 0));
        if (writer != nullptr) stream.release();
    }
#if UPIC_HAVE_MP3
    else
    {
        auto mp3 = std::make_unique<Mp3Writer>(stream.release(), sampleRate);   // the writer owns the stream from here
        if (mp3->ok()) writer = std::move(mp3);
    }
#endif

    if (writer == nullptr)
    {
        error = "could not start the encoder";
        return {};
    }

    rate = sampleRate;
    samples.store(0);
    owned = std::make_unique<juce::AudioFormatWriter::ThreadedWriter>(writer.release(), thread, 1 << 16);
    last = file;
    active.store(owned.get());
    return file;
}

juce::File Recorder::stop()
{
    active.store(nullptr);
    while (busy.load()) juce::Thread::sleep(1);
    owned.reset();   // flushes the FIFO and closes the file
    return last;
}

void Recorder::write(const juce::AudioBuffer<float>& b) noexcept
{
    auto* w = active.load();
    if (w == nullptr || b.getNumChannels() < 2) return;
    busy.store(true);
    if (active.load() == w)
    {
        w->write(b.getArrayOfReadPointers(), b.getNumSamples());
        samples.fetch_add(b.getNumSamples());
    }
    busy.store(false);
}
}
