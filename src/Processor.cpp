#include "Processor.h"
#include "Controls.h"
#include "Editor.h"
using juce::String;

juce::AudioProcessorValueTreeState::ParameterLayout TailProcessor::layout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l; using C = juce::AudioParameterChoice; using B = juce::AudioParameterBool; auto id = [](const char* s) { return juce::ParameterID { s, 1 }; };
    for (auto& d : ctl::all()) { const auto* q = &d; juce::NormalisableRange<float> r = d.log ? juce::NormalisableRange<float>(d.min, d.max, [](float a, float b, float n) { return a * std::pow(b / a, n); }, [](float a, float b, float v) { return juce::jlimit(0.f, 1.f, std::log(v / a) / std::log(b / a)); }, [](float a, float b, float v) { return juce::jlimit(a, b, std::round(v)); }) : juce::NormalisableRange<float>(d.min, d.max, d.max - d.min <= 30 ? .1f : 1.f); l.add(std::make_unique<juce::AudioParameterFloat>(id(d.id), d.name, r, d.def, juce::AudioParameterFloatAttributes().withStringFromValueFunction([q](float v, int) { return ctl::show(*q, v); }))); }
    l.add(std::make_unique<C>(id("bands"), "Bands", juce::StringArray { "1", "2", "3", "4" }, 2)); l.add(std::make_unique<B>(id("sync"), "Sync", false)); l.add(std::make_unique<C>(id("keepN"), "Keep note", ctl::noteNames(false), 3)); l.add(std::make_unique<C>(id("fadeN"), "Fade note", ctl::noteNames(false), 6)); l.add(std::make_unique<C>(id("echoTimeN"), "Echo note", ctl::noteNames(true), 0));
    l.add(std::make_unique<C>(id("listen"), "Listen", juce::StringArray { "Original", "Cleaned", "Removed" }, 1)); l.add(std::make_unique<B>(id("bypass"), "Bypass", false)); return l;
}
const juce::StringArray& TailProcessor::keys() { static const juce::StringArray k = [] { juce::StringArray s; for (auto& d : ctl::all()) s.add(d.id); s.addArray({ "bands", "sync", "keepN", "fadeN", "echoTimeN" }); return s; }(); return k; }
static std::vector<kit::Presets::P> factory()
{
    auto p = [](const char* n, std::map<String, float> v) { kit::Presets::P x; x.name = n; for (auto& d : ctl::all()) x.v[d.id] = d.def; x.v["bands"] = 2; x.v["sync"] = 0; x.v["keepN"] = 3; x.v["fadeN"] = 6; x.v["echoTimeN"] = 0; for (auto& [k, f] : v) x.v[k] = f; return x; };
    return { p("Default Tidy", {}), p("Tight Drums", { { "bands", 0 }, { "tailStart", 14 }, { "keep", 30 }, { "fade", 90 }, { "depth", 70 }, { "echo", 0 }, { "floor", -60 } }), p("Reverb Trim", { { "tailStart", 22 }, { "keep", 150 }, { "fade", 400 }, { "depth", 24 }, { "curve", 30 }, { "center", 60 } }), p("Delay Clean", { { "echo", 8 }, { "keep", 40 }, { "fade", 120 }, { "depth", 60 } }),
             p("Silence In", { { "bands", 1 }, { "floor", -55 }, { "tailStart", 30 }, { "keep", 40 }, { "fade", 80 }, { "depth", 80 } }), p("Mix Bus Gentle", { { "bands", 3 }, { "depth", 12 }, { "keep", 120 }, { "fade", 300 } }), p("Gated 80s", { { "bands", 0 }, { "tailStart", 10 }, { "keep", 250 }, { "fade", 12 }, { "depth", 80 }, { "curve", 60 }, { "echo", 0 } }) };
}
TailProcessor::TailProcessor() : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true).withOutput("Output", juce::AudioChannelSet::stereo(), true)), apvts(*this, nullptr, "TailChaser", layout()), presets(apvts, "Tail Chaser", keys(), factory())
{
    for (auto* q : getParameters()) if (auto* r = dynamic_cast<juce::RangedAudioParameter*>(q)) raw[r->paramID] = apvts.getRawParameterValue(r->paramID); for (auto* k : { "x1", "x2", "x3", "tailStart", "keep", "fade", "depth", "curve", "guard", "echo", "floor", "protect", "open", "smooth", "sens", "echoTime", "center", "mix", "amt1", "amt2", "amt3", "amt4", "bands", "sync", "keepN", "fadeN", "echoTimeN", "listen", "bypass" }) quick.push_back(raw[k]); heard.setSize(2, 8);
}
tc::Params TailProcessor::params() const
{
    size_t i = 0; auto v = [&] { return (double) quick[i++]->load(); }; tc::Params p; for (auto& x : p.xo) x = v(); p.xo[1] = juce::jmax(p.xo[1], p.xo[0] * 1.3); p.xo[2] = juce::jmax(p.xo[2], p.xo[1] * 1.3); p.tailStart = v(); p.keep = v(); p.fade = v(); p.depth = v(); p.curve = v(); p.guard = v(); p.echo = v(); p.floor = v(); p.protect = v(); p.open = v(); p.smooth = v(); p.sens = v(); p.echoTime = v(); p.center = v(); p.mix = v(); for (auto& a : p.amount) a = v(); p.bands = juce::roundToInt(v()) + 1; const bool sync = v() > .5; const int k = juce::roundToInt(v()), f = juce::roundToInt(v()), e = juce::roundToInt(v());
    if (sync) { const double b = 60000 / bpm.load(); p.keep = juce::jmin(1500., ctl::notes()[(size_t) k].beats * b); p.fade = juce::jlimit(5., 2000., ctl::notes()[(size_t) f].beats * b); p.echoTime = e ? juce::jmin(1500., ctl::notes()[(size_t) e - 1].beats * b) : 0; } if (p.echoTime < 1) p.echoTime = 0; if (p.floor <= -89.5) p.floor = -90; return p;
}
void TailProcessor::prepareToPlay(double sr, int) { rate = sr > 0 ? sr : 44100; live.set(params(), tc::Live::Cleaned); live.prepare(rate); setLatencySamples(live.latency()); heard.setSize(2, (int) (rate * 8)); heard.clear(); heardAt = 0; heardFull = false; }
void TailProcessor::run(juce::AudioBuffer<float>& b, bool byp)
{
    juce::ScopedNoDenormals nd; const int n = b.getNumSamples(), ch = b.getNumChannels(); if (! n || ! ch) return; if (auto* h = getPlayHead()) if (auto q = h->getPosition()) if (auto t = q->getBpm()) if (*t > 10 && *t < 1000) bpm = *t; for (int c = getTotalNumInputChannels(); c < ch; ++c) b.clear(c, 0, n);
    float* L = b.getWritePointer(0); std::array<float, 512> spare; const bool mono = ch < 2; live.set(params(), byp || quick.back()->load() > .5f ? tc::Live::Original : (tc::Live::Listen) juce::roundToInt(quick[quick.size() - 2]->load())); int at = heardAt.load(); const int len = heard.getNumSamples(); float pi[2] {}, po[2] {};
    for (int i = 0; i < n; i += 512)
    {
        const int m = juce::jmin(512, n - i); float* l = L + i; float* r = mono ? spare.data() : b.getWritePointer(1) + i; if (mono) std::copy(l, l + m, r); for (int k = 0; k < m; ++k) { heard.setSample(0, at, l[k]); heard.setSample(1, at, r[k]); if (++at == len) { at = 0; heardFull = true; } pi[0] = juce::jmax(pi[0], std::abs(l[k])); pi[1] = juce::jmax(pi[1], std::abs(r[k])); }
        live.process(l, r, m); for (int k = 0; k < m; ++k) { po[0] = juce::jmax(po[0], std::abs(l[k])); po[1] = juce::jmax(po[1], std::abs(r[k])); }
    }
    heardAt = at; for (int c = 0; c < 2; ++c) { if (pi[c] > peakIn[c].load()) peakIn[c] = pi[c]; if (po[c] > peakOut[c].load()) peakOut[c] = po[c]; }
}
TailProcessor::AutoResult TailProcessor::autoSet()
{
    AutoResult r; const int len = heard.getNumSamples(), at = heardAt.load(), n = heardFull.load() ? len : at; if (n < rate * 1.5 || heard.getMagnitude(0, 0, len) < 1e-4f) { r.text = "Play your track for a few seconds first, then press Auto."; return r; } r.heard = true;
    tc::Buf L((size_t) n), R = L; for (int i = 0; i < n; ++i) { const int k = (at - n + i + len) % len; L[(size_t) i] = heard.getSample(0, k); R[(size_t) i] = heard.getSample(1, k); } const auto p = params(); const auto a = tc::suggest(tc::analyze(L, R, rate, p.bands, p.xo), p); const bool sync = raw["sync"]->load() > .5f; juce::StringArray said;
    auto set = [&](const char* id, double to) { auto* q = apvts.getParameter(id); const float from = q->getNormalisableRange().convertFrom0to1(q->getValue()), t = q->getNormalisableRange().snapToLegalValue((float) to); if (std::abs(from - t) < 1e-3f) return; r.changes.push_back({ id, from, t }); q->beginChangeGesture(); q->setValueNotifyingHost(q->convertTo0to1(t)); q->endChangeGesture(); said.add(q->getName(40) + " " + q->getCurrentValueAsText()); };
    auto note = [&](const char* id, double ms, bool automatic) { int best = 0; double bd = 1e9; for (int i = 0; i < 12; ++i) { const double d = std::abs(ctl::notes()[(size_t) i].beats * 60000 / bpm.load() - ms); if (d < bd) { bd = d; best = i; } } set(id, automatic ? (ms > 0 ? best + 1 : 0) : best); };
    set("tailStart", a.tailStart); set("floor", a.floor); if (sync) { note("keepN", a.keep, false); note("fadeN", a.fade, false); note("echoTimeN", a.echoTime, true); } else { set("keep", a.keep); set("fade", a.fade); set("echoTime", a.echoTime); } set("echo", a.echo);
    juce::StringArray why; why.add(a.clean ? "clean silence between sounds" : a.noise ? "noise floor " + String(juce::roundToInt(a.noiseDb)) + " dB" : "quiet parts are music, not noise"); if (a.hits < 2) why.add("fewer than 2 hits heard, timing left alone"); else { why.add("hits about " + String(a.gap) + " ms apart"); why.add(a.delay ? "delay repeats every " + String(juce::roundToInt(a.echoTime)) + " ms" : "no delay pattern"); } r.text = "Auto: " + (said.isEmpty() ? String("settings already fit") : said.joinIntoString(", ")) + "  (" + why.joinIntoString("; ") + ")"; return r;
}
String TailProcessor::cleanFile(const juce::File& in, juce::File& out, std::function<bool()> stop) const
{
    juce::AudioFormatManager fm; fm.registerBasicFormats(); std::unique_ptr<juce::AudioFormatReader> rd(fm.createReaderFor(in)); if (! rd || rd->lengthInSamples < 1 || rd->sampleRate < 8000) return "Could not read that file. Try a wav, aiff, flac, ogg or mp3 file."; if ((double) rd->lengthInSamples / rd->sampleRate > 600) return "That file is longer than 10 minutes. Cut it into parts first.";
    const int n = (int) rd->lengthInSamples; juce::AudioBuffer<float> b((int) juce::jmax(2u, rd->numChannels), n); b.clear(); if (! rd->read(&b, 0, n, 0, true, true)) return "Could not read that file."; const bool mono = rd->numChannels == 1; if (mono) b.copyFrom(1, 0, b, 0, 0, n); tc::Buf L(b.getReadPointer(0), b.getReadPointer(0) + n), R(b.getReadPointer(1), b.getReadPointer(1) + n), oL, oR; const auto p = params();
    { const auto a = tc::analyze(L, R, rd->sampleRate, p.bands, p.xo); if (stop()) return "Stopped."; const auto d = tc::derive(a, p); if (stop()) return "Stopped."; tc::render(a, d, p, L, R, oL, oR); } if (stop()) return "Stopped.";
    auto place = [&](const juce::File& dir) { for (int i = 1; i < 1000; ++i) { auto f = dir.getChildFile(in.getFileNameWithoutExtension() + "_cleaned" + (i > 1 ? "_" + String(i) : String()) + ".wav"); if (! f.exists()) return f; } return juce::File(); }; const auto music = juce::File::getSpecialLocation(juce::File::userMusicDirectory);
    for (const auto& dir : { in.getParentDirectory(), music, juce::File::getSpecialLocation(juce::File::userHomeDirectory) }) { out = place(dir); auto o = std::make_unique<juce::FileOutputStream>(out); if (! o->openedOk()) continue; juce::WavAudioFormat w; std::unique_ptr<juce::AudioFormatWriter> wr(w.createWriterFor(o.get(), rd->sampleRate, mono ? 1u : 2u, 24, {}, 0)); if (! wr) continue; o.release(); const float* q[2] { oL.data(), oR.data() }; if (wr->writeFromFloatArrays(q, mono ? 1 : 2, n)) return {}; } return "The cleaned file could not be written. Is the disk full?";
}
void TailProcessor::getStateInformation(juce::MemoryBlock& m) { if (auto x = apvts.copyState().createXml()) copyXmlToBinary(*x, m); }
void TailProcessor::setStateInformation(const void* d, int n) { if (auto x = getXmlFromBinary(d, n)) if (x->hasTagName(apvts.state.getType())) apvts.replaceState(juce::ValueTree::fromXml(*x)); }
juce::AudioProcessorEditor* TailProcessor::createEditor() { return new TailEditor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TailProcessor(); }
