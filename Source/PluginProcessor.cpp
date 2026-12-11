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
                                                 StringArray { "SINE", "TRI", "SAW", "SQUARE", "PULSE 25", "PULSE 12", "ORGAN", "FOLD", "TABLE", "NOISE",
                                                                  "SPECTRAL", "BELL", "FM", "RING", "CLOUD",
                                                                  "SK SINE", "SK SQUARE", "SK PULSE", "SK SAW", "SK NOISE", "SK TRI",
                                                                  "SK MOOG", "SK JUNO", "SK DX7", "SK VOX", "SK EPIANO", "SK PAD",
                                                                  "SK SSAW", "SK 303", "SK CHOIR", "SK CLAV" },
                                                 upic::VoiceManager::numWaves));
    l.add(std::make_unique<AudioParameterChoice>(ParameterID { "recFormat", 1 }, "Record Format",
                                                 StringArray { "WAV", "MP3" }, 0));
    l.add(std::make_unique<AudioParameterChoice>(ParameterID { "fftSize", 1 }, "FFT Size",
                                                 StringArray { "512", "1024", "2048", "4096" }, 2));
    l.add(std::make_unique<AudioParameterChoice>(ParameterID { "window", 1 }, "Window",
                                                 StringArray { "HANN", "HAMMING", "BLACKMAN", "SINE", "TRIANGLE", "GAUSS", "RECT" }, 0));
    l.add(std::make_unique<AudioParameterChoice>(ParameterID { "overlap", 1 }, "Overlap",
                                                 StringArray { "50%", "75%", "87.5%" }, 1));
    l.add(std::make_unique<AudioParameterChoice>(ParameterID { "fxMode", 1 }, "Spectral Filter",
                                                 StringArray { "OFF", "LOWPASS", "HIGHPASS", "BANDPASS", "NOTCH", "GATE", "TILT", "SMEAR", "FREEZE", "SHIFT", "COMB" }, 0));
    {
        NormalisableRange<float> cutoff(20.0f, 20000.0f, 0.0f);
        cutoff.setSkewForCentre(1000.0f);
        l.add(std::make_unique<AudioParameterFloat>(ParameterID { "fxCutoff", 1 }, "Filter Cutoff", cutoff, 1000.0f));
        NormalisableRange<float> q(0.3f, 20.0f, 0.0f);
        q.setSkewForCentre(2.0f);
        l.add(std::make_unique<AudioParameterFloat>(ParameterID { "fxQ", 1 }, "Filter Q", q, 0.707f));
    }
    l.add(std::make_unique<AudioParameterFloat>(ParameterID { "fxAmount", 1 }, "Filter Amount",
                                                NormalisableRange<float>(0.0f, 100.0f, 1.0f), 50.0f));
    l.add(std::make_unique<AudioParameterFloat>(ParameterID { "fxMix", 1 }, "Filter Mix",
                                                NormalisableRange<float>(0.0f, 100.0f, 1.0f), 100.0f));
    l.add(std::make_unique<AudioParameterFloat>(ParameterID { "harm", 1 }, "Harmonics",
                                                NormalisableRange<float>(0.0f, 32.0f, 1.0f), 4.0f));
    l.add(std::make_unique<AudioParameterFloat>(ParameterID { "roll", 1 }, "Rolloff",
                                                NormalisableRange<float>(0.0f, 4.0f, 0.1f), 1.0f));
    l.add(std::make_unique<AudioParameterFloat>(ParameterID { "phase", 1 }, "Phase Scatter",
                                                NormalisableRange<float>(0.0f, 100.0f, 1.0f), 30.0f));
    l.add(std::make_unique<AudioParameterFloat>(ParameterID { "chorus", 1 }, "Chorus",
                                                NormalisableRange<float>(0.0f, 100.0f, 1.0f), 30.0f));
    l.add(std::make_unique<AudioParameterFloat>(ParameterID { "reverb", 1 }, "Reverb",
                                                NormalisableRange<float>(0.0f, 100.0f, 1.0f), 35.0f));
    l.add(std::make_unique<AudioParameterFloat>(ParameterID { "drift", 1 }, "Drift",
                                                NormalisableRange<float>(0.0f, 100.0f, 1.0f), 25.0f));
    l.add(std::make_unique<AudioParameterFloat>(ParameterID { "chop", 1 }, "Chop",
                                                NormalisableRange<float>(0.0f, 100.0f, 1.0f), 0.0f));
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
    fftParam      = apvts.getRawParameterValue("fftSize");
    windowParam   = apvts.getRawParameterValue("window");
    overlapParam  = apvts.getRawParameterValue("overlap");
    fxModeParam   = apvts.getRawParameterValue("fxMode");
    fxAmountParam = apvts.getRawParameterValue("fxAmount");
    fxMixParam    = apvts.getRawParameterValue("fxMix");
    fxCutoffParam = apvts.getRawParameterValue("fxCutoff");
    fxQParam      = apvts.getRawParameterValue("fxQ");
    harmParam     = apvts.getRawParameterValue("harm");
    rollParam     = apvts.getRawParameterValue("roll");
    phaseParam    = apvts.getRawParameterValue("phase");
    chorusParam   = apvts.getRawParameterValue("chorus");
    reverbParam   = apvts.getRawParameterValue("reverb");
    driftParam    = apvts.getRawParameterValue("drift");
    chopParam     = apvts.getRawParameterValue("chop");
    for (auto& r : retired) r.store(nullptr);
    for (auto& m : sharedMips) m.store(0.0f);
    upic::fillPreset(0, tableRaw.data());
    setWavetable(tableRaw.data());
}

void UpicProcessor::setWavetable(const float* raw)
{
    std::copy(raw, raw + upic::wtSize, tableRaw.begin());
    std::array<float, upic::wtLevels * upic::wtSize> mips;
    upic::buildMips(raw, mips.data());

    tableVersion.fetch_add(1);                       // odd: write in progress
    for (size_t i = 0; i < mips.size(); ++i)
        sharedMips[i].store(mips[i], std::memory_order_relaxed);
    tableVersion.fetch_add(1);                       // even: stable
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
    cachedFft = cachedWin = cachedOverlap = -1;
    sketch.prepare(sr);
    specFilter.prepare(sr);
    sketch.setSnapshot(currentSnap);
    glitch.prepare(sr);
    chorus.prepare(sr);
    reverb.prepare(sr);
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
            case upic::Command::Type::Play:
            {
                // Play always starts from the top of the page being edited. In song mode that is the
                // page's place in the song; an empty page starts at the next page that has strokes.
                isPlaying = true;
                int startSlot = 0;
                if (allPagesParam->load() > 0.5f && currentSnap != nullptr)
                {
                    const int page = activePage.load(std::memory_order_relaxed);
                    for (int p = page; p < upic::numPages; ++p)
                        if (currentSnap->slotOfPage[(size_t) p] >= 0) { startSlot = currentSnap->slotOfPage[(size_t) p]; break; }
                }
                positionSeconds = (double) startSlot * scoreSeconds();
                break;
            }
            case upic::Command::Type::Stop: isPlaying = false; positionSeconds = 0.0; break;
            case upic::Command::Type::Seek: positionSeconds = (double) c.value * scoreSeconds() * (currentSnap != nullptr ? currentSnap->slots : 1); break;
        }
    });

    if (auto* fresh = pendingSnap.exchange(nullptr))
    {
        auto* old = currentSnap;
        currentSnap = fresh;
        voices.setSnapshot(currentSnap);
        sketch.setSnapshot(currentSnap);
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

    {
        const auto v1 = tableVersion.load();
        if ((v1 & 1u) == 0 && v1 != localVersion)
        {
            std::array<float, upic::wtLevels * upic::wtSize> tmp;
            for (size_t i = 0; i < tmp.size(); ++i) tmp[i] = sharedMips[i].load(std::memory_order_relaxed);
            if (tableVersion.load() == v1)
            {
                localMips = tmp;
                localVersion = v1;
                haveTable = true;
            }
        }
    }

    {
        // transform settings are shared by the synthesis engine and the spectral filter
        const int fft = (int) fftParam->load(), win = (int) windowParam->load(), ov = (int) overlapParam->load();
        if (fft != cachedFft || win != cachedWin || ov != cachedOverlap)
        {
            cachedFft = fft; cachedWin = win; cachedOverlap = ov;
            const int size = 512 << juce::jlimit(0, 3, fft);
            const int div = 2 << juce::jlimit(0, 2, ov);
            sketch.configure(size, div, win);
            specFilter.configure(size, div, win);
        }
    }

    // Pages play one after another, so the song is one page-length per non-empty page.
    const int soloPage = allPagesParam->load() > 0.5f ? -1 : activePage.load(std::memory_order_relaxed);
    const int songSlots = soloPage >= 0 || currentSnap == nullptr ? 1 : currentSnap->slots;
    const double duration = scoreSeconds() * songSlots;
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
        upic::VoiceManager::Params vp;
        vp.wave = (int) waveParam->load();
        vp.env = { attackParam->load(), decayParam->load(), sustainParam->load(), releaseParam->load() };
        vp.mips = haveTable ? localMips.data() : nullptr;
        vp.soloPage = soloPage;
        vp.drift = driftParam->load() * 0.01f;

        auto* left = buffer.getWritePointer(0);
        auto* right = buffer.getWritePointer(1);
        const int wave = vp.wave;
        const bool useSketch = wave >= upic::VoiceManager::numWaves;
        vp.wave = useSketch ? 0 : wave;
        voices.render(isPlaying && ! useSketch, positionSeconds, duration, vp, left, right, n);

        upic::SketchEngine::Params sp;
        sp.timbre = juce::jlimit(0, upic::SketchEngine::numTimbres - 1, wave - upic::VoiceManager::numWaves);
        sp.env = vp.env;
        sp.harmonics = (int) harmParam->load();
        sp.rolloff = rollParam->load();
        sp.phaseRandom = phaseParam->load() * 0.01f;
        sp.drift = vp.drift;
        sp.soloPage = soloPage;
        sketch.process(isPlaying && useSketch, positionSeconds, duration, sp, left, right, n);
        glitch.process(left, right, n, chopParam->load() * 0.01f);
        specFilter.process(left, right, n, (int) fxModeParam->load(), fxAmountParam->load() * 0.01f, fxMixParam->load() * 0.01f,
                           fxCutoffParam->load(), fxQParam->load());
        chorus.process(left, right, n, chorusParam->load() * 0.01f);
        reverb.process(left, right, n, reverbParam->load() * 0.01f);

        const float g = juce::Decibels::decibelsToGain(outGainParam->load());
        for (int ch = 0; ch < 2; ++ch)
        {
            auto* d = buffer.getWritePointer(ch);
            for (int i = 0; i < n; ++i)
                d[i] = std::tanh(d[i] * g);
        }
        recorder.write(buffer);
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

    const double tn = juce::jlimit(0.0, 1.0, positionSeconds / duration);
    playheadNorm.store((float) tn, std::memory_order_relaxed);
    if (soloPage >= 0)
    {
        playPage.store(soloPage, std::memory_order_relaxed);
        playLocal.store((float) tn, std::memory_order_relaxed);
    }
    else
    {
        const int slot = juce::jmin(songSlots - 1, (int) (tn * songSlots));
        playPage.store(currentSnap != nullptr ? currentSnap->pageOfSlot[(size_t) slot] : 0, std::memory_order_relaxed);
        playLocal.store((float) (tn * songSlots - slot), std::memory_order_relaxed);
    }
    playing.store(isPlaying, std::memory_order_relaxed);
}

juce::AudioProcessorEditor* UpicProcessor::createEditor() { return new UpicEditor(*this); }

static juce::String scoreToString(const upic::ScoreDocument& score)
{
    juce::MemoryOutputStream out;
    out.writeInt(2);   // format version: 2 stores all 12 pages, 1 stored 8
    for (int p = 0; p < upic::numPages; ++p)
    {
        const auto& arcs = score.arcs(p);
        out.writeInt((int) arcs.size());
        for (const auto& a : arcs)
        {
            out.writeInt(a.group);
            out.writeFloat(a.pan);
            out.writeFloat(a.gain);
            out.writeInt((int) a.points.size());
            for (const auto& pt : a.points)
            {
                out.writeFloat(pt.timeNorm);
                out.writeFloat(pt.freqHz);
                out.writeFloat(pt.pressure);
            }
        }
    }
    return out.getMemoryBlock().toBase64Encoding();
}

static void scoreFromString(upic::ScoreDocument& score, const juce::String& text)
{
    juce::MemoryBlock block;
    if (! block.fromBase64Encoding(text)) return;
    juce::MemoryInputStream in(block, false);
    const int version = in.readInt();
    if (version != 1 && version != 2) return;
    const int storedPages = version == 1 ? 8 : upic::numPages;

    score.clearAll();
    for (int p = 0; p < storedPages && ! in.isExhausted(); ++p)
    {
        const int count = in.readInt();
        for (int i = 0; i < count && ! in.isExhausted(); ++i)
        {
            const int group = in.readInt();
            const float pan = in.readFloat(), gain = in.readFloat();
            const int np = in.readInt();
            if (np < 0 || np > 100000) return;
            std::vector<upic::ArcPoint> pts((size_t) np);
            for (auto& pt : pts) { pt.timeNorm = in.readFloat(); pt.freqHz = in.readFloat(); pt.pressure = in.readFloat(); }
            if (group > 0) score.reserveGroup(group);
            const int id = score.addArc(p, std::move(pts), group);
            if (id >= 0)
                for (auto& a : score.arcs(p))
                    if (a.id == id) { a.pan = pan; a.gain = gain; }
        }
    }
}

void UpicProcessor::getStateInformation(juce::MemoryBlock& dest)
{
    juce::MemoryBlock tbl(tableRaw.data(), sizeof(float) * tableRaw.size());
    apvts.state.setProperty("wavetable", tbl.toBase64Encoding(), nullptr);
    apvts.state.setProperty("score", scoreToString(score), nullptr);
    apvts.state.setProperty("pageCount", pageCount.load(), nullptr);
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary(*xml, dest);
}

void UpicProcessor::setStateInformation(const void* data, int size)
{
    if (auto xml = getXmlFromBinary(data, size))
        if (xml->hasTagName(apvts.state.getType()))
        {
            apvts.replaceState(juce::ValueTree::fromXml(*xml));
            juce::MemoryBlock tbl;
            if (tbl.fromBase64Encoding(apvts.state.getProperty("wavetable").toString())
                && tbl.getSize() == sizeof(float) * upic::wtSize)
                setWavetable(static_cast<const float*>(tbl.getData()));

            if (apvts.state.hasProperty("score"))
            {
                scoreFromString(score, apvts.state.getProperty("score").toString());
                int pages = juce::jlimit(upic::defaultPages, upic::numPages, (int) apvts.state.getProperty("pageCount", upic::defaultPages));
                for (int p = 0; p < upic::numPages; ++p)
                    if (! score.arcs(p).empty()) pages = std::max(pages, p + 1);
                pageCount.store(pages);
                publishScore();
                scoreRevision.fetch_add(1);
            }
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new UpicProcessor(); }
