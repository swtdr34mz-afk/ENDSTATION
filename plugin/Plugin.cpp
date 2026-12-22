/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (ENDSTATION) */
/* ENDSTATION: the last thing on a mix. A clipper takes the shortest peaks, then a limiter that looks ahead: it knows the
 * smallest gain of the next few milliseconds and glides there, so nothing ever passes the ceiling. The detector works at
 * four times the rate (peaks between the samples count too). Loudness as in EBU R128: K weighting, gated. */
#include "FxCore.h"
using namespace fx;

enum { GAIN, CLIP, CEILING, RELEASE, LOOK, LINK, DITHER };
static const char *const kDither[] = {"OFF", "24 BIT", "16 BIT"};
const Spec &fxSpec()
{
    static const Spec s{
        "ENDSTATION", "ENDSTATION", "endstation", "LIMITER + CLIPPER", 0xffffa726u, 3, Lay::L1,
        {{"gain", "Gain", 0, 24, 0, Unit::Db},
         {"clip", "Clip", 0, 1, 0.25f},
         {"ceiling", "Ceiling", -12, 0, -1, Unit::Db},
         {"release", "Release", 10, 1000, 120, Unit::Ms, 120},
         {"look", "Lookahead", 0.5f, 5, 2, Unit::Ms},
         {"link", "Link", 0, 1, 1},
         {"dither", "Dither", 0, 2, 0, Unit::Choice, 0, kDither}},
        -1, "", {GAIN, CLIP, CEILING, RELEASE, LINK}, {GAIN, CLIP, CEILING, RELEASE, LOOK, LINK, DITHER},
        {{"INIT", {}},
         {"STREAMING", {{GAIN, 4}, {CLIP, 0.2f}, {CEILING, -1}, {RELEASE, 180}, {LOOK, 3}}},
         {"CLUB", {{GAIN, 8}, {CLIP, 0.55f}, {CEILING, -0.3f}, {RELEASE, 70}, {LINK, 0.8f}}},
         {"JUST THE SAFETY", {{GAIN, 0}, {CLIP, 0}, {CEILING, -1}, {RELEASE, 250}, {LOOK, 5}}}}};
    return s;
}
namespace
{
/* the smallest value of the last n samples */
struct SlidingMin {
    std::vector<std::pair<long, float>> q; size_t head = 0, tail = 0; long t = 0;
    void prepare(int most) { q.assign((size_t)most + 2, {0, 1.0f}); reset(); }
    void reset() { head = tail = 0; t = 0; }
    float operator()(float v, int n)
    {
        const size_t N = q.size();
        while (tail != head && q[(tail + N - 1) % N].second >= v) tail = (tail + N - 1) % N;
        q[tail] = {t, v}; tail = (tail + 1) % N;
        while (q[head].first <= t - n) head = (head + 1) % N;
        t++;
        return q[head].second;
    }
};
struct Box {                            /* the mean of the last n samples */
    std::vector<double> b; double sum = 0; size_t at = 0; int n = 0;
    void prepare(int most) { b.assign((size_t)most + 1, 1.0); set(most); }
    void set(int k) { n = k; std::fill(b.begin(), b.end(), 1.0); sum = n; at = 0; }
    float operator()(float v) { sum += (double)v - b[at]; b[at] = v; at = at + 1 >= (size_t)n ? 0 : at + 1; return (float)(sum / n); }
};
struct Loudness {
    Biquad k1[2], k2[2]; double sr = 48000, acc = 0; int count = 0, hop = 4800;
    float blocks[4] = {}; int nb = 0; std::array<unsigned, 800> hist{}; float momentary = -70, integrated = -70;
    void prepare(double r) { sr = r; hop = (int)(sr * 0.1); for (int c = 0; c < 2; c++) { 
            /* (the two filters of ITU-R BS.1770, worked out for any sample rate) */
            double K = std::tan(3.141592653589793 * 1681.974450955533 / sr), Q = 0.7071752369554196, V = std::pow(10.0, 3.999843853973347 / 20), B = std::pow(V, 0.4996667741545416);
            k1[c].set(V + B * K / Q + K * K, 2 * (K * K - V), V - B * K / Q + K * K, 1 + K / Q + K * K, 2 * (K * K - 1), 1 - K / Q + K * K);
            K = std::tan(3.141592653589793 * 38.13547087602444 / sr); Q = 0.5003270373238773;
            const double a = 1 + K / Q + K * K;
            k2[c].set(a, -2 * a, a, a, 2 * (K * K - 1), 1 - K / Q + K * K);
         } reset(); }
    void reset() { for (int c = 0; c < 2; c++) { k1[c].reset(); k2[c].reset(); } acc = 0; count = nb = 0; hist.fill(0); momentary = integrated = -70; std::fill(blocks, blocks + 4, 0.0f); }
    void add(float l, float r)
    {
        const float a = k2[0](k1[0](l)), b = k2[1](k1[1](r)); acc += (double)a * a + (double)b * b;
        if (++count < hop) return;
        blocks[nb++ & 3] = (float)(acc / hop); acc = 0; count = 0;
        if (nb < 4) return;
        momentary = std::max(-70.0f, -0.691f + 10 * std::log10((blocks[0] + blocks[1] + blocks[2] + blocks[3]) / 4 + 1e-10f));
        if (momentary > -69.9f) hist[(size_t)clamp((momentary + 70) * 10, 0, 799)]++;
        /* the gates: -70 LUFS, then 10 LU below the mean of what is left */
        double s = 0, n = 0; const auto pw = [](size_t i) { return std::pow(10.0, ((double)i / 10 - 70 + 0.05 + 0.691) / 10); };
        for (size_t i = 0; i < 800; i++) { s += hist[i] * pw(i); n += hist[i]; }
        if (n <= 0) return;
        const double gate = -0.691 + 10 * std::log10(s / n) - 10; s = n = 0;
        for (size_t i = 0; i < 800; i++) if ((double)i / 10 - 70 > gate) { s += hist[i] * pw(i); n += hist[i]; }
        if (n > 0) integrated = (float)(-0.691 + 10 * std::log10(s / n));
    }
};
struct Last : Engine {
    double sr = 48000; int most = 240, look = -1;
    Over4 clip[2], tpOut[2]; SlidingMin mn[2]; Box b1[2], b2[2]; Delay late[2]; float rel[2] = {1, 1};
    std::array<Over4, 2> tp; Smooth sG, sC, sCe; Loudness lu; unsigned rng = 22222; float tpHold = 0;
    int latency() const override { return 2 * Over4::latency + most; }
    float top() const override { return 1.0f; }
    void prepare(double r, int) override
    {
        sr = r; most = (int)std::ceil(sr * 0.005); look = -1; lu.prepare(sr);
        for (int c = 0; c < 2; c++) { mn[c].prepare(most + 40); b1[c].prepare(most); b2[c].prepare(most); late[c].prepare(Over4::latency + most); }
        for (auto *s : {&sG, &sC, &sCe}) s->prepare(sr, 30);
        reset();
    }
    void reset() override { for (int c = 0; c < 2; c++) { clip[c].reset(); tp[(size_t)c].reset(); tpOut[c].reset(); mn[c].reset(); late[c].reset(); rel[c] = 1; } look = -1; tpHold = 0; lu.reset(); for (auto *s : {&sG, &sC, &sCe}) s->first = true; }
    float noise() { rng = rng * 1664525u + 1013904223u; return (float)(rng >> 8) / 16777216.0f - 0.5f; }
    void process(float *L, float *R, int n, const float *p, const Host &) override
    {
        const int want = std::max(8, std::min(most, (int)(p[LOOK] * 0.001 * sr)));
        if (want != look) { look = want; for (int c = 0; c < 2; c++) { b1[c].set(look / 2 + 1); b2[c].set(look - look / 2); rel[c] = std::min(rel[c], 1.0f); } }
        const float kR = coef(p[RELEASE], sr), link = p[LINK];
        const int dit = (int)(p[DITHER] + 0.5f); const float step = dit == 1 ? 1 / 8388608.0f : 1 / 32768.0f;
        float gMin = 1, tpMax = 0, clipped = 0;
        for (int i = 0; i < n; i++) {
            const float g = db2lin(sG(p[GAIN])), c = sC(p[CLIP]), ce = db2lin(sCe(p[CEILING]) - 0.08f);
            /* the clipper's ceiling lies above the limiter's: at CLIP 100 % on it, at 0 % out of reach */
            const bool on = c > 0.004f; const float cc = ce * db2lin(6 * (1 - c)), kn = cc * 0.7f;
            float x[2] = {L[i] * g, R[i] * g}, tpk[2], y[2], need[2];
            for (int ch = 0; ch < 2; ch++) {
                x[ch] = clip[ch](x[ch], [&](float v) { const float q = std::fabs(v); if (!on || q <= kn) return v; clipped = std::max(clipped, q / cc); const float o = kn + (cc - kn) * std::tanh((q - kn) / (cc - kn)); return v < 0 ? -o : o; });
                float t = std::fabs(x[ch]); tp[(size_t)ch](x[ch], [&](float v) { t = std::max(t, std::fabs(v)); return v; }); tpk[ch] = t;
                y[ch] = late[ch](x[ch]);
            }
            const float both = std::max(tpk[0], tpk[1]);
            for (int ch = 0; ch < 2; ch++) { const float t = fx::mix(tpk[ch], both, link); need[ch] = t > ce ? ce / t : 1.0f; }
            for (int ch = 0; ch < 2; ch++) {
                /* the smallest gain needed from here to the end of the look-ahead (28 samples more: the detector between the samples is that late), its release, then
                   two means over the look-ahead: a glide that arrives in time */
                const float mnv = mn[ch](need[ch], look + 34);
                rel[ch] = mnv < rel[ch] ? mnv : mnv + kR * (rel[ch] - mnv);
                /* (what the shorter look-ahead does not use is waited out) */
                const float gl = b2[ch](b1[ch](wait(ch, rel[ch])));
                gMin = std::min(gMin, gl);
                y[ch] = clamp(y[ch] * gl, -ce, ce);
                float t = 0; tpOut[ch](y[ch], [&](float v) { t = std::max(t, std::fabs(v)); return v; }); tpMax = std::max(tpMax, t);
                if (dit) y[ch] = std::floor((y[ch] + (noise() + noise()) * step) / step + 0.5f) * step;
            }
            lu.add(y[0], y[1]);
            L[i] = y[0]; R[i] = y[1];
        }
        tpHold = std::max(tpMax, tpHold * std::exp(-(float)n / (float)(sr * 3)));
        m[0] = -lin2db(gMin); m[1] = lu.momentary; m[2] = lu.integrated; m[3] = lin2db(tpHold); m[4] = clipped;
    }
    /* the gain, delayed so that detector + glide always end exactly at the late signal */
    std::array<std::vector<float>, 2> line{std::vector<float>(4096, 1.0f), std::vector<float>(4096, 1.0f)}; std::array<unsigned, 2> lp{};
    float wait(int ch, float v)
    {
        const int d = most - look - 2; auto &b = line[(size_t)ch]; auto &w = lp[(size_t)ch];
        b[w & 4095] = v; const float o = b[(w - (unsigned)std::max(0, d)) & 4095]; w++; return o;
    }
};
} // namespace
std::unique_ptr<Engine> fxMakeEngine() { return std::make_unique<Last>(); }
