#include "fxtest.h"
static float meter(std::vector<float> v, double dB, double hz, int which, double sec = 3) { auto e = fxMakeEngine(); e->prepare(48000, 256); run(v, sine(48000, sec, hz, dB), 48000, 256, e.get()); return e->m[(size_t)which]; }
enum { GAIN, CLIP, CEILING, RELEASE, LOOK, LINK, DITHER };
void pluginTests()
{
    /* nothing passes the ceiling, not even between the samples: loud drums, a tone at a quarter of the rate, noise */
    std::mt19937 g(5); std::uniform_real_distribution<float> u(-1, 1);
    Take noise; for (int i = 0; i < 96000; i++) { noise.L.push_back(u(g)); noise.R.push_back(u(g)); }
    Take quarter; for (int i = 0; i < 96000; i++) quarter.L.push_back((float)std::sin(1.5707963267948966 * i + 0.785398)); quarter.R = quarter.L;
    for (float look : {0.5f, 2.0f, 5.0f}) for (float cl : {0.0f, 1.0f}) for (float link : {0.0f, 1.0f}) {
        auto v = values(); v[GAIN] = 14; v[CLIP] = cl; v[LOOK] = look; v[LINK] = link; v[RELEASE] = 10; int k = 0;
        for (auto &in : {drums(48000, 2), quarter, noise}) {
            auto o = run(v, in, 48000); float sp = 0, tp = 0; fx::Over4 os; for (size_t i = 0; i < o.L.size(); i++) { sp = std::max(sp, std::max(std::fabs(o.L[i]), std::fabs(o.R[i]))); os(o.L[i], [&](float x) { if (i > 100) tp = std::max(tp, std::fabs(x)); return x; }); }
            CHECK(fx::lin2db(sp) < -0.99f, "look %.1f clip %.0f link %.0f signal %d: %.2f dBFS", (double)look, (double)cl, (double)link, k, (double)fx::lin2db(sp)); CHECK(fx::lin2db(tp) < (k == 2 ? 0.2f : -0.80f), "look %.1f clip %.0f signal %d: true peak %.2f", (double)look, (double)cl, k, (double)fx::lin2db(tp)); k++; } }
    /* the glide arrives in time: no sample had to be cut hard (a lone hit keeps its shape) */
    { auto v = values(); v[CLIP] = 0; v[CEILING] = 0; Take t = sine(48000, 1, 300, -20); for (int i = 24000; i < 24160; i++) t.L[(size_t)i] = t.R[(size_t)i] *= 20; auto e = fxMakeEngine(); e->prepare(48000, 64); auto o = run(v, t, 48000, 64, e.get()); const int d = e->latency(); double w = 0; for (int i = 24000; i < 24160; i++) { const float a = t.L[(size_t)i]; const float r = o.L[(size_t)(i + d)] / (std::fabs(a) > 0.3f ? a : 1e9f); if (std::fabs(a) > 0.3f) w = std::max(w, (double)std::fabs(r - 0.4954f)); } std::printf("  a lone hit: gain off by %.3f at most\n", w); CHECK(w < 0.03, "the limiter bends the hit"); }
    /* below the ceiling nothing happens */
    { auto v = values(); v[CLIP] = 0; auto in = sine(48000, 1, 700, -10); auto e = fxMakeEngine(); e->prepare(48000, 256); auto o = run(v, in, 48000, 256, e.get()); double d = 0; for (size_t i = 5000; i < in.L.size(); i++) d = std::max(d, (double)std::fabs(o.L[i] - in.L[i - (size_t)e->latency()])); CHECK(d < 0.002, "not transparent (%.4f)", d); }
    /* the meter: EBU Tech 3341, a stereo tone of 1 kHz at -23 dBFS reads -23 LUFS; the gate forgets quiet parts */
    { auto v = values(); v[CLIP] = 0; auto e = fxMakeEngine(); e->prepare(48000, 480); run(v, sine(48000, 10, 1000, -36), 48000, 480, e.get()); run(v, sine(48000, 30, 1000, -23), 48000, 480, e.get()); std::printf("  loudness %.2f LUFS (momentary %.2f)\n", (double)e->m[2], (double)e->m[1]); CHECK(std::fabs(e->m[2] + 23) < 0.15f && std::fabs(e->m[1] + 23) < 0.15f, "the meter reads wrong"); }
}
