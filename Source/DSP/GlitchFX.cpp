#include "GlitchFX.h"
#include <cmath>
#include <algorithm>

namespace upic
{
void GlitchFX::prepare(double sampleRate)
{
    sr = sampleRate;
    bufL.fill(0.0f);
    bufR.fill(0.0f);
    writePos = 0;
    stuttering = false;
    segLeft = 0;
}

float GlitchFX::rnd()
{
    rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
    return (float) (rng & 0xffffff) / 16777216.0f;
}

void GlitchFX::newSegment(float chop)
{
    stuttering = rnd() < chop * 0.8f;
    if (stuttering)
    {
        segLeft = (int) (sr * (0.04 + 0.18 * rnd()));
        loopLen = std::clamp((int) (sr * (0.002 + 0.05 * rnd() * rnd())), 48, bufSize - 1);
        loopStart = (writePos - loopLen + bufSize) % bufSize;
        loopPos = 0;
    }
    else
        segLeft = (int) (sr * (0.03 + 0.2 * rnd()));
}

void GlitchFX::process(float* L, float* R, int n, float chop)
{
    const bool doChop = chop > 0.001f;
    if (! doChop)
    {
        // keep the history fresh so engaging chop later has material to loop
        for (int i = 0; i < n; ++i)
        {
            bufL[(size_t) writePos] = L[i]; bufR[(size_t) writePos] = R[i];
            writePos = (writePos + 1) % bufSize;
        }
        return;
    }

    for (int i = 0; i < n; ++i)
    {
        float l = L[i], r = R[i];

        bufL[(size_t) writePos] = l; bufR[(size_t) writePos] = r;
        writePos = (writePos + 1) % bufSize;

        if (doChop)
        {
            if (segLeft <= 0) newSegment(chop);
            --segLeft;
            if (stuttering)
            {
                const int idx = (loopStart + loopPos) % bufSize;
                const int edge = std::min(32, loopLen / 2);
                const float fade = std::min({ 1.0f, (float) loopPos / (float) edge, (float) (loopLen - loopPos) / (float) edge });
                l = bufL[(size_t) idx] * fade;
                r = bufR[(size_t) idx] * fade;
                if (++loopPos >= loopLen) loopPos = 0;
            }
        }
        else
            stuttering = false;

        L[i] = l; R[i] = r;
    }
}
}
