#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <vector>

// All DSP for Lean lives here. Everything is header-only, allocation-free in process(),
// and works on two raw channel pointers (L, R).
namespace lean
{
constexpr float kPi = 3.14159265358979f;

inline float dbToGain (float db)  { return std::exp (db * 0.11512925f); }
inline float gainToDb (float g)   { return 20.0f * std::log10 (std::max (g, 1.0e-6f)); }
inline float timeCoef (float ms, double sr) { return ms <= 0.0f ? 0.0f : std::exp (-1.0f / (0.001f * ms * (float) sr)); }

//==============================================================================
struct DelayLine
{
    std::vector<float> buf;
    int mask = 0, w = 0;

    void prepare (int maxSamples)
    {
        int n = 1;
        while (n < maxSamples + 8) n <<= 1;
        buf.assign ((size_t) n, 0.0f);
        mask = n - 1;
        w = 0;
    }
    void reset() { std::fill (buf.begin(), buf.end(), 0.0f); w = 0; }
    inline void push (float x) { buf[(size_t) w] = x; w = (w + 1) & mask; }

    // d = 0 returns the most recently pushed sample
    inline float readInt (int d) const { return buf[(size_t) ((w - 1 - d) & mask)]; }
    inline float read (float d) const
    {
        const int di = (int) d;
        const float fr = d - (float) di;
        const float a = buf[(size_t) ((w - 1 - di) & mask)];
        const float b = buf[(size_t) ((w - 2 - di) & mask)];
        return a + (b - a) * fr;
    }
    // 4-point Hermite, needs d >= 2
    inline float readHermite (float d) const
    {
        const int di = (int) d;
        const float fr = d - (float) di;
        const int i1 = w - 1 - di;
        const float y0 = buf[(size_t) ((i1 + 1) & mask)];   // newer
        const float y1 = buf[(size_t) (i1 & mask)];
        const float y2 = buf[(size_t) ((i1 - 1) & mask)];
        const float y3 = buf[(size_t) ((i1 - 2) & mask)];   // older
        const float t = 1.0f - fr;
        const float c1 = 0.5f * (y1 - y3);
        const float c2 = y3 - 2.5f * y2 + 2.0f * y1 - 0.5f * y0;
        const float c3 = 0.5f * (y0 - y3) + 1.5f * (y2 - y1);
        return ((c3 * t + c2) * t + c1) * t + y2;
    }
};

//==============================================================================
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;

    void reset() { z1 = z2 = 0; }
    inline float process (float x)
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void set (float nb0, float nb1, float nb2, float a0, float na1, float na2)
    {
        const float r = 1.0f / a0;
        b0 = nb0 * r; b1 = nb1 * r; b2 = nb2 * r; a1 = na1 * r; a2 = na2 * r;
    }
    static void clampF (float& f, double sr) { f = std::min (f, 0.45f * (float) sr); }

    void setHighPass (float f, float q, double sr)
    {
        clampF (f, sr);
        const float w = 2 * kPi * f / (float) sr, c = std::cos (w), al = std::sin (w) / (2 * q);
        set ((1 + c) * 0.5f, -(1 + c), (1 + c) * 0.5f, 1 + al, -2 * c, 1 - al);
    }
    void setLowPass (float f, float q, double sr)
    {
        clampF (f, sr);
        const float w = 2 * kPi * f / (float) sr, c = std::cos (w), al = std::sin (w) / (2 * q);
        set ((1 - c) * 0.5f, 1 - c, (1 - c) * 0.5f, 1 + al, -2 * c, 1 - al);
    }
    void setBandPass (float f, float q, double sr)
    {
        clampF (f, sr);
        const float w = 2 * kPi * f / (float) sr, c = std::cos (w), al = std::sin (w) / (2 * q);
        set (al, 0, -al, 1 + al, -2 * c, 1 - al);
    }
    void setPeak (float f, float q, float gainDb, double sr)
    {
        clampF (f, sr);
        const float A = std::pow (10.0f, gainDb / 40.0f);
        const float w = 2 * kPi * f / (float) sr, c = std::cos (w), al = std::sin (w) / (2 * q);
        set (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }
    void setHighShelf (float f, float gainDb, double sr)
    {
        clampF (f, sr);
        const float A = std::pow (10.0f, gainDb / 40.0f);
        const float w = 2 * kPi * f / (float) sr, c = std::cos (w), s = std::sin (w);
        const float beta = 2.0f * std::sqrt (A) * (s * 0.5f * 1.41421356f);
        set (A * ((A + 1) + (A - 1) * c + beta), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - beta),
             (A + 1) - (A - 1) * c + beta, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - beta);
    }
};

//==============================================================================
// Pitch correction. Detection: YIN on a decimated copy of the input.
// Shifting: single read head that moves through a delay buffer at the shift ratio and
// jumps back/forward by whole pitch periods (so jumps are phase-continuous), with a short crossfade.
class PitchCorrector
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        decim  = sr > 70000.0 ? 4 : (sr > 30000.0 ? 2 : 1);
        srD    = (float) (sr / decim);
        maxTau = (int) (srD / 70.0f);
        minTau = std::max (2, (int) (srD / 900.0f));
        winLen = std::max (256, (int) (0.0232f * srD));
        histLen = winLen + maxTau + 8;
        ring.assign (4096, 0.0f);
        ringW = 0;
        dd.assign ((size_t) maxTau + 2, 0.0f);
        cm.assign ((size_t) maxTau + 2, 0.0f);
        tmp.assign ((size_t) histLen, 0.0f);
        hop = std::max (64, (int) (sr * 0.006));

        bufL.prepare ((int) (0.08 * sr));
        bufR.prepare ((int) (0.08 * sr));
        dmin = 0.008f * (float) sr;
        dmax = 0.028f * (float) sr;
        d0   = 0.5f * (dmin + dmax);
        jumpTarget = 0.010f * (float) sr;
        xfLen = std::max (16, (int) (0.0025 * sr));
        reset();
    }

    void reset()
    {
        bufL.reset(); bufR.reset();
        std::fill (ring.begin(), ring.end(), 0.0f);
        dCur = d0; dOld = d0; xfLeft = 0;
        offSm = offTarget = 0; hopCount = decCount = 0; decAcc = 0;
        hist[0] = hist[1] = hist[2] = 0; histN = 0;
        periodSamples = 0; unvoicedHold = 100; targetNote = -1;
        detectedMidi.store (-1.0f); targetMidi.store (-1.0f);
    }

    int latencySamples() const { return (int) d0; }

    // scale: 0 chromatic, 1 natural minor, 2 major
    void setParams (float amount01, float speedMs, int rootPc, int scaleType)
    {
        amount = amount01;
        root = rootPc;
        scale = scaleType;
        glide = 1.0f - std::exp (-1.0f / (std::max (speedMs, 2.0f) * 0.001f * (float) sr));
    }

    void process (float* L, float* R, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            const float inL = L[i], inR = R[i];

            decAcc += 0.5f * (inL + inR);
            if (++decCount >= decim)
            {
                ring[(size_t) ringW] = decAcc / (float) decim;
                ringW = (ringW + 1) & 4095;
                decAcc = 0; decCount = 0;
            }
            if (++hopCount >= hop) { hopCount = 0; analyse(); }

            offSm += (offTarget - offSm) * glide;
            const float ratio = std::exp2 (offSm * (1.0f / 12.0f));

            bufL.push (inL);
            bufR.push (inR);

            const float step = 1.0f - ratio + (d0 - dCur) * 1.0e-5f;   // tiny pull back to the centre delay
            dCur += step;
            if (xfLeft > 0) dOld += step;

            if (xfLeft == 0 && (dCur < dmin || dCur > dmax))
            {
                const float J = jumpLength();
                dOld = dCur;
                dCur += (dCur < dmin ? J : -J);
                xfLeft = xfLen;
            }
            dCur = juce::jlimit (dmin * 0.5f, dmax * 1.6f, dCur);

            float oL = bufL.readHermite (dCur), oR = bufR.readHermite (dCur);
            if (xfLeft > 0)
            {
                const float w = 1.0f - (float) xfLeft / (float) xfLen;
                dOld = juce::jlimit (dmin * 0.5f, dmax * 2.5f, dOld);
                oL = bufL.readHermite (dOld) * (1.0f - w) + oL * w;
                oR = bufR.readHermite (dOld) * (1.0f - w) + oR * w;
                --xfLeft;
            }
            L[i] = oL;
            R[i] = oR;
        }
    }

    std::atomic<float> detectedMidi { -1.0f }, targetMidi { -1.0f };

private:
    float jumpLength() const
    {
        if (periodSamples <= 0.0f) return jumpTarget;
        const int k = std::max (1, (int) std::round (jumpTarget / periodSamples));
        return (float) k * periodSamples;
    }

    static bool inScale (int note, int root, int scale)
    {
        static const bool minor[12] = { 1, 0, 1, 1, 0, 1, 0, 1, 1, 0, 1, 0 };
        static const bool major[12] = { 1, 0, 1, 0, 1, 1, 0, 1, 0, 1, 0, 1 };
        const int pc = (((note - root) % 12) + 12) % 12;
        return scale == 0 ? true : (scale == 1 ? minor[pc] : major[pc]);
    }
    float snap (float m) const
    {
        const int c = (int) std::round (m);
        float best = (float) c, bd = 1.0e9f;
        for (int n = c - 3; n <= c + 3; ++n)
            if (inScale (n, root, scale)) { const float d = std::abs ((float) n - m); if (d < bd) { bd = d; best = (float) n; } }
        return best;
    }

    // returns f0 in Hz, or 0 when unvoiced
    float yin()
    {
        const float* x = tmp.data() + maxTau;
        for (int t = 1; t <= maxTau; ++t)
        {
            float s = 0;
            const float* xt = x - t;
            for (int j = 0; j < winLen; ++j) { const float d = x[j] - xt[j]; s += d * d; }
            dd[(size_t) t] = s;
        }
        float run = 0;
        cm[0] = 1.0f;
        for (int t = 1; t <= maxTau; ++t)
        {
            run += dd[(size_t) t];
            cm[(size_t) t] = run > 1.0e-12f ? dd[(size_t) t] * (float) t / run : 1.0f;
        }
        int best = -1;
        for (int t = minTau; t < maxTau; ++t)
            if (cm[(size_t) t] < 0.15f)
            {
                while (t + 1 < maxTau && cm[(size_t) t + 1] < cm[(size_t) t]) ++t;
                best = t;
                break;
            }
        if (best < 0)
        {
            int arg = minTau; float mv = 1e9f;
            for (int t = minTau; t < maxTau; ++t) if (cm[(size_t) t] < mv) { mv = cm[(size_t) t]; arg = t; }
            if (mv > 0.30f) return 0.0f;
            best = arg;
        }
        float tf = (float) best;
        if (best > 1 && best < maxTau - 1)
        {
            const float a = cm[(size_t) best - 1], b = cm[(size_t) best], c = cm[(size_t) best + 1];
            const float den = a - 2 * b + c;
            if (std::abs (den) > 1.0e-9f) tf += juce::jlimit (-1.0f, 1.0f, 0.5f * (a - c) / den);
        }
        return srD / tf;
    }

    void analyse()
    {
        for (int i = 0; i < histLen; ++i) tmp[(size_t) i] = ring[(size_t) ((ringW - histLen + i) & 4095)];
        double e = 0;
        for (int i = histLen - winLen; i < histLen; ++i) e += (double) tmp[(size_t) i] * tmp[(size_t) i];
        const float rms = (float) std::sqrt (e / winLen);

        const float f0 = rms > 0.003f ? yin() : 0.0f;
        if (f0 > 60.0f && f0 < 1000.0f)
        {
            const float m = 69.0f + 12.0f * std::log2 (f0 / 440.0f);
            hist[2] = hist[1]; hist[1] = hist[0]; hist[0] = m;
            histN = std::min (histN + 1, 3);
            float med = m;
            if (histN >= 3) med = std::max (std::min (hist[0], hist[1]), std::min (std::max (hist[0], hist[1]), hist[2]));
            periodSamples = (float) sr / f0;
            unvoicedHold = 0;
            detectedMidi.store (med);

            if (targetNote < 0 || std::abs (med - targetNote) > 0.65f || ! inScale ((int) targetNote, root, scale))
                targetNote = snap (med);
            offTarget = (targetNote - med) * amount;
            targetMidi.store (targetNote);
        }
        else if (++unvoicedHold > 3)
        {
            periodSamples = 0; histN = 0; targetNote = -1; offTarget = 0;
            detectedMidi.store (-1.0f); targetMidi.store (-1.0f);
        }
    }

    double sr = 44100.0;
    int decim = 2, maxTau = 300, minTau = 24, winLen = 512, histLen = 900, hop = 256;
    float srD = 22050.0f;
    std::vector<float> ring, dd, cm, tmp;
    int ringW = 0, hopCount = 0, decCount = 0;
    float decAcc = 0;

    float hist[3] = { 0, 0, 0 };
    int histN = 0, unvoicedHold = 100;
    float periodSamples = 0, targetNote = -1;

    float amount = 0.7f, glide = 0.1f, offSm = 0, offTarget = 0;
    int root = 3, scale = 1;

    DelayLine bufL, bufR;
    float dmin = 350, dmax = 1230, d0 = 790, dCur = 790, dOld = 790, jumpTarget = 441;
    int xfLen = 110, xfLeft = 0;
};

//==============================================================================
struct Gate
{
    void prepare (double s) { sr = s; gain = 1; env = 0; open = false; }
    void set (float thrDb, float releaseMs) { thr = dbToGain (thrDb); relMs = releaseMs; }
    void process (float* L, float* R, int n)
    {
        const float aC = timeCoef (1.5f, sr), rC = timeCoef (relMs, sr), dC = timeCoef (60.0f, sr);
        const float closed = dbToGain (-30.0f);
        for (int i = 0; i < n; ++i)
        {
            const float lvl = std::max (std::abs (L[i]), std::abs (R[i]));
            env = std::max (lvl, env * dC);
            if (env > thr) open = true; else if (env < thr * 0.7f) open = false;
            const float target = open ? 1.0f : closed;
            const float c = target > gain ? aC : rC;
            gain = target + c * (gain - target);
            L[i] *= gain; R[i] *= gain;
        }
    }
    double sr = 44100; float thr = 0.002f, relMs = 140, gain = 1, env = 0; bool open = false;
};

//==============================================================================
struct VocalEQ
{
    void prepare (double s) { sr = s; for (auto& b : hp) b.reset(); for (auto& b : mud) b.reset(); for (auto& b : pres) b.reset(); for (auto& b : air) b.reset(); }
    void set (float hpHz, float mudDb, float presDb, float airDb)
    {
        for (int c = 0; c < 2; ++c)
        {
            hp[c].setHighPass (hpHz, 0.707f, sr);
            mud[c].setPeak (320.0f, 0.9f, mudDb, sr);
            pres[c].setPeak (3800.0f, 0.8f, presDb, sr);
            air[c].setHighShelf (11000.0f, airDb, sr);
        }
    }
    void process (float* L, float* R, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            L[i] = air[0].process (pres[0].process (mud[0].process (hp[0].process (L[i]))));
            R[i] = air[1].process (pres[1].process (mud[1].process (hp[1].process (R[i]))));
        }
    }
    double sr = 44100; Biquad hp[2], mud[2], pres[2], air[2];
};

//==============================================================================
struct Compressor
{
    void prepare (double s) { sr = s; env = 0; }
    void set (float thrDb, float r, float makeupDb) { thr = thrDb; ratio = r; makeup = dbToGain (makeupDb); }
    // returns the deepest gain reduction in this block (dB, positive)
    float process (float* L, float* R, int n)
    {
        const float aC = timeCoef (6.0f, sr), rC = timeCoef (110.0f, sr), knee = 8.0f, slope = 1.0f / ratio - 1.0f;
        float deepest = 0;
        for (int i = 0; i < n; ++i)
        {
            const float lvlDb = gainToDb (std::max (std::abs (L[i]), std::abs (R[i])));
            const float over = lvlDb - thr;
            float gr;
            if (2 * over < -knee) gr = 0;
            else if (2 * std::abs (over) <= knee) { const float t = over + knee * 0.5f; gr = slope * t * t / (2 * knee); }
            else gr = slope * over;
            const float c = gr < env ? aC : rC;
            env = gr + c * (env - gr);
            deepest = std::min (deepest, env);
            const float g = dbToGain (env) * makeup;
            L[i] *= g; R[i] *= g;
        }
        return -deepest;
    }
    double sr = 44100; float thr = -22, ratio = 4, makeup = 1.6f, env = 0;
};

//==============================================================================
struct DeEsser
{
    void prepare (double s) { sr = s; env = gr = 0; bp[0].reset(); bp[1].reset(); }
    void set (float amount01, float freq)
    {
        active = amount01 > 0.001f;
        thrDb = -12.0f - amount01 * 24.0f;
        bp[0].setBandPass (freq, 1.6f, sr);
        bp[1] = bp[0]; bp[1].reset();
    }
    void process (float* L, float* R, int n)
    {
        if (! active) return;
        const float aC = timeCoef (1.0f, sr), rC = timeCoef (40.0f, sr), sC = timeCoef (2.0f, sr);
        for (int i = 0; i < n; ++i)
        {
            const float bl = bp[0].process (L[i]), br = bp[1].process (R[i]);
            const float lvl = std::max (std::abs (bl), std::abs (br));
            env = lvl > env ? lvl + aC * (env - lvl) : lvl + rC * (env - lvl);
            const float over = gainToDb (env) - thrDb;
            const float target = over > 0 ? -over * 0.8f : 0.0f;
            gr = target + sC * (gr - target);
            const float g = dbToGain (gr);
            L[i] -= bl * (1.0f - g);
            R[i] -= br * (1.0f - g);
        }
    }
    double sr = 44100; Biquad bp[2]; float env = 0, gr = 0, thrDb = -20; bool active = true;
};

//==============================================================================
struct Saturator
{
    void set (float amount01) { amt = amount01; g = 1.0f + 5.0f * amount01 * amount01; comp = std::pow (g, -0.6f); }
    void process (float* L, float* R, int n) const
    {
        if (amt < 0.001f) return;
        for (int i = 0; i < n; ++i) { L[i] = std::tanh (g * L[i]) * comp; R[i] = std::tanh (g * R[i]) * comp; }
    }
    float amt = 0, g = 1, comp = 1;
};

//==============================================================================
// Two short modulated delays panned hard left / right. Only the part above ~180 Hz is doubled,
// so the 808 and the body of the voice stay mono.
struct Doubler
{
    void prepare (double s)
    {
        sr = s; dl.prepare ((int) (0.08 * s)); dl.reset(); lp = 0; ph1 = 0; ph2 = 0.37f;
        hpCoef = 1.0f - std::exp (-2.0f * kPi * 180.0f / (float) s);
    }
    void set (float amount01, float spreadMs) { amt = amount01 * 0.7f; spread = spreadMs; }
    void process (float* L, float* R, int n)
    {
        if (amt < 0.001f) { for (int i = 0; i < n; ++i) { dl.push (0.0f); } return; }
        const float inc1 = 0.35f / (float) sr, inc2 = 0.43f / (float) sr;
        const float tL = spread * 0.8f * 0.001f * (float) sr, tR = spread * 1.15f * 0.001f * (float) sr, depth = 0.0006f * (float) sr;
        for (int i = 0; i < n; ++i)
        {
            const float m = 0.5f * (L[i] + R[i]);
            lp += hpCoef * (m - lp);
            dl.push (m - lp);
            ph1 += inc1; if (ph1 > 1) ph1 -= 1;
            ph2 += inc2; if (ph2 > 1) ph2 -= 1;
            L[i] += amt * dl.read (tL + depth * std::sin (2 * kPi * ph1));
            R[i] += amt * dl.read (tR + depth * std::sin (2 * kPi * ph2));
        }
    }
    double sr = 44100; DelayLine dl; float lp = 0, ph1 = 0, ph2 = 0, hpCoef = 0.02f, amt = 0, spread = 20;
};

//==============================================================================
struct PingPongDelay
{
    void prepare (double s)
    {
        sr = s; dlL.prepare ((int) (2.5 * s)); dlR.prepare ((int) (2.5 * s)); dlL.reset(); dlR.reset();
        for (auto& b : lp) b.reset();
        for (auto& b : hp) { b.setHighPass (160.0f, 0.707f, s); b.reset(); }
        cur = 0.3f * (float) s;
    }
    void set (float mix01, float seconds, float feedback01, float toneHz)
    {
        mix = mix01; target = juce::jlimit (0.02f, 2.4f, seconds) * (float) sr; fb = feedback01;
        lp[0].setLowPass (toneHz, 0.707f, sr); lp[1] = lp[0]; lp[1].reset();
    }
    void process (float* L, float* R, int n)
    {
        const float slew = 0.0006f;
        for (int i = 0; i < n; ++i)
        {
            cur += (target - cur) * slew;
            const float in = 0.5f * (L[i] + R[i]);
            const float wl = lp[0].process (hp[0].process (dlL.read (cur)));
            const float wr = lp[1].process (hp[1].process (dlR.read (cur)));
            dlL.push (in + softClip (fb * wr));
            dlR.push (softClip (fb * wl));
            L[i] += mix * wl;
            R[i] += mix * wr;
        }
    }
    static float softClip (float x) { return x / (1.0f + std::abs (x)); }
    double sr = 44100; DelayLine dlL, dlR; Biquad lp[2], hp[2]; float mix = 0, target = 13000, cur = 13000, fb = 0.3f;
};

//==============================================================================
struct ReverbFx
{
    void prepare (double s, int maxBlock)
    {
        sr = s; rev.setSampleRate (s); rev.reset();
        preL.prepare ((int) (0.2 * s)); preR.prepare ((int) (0.2 * s)); preL.reset(); preR.reset();
        for (int c = 0; c < 2; ++c) { hp[c].setHighPass (220.0f, 0.707f, s); lp[c].setLowPass (7000.0f, 0.707f, s); hp[c].reset(); lp[c].reset(); }
        wl.assign ((size_t) std::max (maxBlock, 64), 0.0f);
        wr = wl;
    }
    void set (float mix01, float size01, float damp01, float preMs)
    {
        mix = mix01 * 1.4f;
        juce::Reverb::Parameters p;
        p.roomSize = 0.45f + 0.5f * size01;
        p.damping = damp01;
        p.wetLevel = 0.33f; p.dryLevel = 0.0f; p.width = 1.0f; p.freezeMode = 0.0f;
        rev.setParameters (p);
        preSamples = preMs * 0.001f * (float) sr;
    }
    void process (float* L, float* R, int n)
    {
        int done = 0;
        const int chunk = (int) wl.size();
        while (done < n)
        {
            const int m = std::min (chunk, n - done);
            for (int i = 0; i < m; ++i)
            {
                const float in = 0.5f * (L[done + i] + R[done + i]);
                preL.push (in); preR.push (in);
                wl[(size_t) i] = preL.read (preSamples);
                wr[(size_t) i] = preR.read (preSamples);
            }
            rev.processStereo (wl.data(), wr.data(), m);
            for (int i = 0; i < m; ++i)
            {
                L[done + i] += mix * lp[0].process (hp[0].process (wl[(size_t) i]));
                R[done + i] += mix * lp[1].process (hp[1].process (wr[(size_t) i]));
            }
            done += m;
        }
    }
    double sr = 44100; juce::Reverb rev; DelayLine preL, preR; Biquad hp[2], lp[2];
    std::vector<float> wl, wr; float mix = 0, preSamples = 0;
};

//==============================================================================
// Brickwall lookahead limiter. The output never exceeds the ceiling.
struct Limiter
{
    void prepare (double s)
    {
        sr = s; la = std::max (8, (int) (0.0015 * s));
        dlL.prepare (la + 4); dlR.prepare (la + 4); dlL.reset(); dlR.reset();
        need.assign ((size_t) la, 1.0f); mins.assign ((size_t) la, 1.0f);
        pos = 0; sum = (float) la; gPrev = 1;
    }
    int latencySamples() const { return la - 1; }
    void set (float pushDb, float ceilDb, bool enabled)
    {
        push = enabled ? dbToGain (pushDb) : 1.0f;
        ceil = enabled ? dbToGain (ceilDb) : 1.0e9f;
    }
    void process (float* L, float* R, int n)
    {
        const float rC = timeCoef (80.0f, sr);
        for (int i = 0; i < n; ++i)
        {
            const float l = L[i] * push, r = R[i] * push;
            const float peak = std::max (std::abs (l), std::abs (r));
            const float g = peak > ceil ? ceil / peak : 1.0f;

            need[(size_t) pos] = g;
            float mn = 1.0f;
            for (int k = 0; k < la; ++k) mn = std::min (mn, need[(size_t) k]);   // min over the lookahead window
            sum += mn - mins[(size_t) pos];
            mins[(size_t) pos] = mn;
            pos = (pos + 1) % la;

            float s = std::min (1.0f, sum / (float) la);
            const float out = s < gPrev ? s : s + rC * (gPrev - s);
            gPrev = out;

            dlL.push (l); dlR.push (r);
            L[i] = dlL.readInt (la - 1) * out;
            R[i] = dlR.readInt (la - 1) * out;
        }
        if (++refresh >= 64) { refresh = 0; sum = 0; for (float v : mins) sum += v; }   // stop float drift
    }
    double sr = 44100; int la = 66, pos = 0, refresh = 0; DelayLine dlL, dlR;
    std::vector<float> need, mins; float sum = 66, gPrev = 1, push = 1, ceil = 0.89f;
};
}
