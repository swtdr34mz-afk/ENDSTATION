/* the tooltips and the short offline manual */
#pragma once
#include "SwtdHelp.h"
static const swtd::TipText kTips[] = {
    { "GAIN", u8"How hard the mix is pushed against the ceiling." },
    { "CLIP", u8"A clipper before the limiter: takes the shortest peaks, so the limiter has less to do." },
    { "CEILING", u8"Nothing goes above this, not even between the samples." },
    { "RELEASE", u8"How fast the limiter lets go." },
    { "LOOKAHEAD", u8"How early it sees a peak coming. More: smoother." },
    { "LINK", u8"100 %: both sides together, the picture stays. Less: each side on its own, louder." },
    { "DITHER", u8"For the final bounce to 16 or 24 bit. Off while mixing." },
    { "DISPLAY", u8"Loudness (integrated), true peak, and the train on its way to the last stop." },
    { "PRESET", u8"Click: the list, save and folder. The arrows: the one before, the next." },
    { "PRO", u8"Every control. The same sound, only more knobs." },
};
static const swtd::ManLine kManual[] = {
    { 'P', u8"The last plugin on the mix: a clipper, a true peak limiter and a loudness meter.", u8"" },
    { 'H', u8"Loud in 10 seconds", u8"" },
    { 'R', u8"STEP 1", u8"Load it last on the master (maker swtdr34mz)." },
    { 'R', u8"STEP 2", u8"Turn GAIN up until it is loud enough." },
    { 'R', u8"STEP 3", u8"Watch the gain reduction: 2 to 4 dB is healthy." },
    { 'H', u8"The board", u8"" },
    { 'P', u8"INTEGRATED is the loudness of everything played so far (EBU R128). It starts again when the plugin is reset, for example when playback restarts in some hosts.", u8"" },
    { 'H', u8"Good to know", u8"" },
    { 'P', u8"Right-click a knob for MIDI Learn. Double-click: back to the default. Cmd/Ctrl-click: type a value. Shift while turning: fine.", u8"" },
    { 0, nullptr, nullptr },
};
