/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (ENDSTATION) */
/* A departure board: the loudness in falling letters, below it the line to the last stop. The train is the level, the buffer at the end is the ceiling. */
#include "FxCanvas.h"
using juce::Colour;

namespace
{
struct Pic : FxDisplay {
    float lufs = -70, tp = -100, mom = -70, gr = 0, pos = 0, shown = -1; int still = 0; double next = 0; juce::String a = "-----", b = "---- DBTP";
    static float where(float v) { const float at[] = {-18, -12, -9, -6, -3, -2, -1, 0}; if (v <= -30) return -0.35f; if (v <= -18) return -0.35f + 0.35f * (v + 30) / 12; for (int i = 0; i < 7; i++) if (v <= at[i + 1]) return ((float)i + (v - at[i]) / (at[i + 1] - at[i])) / 7; return 1; }
    static juce::String num(float v) { return v < -60 ? juce::String(" --.-") : juce::String(v, 1).paddedLeft(' ', 5); }
    float turn = 0;
    bool advance(const fx::View &v) override
    {
        gr += (v.meter(0) - gr) * (v.meter(0) > gr ? 0.7f : 0.15f);
        const float peak = v.meter(3) == 0 && v.meter(1) == 0 ? -100.0f : v.meter(3), w = where(peak); pos += (w - pos) * 0.2f;
        if (v.time > next) { next = v.time + 0.4; const auto x = num(v.meter(2) == 0 ? -70.0f : v.meter(2)), y = num(peak) + " DBTP"; if (x != a || y != b) { a = x; b = y; turn = 1; } }
        turn *= 0.6f; const float s = gr + pos * 60 + (float)(a.hashCode() % 997) + turn; still = std::abs(s - shown) < 0.01f ? still + 1 : 0; shown = s; return still < 3;
    }
    void draw(const fx::View &v, const fx::Layer &layer) override
    {
        const Colour ivory(0xffede8d9);
        const auto flap = [](fx::Canvas &c, juce::juce_wchar ch, float x, float y, float w, float h, Colour col) {
            juce::ColourGradient g(Colour(0xff1f1f20), 0, y, Colour(0xff101011), 0, y + h, false); g.addColour(0.49, Colour(0xff141415)); g.addColour(0.51, Colour(0xff1c1c1d)); c.g.setGradientFill(g); c.g.fillRoundedRectangle(x, y, w, h, 1);
            if (ch != ' ') c.text(juce::String::charToString(ch), x + w * 0.5f, y + h * 0.82f, h * 1.12f, col, 0.5f, true);
            c.rect(x, y + h * 0.5f - 0.28f, w, 0.56f, Colour(0xe6000000)); c.rect(x, y + h * 0.5f + 0.3f, w, 0.22f, juce::Colours::white.withAlpha(0.07f)); };
        const auto row = [&](fx::Canvas &c, const juce::String &s, float x, float y, float w, float h, Colour col) { for (int i = 0; i < s.length(); i++) flap(c, s[i], x + (float)i * (w + 1.4f), y, w, h, col); };
        layer([](fx::Canvas &c) { c.rect(0, 0, c.A, 100, Colour(0xff060607)); }, 0);
        layer([&](fx::Canvas &c) { row(c, a, 9, 16, 17, 31, c.a); row(c, "LUFS", 9 + 5 * 18.4f + 5, 16, 17, 31, ivory); const float x = c.A - 9 - 10 * 13.4f + 1.4f; row(c, " TRUE PEAK", x, 8, 12, 17.5f, ivory); row(c, b, x, 28, 12, 17.5f, c.a); }, 0.12f);
        layer([](fx::Canvas &c) { c.text("INTEGRATED", 9, 12, 6.4f, c.a, 0, true); }, 0.3f);
        const float y = 67;
        layer([&](fx::Canvas &c) {
            const float x0 = 11, x1 = c.A - 24; c.line(x0, y, x1, y, 2.6f, c.a); const char *t[] = {"-18", "-12", "-9", "-6", "-3", "-2", "-1"};
            for (int i = 0; i < 7; i++) { const float x = x0 + (x1 - x0) * (float)i / 7; c.dot(x, y, 3.5f, i < 4 ? juce::Colours::white : c.a); c.dot(x, y, 2.4f, Colour(0xff050506)); c.text(t[i], x, y + 13, 7.6f, ivory, 0.5f, true); }
        }, 0.3f);
        layer([&](fx::Canvas &c) {
            const float x0 = 11, x1 = c.A - 24, tx = x0 + (x1 - x0) * pos; c.g.saveState(); c.g.reduceClipRegion(0, 0, (int)x1 + 4, 100);
            for (int k = 0; k < 4; k++) { const float X = tx - (float)k * 31; if (X < -2) break; c.g.setColour(Colour(0xffdbd9cc)); c.g.fillRoundedRectangle(X - 29, y - 9.5f, 28, 11, k == 0 ? 2.6f : 1.0f); c.rect(X - 29, y - 2.3f, 28, 1.6f, c.a); for (int q = 0; q < 4; q++) c.rect(X - 27 + (float)q * 6.4f, y - 7.7f, 4.8f, 4, Colour(0xff121214)); }
            c.g.restoreState();
        }, 0);
        layer([&](fx::Canvas &c) {   /* the buffer */
            const float X = c.A - 17; c.g.saveState(); c.g.reduceClipRegion(juce::Rectangle<float>(X, y - 15, 9, 23).toNearestInt());
            for (int k = 0; k < 5; k++) { juce::Path p; const float o = (float)k * 8; p.startNewSubPath(X - 10, y - 15 + o); p.lineTo(X + 19, y - 29 + o); p.lineTo(X + 19, y - 25 + o); p.lineTo(X - 10, y - 11 + o); p.closeSubPath(); c.fill(p, c.a); }
            c.g.restoreState(); c.g.setColour(c.a); c.g.drawRect(juce::Rectangle<float>(X, y - 15, 9, 23), 0.8f); c.rect(X - 3.4f, y - 6, 3.4f, 5, Colour(0xff808080));
        }, 0.4f);
        layer([&](fx::Canvas &c) { c.text("GAIN REDUCTION " + juce::String(gr < 0.05f ? 0.0f : gr, 1) + " dB", 13, 95, 6.4f, c.a); c.text("NO SERVICE BEYOND " + juce::String(v.value(2), 1) + " dBTP", c.A - 9, 95, 6.4f, c.a, 1); }, 0.3f);
    }
};
} // namespace
std::unique_ptr<FxDisplay> fxMakeDisplay() { return std::make_unique<Pic>(); }
