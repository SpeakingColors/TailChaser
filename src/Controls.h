// Every control: range, how it reads, and what its info bubble says.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
namespace ctl
{
using juce::String; using juce::StringArray;
struct Def { const char *id, *name; float min, max, def; bool log; const char *unit, *tip; };
inline const std::vector<Def>& all()
{
    static const std::vector<Def> d {
        { "x1", "X1", 60, 1000, 250, true, " Hz", "Where the lowest band ends. Each band follows its own tails, so a long bass note is not cut just because the reverb above it is." }, { "x2", "X2", 600, 6000, 3000, true, " Hz", "Border between the middle bands." }, { "x3", "X3", 3000, 14000, 8000, true, " Hz", "Border between the upper bands." },
        { "tailStart", "Tail start", 6, 40, 18, false, " dB", "How far below a hit's peak the body ends and the tail starts. Lower: the tail starts earlier and more is cut. Higher: only the quiet end is touched." },
        { "sens", "Hit sens", 3, 15, 6, false, " dB", "How much louder a sound must jump to count as a new hit. Lower finds soft hits; higher ignores small bumps." }, { "guard", "Guard", 0, 100, 50, false, " %", "Protects held sounds. A quiet part is only a tail if the level really keeps falling. Raise it if pads or long notes get cut; lower it to cut slow tails." },
        { "echo", "Echo", 0, 24, 8, false, " dB", "Removes delay repeats. A new sound counts as an echo only if it is this many dB under the last hit and sounds like it. A different sound, like a hi-hat after a snare, is always kept. 0 is off, then repeats count as hits." },
        { "echoTime", "Echo time", 0, 1500, 0, false, " ms", "Delay time of the echoes. Auto finds it from the repeats. Set it to your delay time, or a note value with Sync on, to be sure." },
        { "floor", "Floor", -90, -30, -70, false, " dB", "Silence in: anything quieter than this is cut too, tail or not (noise, bleed, room). The lowest setting is off. You can also drag the dashed line in the dB view." }, { "protect", "Protect", 0, 50, 12, false, " ms", "After a hit, no tail may start for this long. Keeps the body of the hit safe." },
        { "keep", "Keep", 0, 1500, 60, false, " ms", "How long the tail stays untouched after it starts, before the fade begins. More Keep gives a natural, longer ring." }, { "fade", "Fade", 5, 2000, 150, true, " ms", "How long the fade down takes. Short is gated and tight. Long is smooth and natural." },
        { "depth", "Depth", 0, 96, 60, false, " dB", "The most a tail can be turned down. 60 dB is almost silence; 12 dB only tucks the tail back. 0 leaves the sound untouched." }, { "curve", "Curve", -100, 100, 0, false, " %", "Shape of the fade. Plus: most of the drop happens early. Minus: the tail holds on, then drops." },
        { "open", "Open", 3, 30, 4, false, " ms", "How fast the sound opens again before the next hit. The plugin knows the next hit is coming, so the hit itself is never cut." }, { "smooth", "Smooth", 0, 6, 3, false, " ms", "Rounds the corners of every cut so fast cuts do not click. 0 is off." },
        { "center", "Center", 0, 100, 100, false, " %", "How much of the cut hits the middle of the stereo picture. Reverb lives mostly at the sides: lower Center keeps the dry middle natural while the wide tail is still cleared. At 0 % only the sides are cut." }, { "mix", "Mix", 0, 100, 100, false, " %", "Blend of cleaned and original sound. 0 is exactly the original." },
        { "amt1", "Band 1", 0, 100, 100, false, " %", "How much of Depth the lowest band gets. Turn it down to leave its tails natural." }, { "amt2", "Band 2", 0, 100, 100, false, " %", "How much of Depth the second band gets." }, { "amt3", "Band 3", 0, 100, 100, false, " %", "How much of Depth the third band gets." }, { "amt4", "Band 4", 0, 100, 100, false, " %", "How much of Depth the top band gets." } };
    return d;
}
inline const Def& of(const String& id) { for (auto& d : all()) if (id == d.id) return d; jassertfalse; return all()[0]; }
inline String show(const Def& d, float v) { const String id(d.id); if (id == "echoTime" && v < 1) return "Auto"; if (id == "echo" && v <= .05f) return "off"; if (id == "floor" && v <= -89.5f) return "off"; const bool fine = d.max - d.min <= 30 && v != std::round(v); return (fine ? String(v, 1) : String(juce::roundToInt(v))) + d.unit; }
struct Note { const char* n; double beats; };
inline const std::array<Note, 12>& notes() { static const std::array<Note, 12> n { { { "1/64", 1 / 16. }, { "1/32", 1 / 8. }, { "1/16T", 1 / 6. }, { "1/16", .25 }, { "1/8T", 1 / 3. }, { "1/16D", .375 }, { "1/8", .5 }, { "1/4T", 2 / 3. }, { "1/8D", .75 }, { "1/4", 1 }, { "1/2", 2 }, { "1 bar", 4 } } }; return n; }
inline StringArray noteNames(bool automatic) { StringArray s; if (automatic) s.add("Auto"); for (auto& n : notes()) s.add(n.n); return s; }
}
