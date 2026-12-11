// Renders the UPIC editor with a demo score to PNG files, for the README.
//   UPICScreens <output-folder>
#include "../../Source/PluginProcessor.h"
#include "../../Source/PluginEditor.h"
#include <cmath>

using namespace upic;

namespace
{
constexpr float pi = 3.14159265f;

using Fn = std::function<juce::Point<float>(float)>;   // u in 0..1 -> (time, height), both 0..1

// Adds one drawn stroke, split the same way the canvas splits it.
void stroke(ScoreDocument& doc, int page, const Fn& f, int n = 160, float pressure = 1.0f, float wobble = 0.0f)
{
    std::vector<ArcPoint> pts;
    for (int i = 0; i <= n; ++i)
    {
        const float u = (float) i / (float) n;
        const auto p = f(u);
        ArcPoint a;
        a.timeNorm = juce::jlimit(0.0f, 1.0f, p.x);
        a.freqHz = freqFromY(p.y);
        a.pressure = pressure * (1.0f - wobble + wobble * (0.5f + 0.5f * std::sin(u * 17.0f)));
        pts.push_back(a);
    }
    auto pieces = splitMonotonic(simplify(pts, 0.0015f));
    const int group = pieces.size() > 1 ? doc.newGroup() : 0;
    for (auto& piece : pieces)
        doc.addArc(page, std::move(piece), group);
}

void buildDemo(ScoreDocument& doc)
{
    // page 1: a fan of rising lines, two ripples, a spiral and a long glissando
    for (int i = 0; i < 7; ++i)
        stroke(doc, 0, [i](float u) { return juce::Point<float>(0.04f + 0.03f * i + u * (0.5f + 0.02f * i), 0.16f + 0.035f * i + u * (0.22f + 0.07f * i)); }, 2);
    for (int k = 0; k < 2; ++k)
        stroke(doc, 0, [k](float u) { return juce::Point<float>(0.2f + 0.7f * u, 0.64f + 0.07f * k + 0.05f * std::sin(u * 2.0f * pi * (5.0f + k) + k)); }, 220, 0.9f, 0.4f);
    stroke(doc, 0, [](float u)
    {
        const float th = u * 3.4f * pi, r = 0.2f * (1.0f - 0.7f * u);
        return juce::Point<float>(0.74f + 0.32f * r * std::cos(th - 0.6f), 0.3f + r * std::sin(th - 0.6f));
    }, 260);
    stroke(doc, 0, [](float u) { return juce::Point<float>(0.0f + 0.95f * u, 0.1f + 0.78f * std::pow(u, 1.7f)); }, 120);

    // page 2: falling cascades
    for (int i = 0; i < 9; ++i)
        stroke(doc, 1, [i](float u) { return juce::Point<float>(0.05f + 0.1f * i + 0.18f * u, 0.9f - 0.04f * i - u * (0.5f - 0.02f * i) * (0.4f + 0.6f * u)); }, 80, 0.8f);
    stroke(doc, 1, [](float u) { return juce::Point<float>(0.1f + 0.8f * u, 0.5f + 0.2f * std::sin(u * 3.0f * pi) * (1.0f - u)); }, 200);

    // page 3: bursts and loops
    for (int i = 0; i < 14; ++i)
    {
        const float x = 0.06f + 0.065f * (float) i, y = 0.2f + 0.55f * std::fabs(std::sin((float) i * 1.9f));
        stroke(doc, 2, [x, y](float u) { return juce::Point<float>(x + 0.03f * u, y + 0.12f * u); }, 2);
    }
    for (int k = 0; k < 3; ++k)
        stroke(doc, 2, [k](float u)
        {
            const float th = u * 2.0f * pi;
            return juce::Point<float>(0.25f + 0.25f * k + 0.1f * std::cos(th) + 0.04f, 0.35f + 0.12f * k + 0.2f * std::sin(th));
        }, 200);
}

void setParam(UpicProcessor& p, const char* id, float realValue)
{
    if (auto* prm = p.apvts.getParameter(id))
        prm->setValueNotifyingHost(prm->convertTo0to1(realValue));
}

void save(const juce::Image& img, const juce::File& file)
{
    file.deleteFile();
    juce::FileOutputStream out(file);
    juce::PNGImageFormat png;
    if (out.openedOk()) png.writeImageToStream(img, out);
}

void pump(int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil(ms); }
}

class ScreenApp : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return "UPICScreens"; }
    const juce::String getApplicationVersion() override { return "1.0"; }

    void initialise(const juce::String& args) override
    {
        const auto outDir = juce::File::getCurrentWorkingDirectory().getChildFile(args.unquoted().isEmpty() ? "docs/screenshots" : args.unquoted());
        outDir.createDirectory();

        UpicProcessor proc;
        proc.prepareToPlay(48000.0, 512);
        buildDemo(proc.score);
        proc.publishScore();

        setParam(proc, "wave", 26.0f);          // SK PAD
        setParam(proc, "fxMode", 1.0f);         // lowpass
        setParam(proc, "fxCutoff", 1800.0f);
        setParam(proc, "fxQ", 3.6f);
        setParam(proc, "harm", 6.0f);
        setParam(proc, "phase", 45.0f);
        setParam(proc, "chorus", 40.0f);
        setParam(proc, "reverb", 45.0f);
        setParam(proc, "drift", 30.0f);
        setParam(proc, "attack", 0.08f);
        setParam(proc, "release", 0.6f);

        std::array<float, wtSize> table;
        fillPreset(3, table.data());
        proc.setWavetable(table.data());

        proc.playPage.store(0);
        proc.playLocal.store(0.46f);
        proc.playing.store(true);

        std::unique_ptr<juce::AudioProcessorEditor> editor(proc.createEditor());
        editor->setSize(1360, 840);
        pump(400);

        auto snap = [&](const juce::String& name, juce::Rectangle<int> area = {})
        {
            pump(250);
            if (area.isEmpty()) area = editor->getLocalBounds();
            save(editor->createComponentSnapshot(area, true, 2.0f), outDir.getChildFile(name));
        };

        snap("hero.png");
        snap("console.png", { 0, 840 - 282, 1360, 282 });

        auto key = [&](char c) { editor->keyPressed(juce::KeyPress((int) c, juce::ModifierKeys(), (juce::juce_wchar) c)); };
        key('2'); proc.playPage.store(1); proc.playLocal.store(0.3f);
        snap("page2.png", { 0, 0, 1360, 560 });
        key('3'); proc.playPage.store(2); proc.playLocal.store(0.6f);
        snap("page3.png", { 0, 0, 1360, 560 });

        editor.reset();
        quit();
    }

    void shutdown() override {}
};

START_JUCE_APPLICATION(ScreenApp)
