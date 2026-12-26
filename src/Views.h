#pragma once
#include "Controls.h"
#include "Processor.h"
#include "kit/Shell.h"
using juce::Colour; using juce::Graphics; using juce::String; using RF = juce::Rectangle<float>; using Just = juce::Justification; using Hist = tc::History;

struct Feed { explicit Feed(TailProcessor& q) : p(q) {} TailProcessor& p; tc::Params par; bool wave = true, bands = false; long long at = 0; int tails = 0; float tidied = 0, deepest = 0; double hopSec = .001; };
inline Colour bandCol(int b) { static const juce::uint32 c[4] { 0xff6CC9F5, 0xff02EBBA, 0xffFFD100, 0xffFF7BB1 }; return Colour(c[b & 3]); }
inline String hzText(double f) { return f >= 1000 ? String(f / 1000, std::fmod(f, 1000) > 1 ? 1 : 0) + "k" : String(juce::roundToInt(f)); }

/** The last eight seconds like a clip in your DAW: new sound is written from left to right, then it starts over. */
class ClipView : public kit::Tipped
{
public:
    ClipView(kit::Ui& u, Feed& fd) : ui(u), f(fd) { setMouseCursor(juce::MouseCursor::CrosshairCursor); }
    static constexpr float ML = 84, MR = 8, TP = 6, lane = 40; std::function<void(float)> onFloor; std::function<void(bool)> onFloorGesture;
    RF plot() const { return { ML, TP, (float) getWidth() - ML - MR, (float) getHeight() - TP - 8 - 24 - (float) (f.bands ? f.par.bands : 1) * (lane + 2) }; }
    static float dbY(RF r, float d) { return r.getY() + juce::jlimit(-90.f, 0.f, d) / -90 * r.getHeight(); }
    const Hist::Hop& hop(int i) const { return f.p.live.hist.h[(size_t) i]; }
    void paint(Graphics& g) override
    {
        const auto& L = ui.L(); const Colour mint = L.out, pink = L.clip, sky(0xff6CC9F5), amber(0xffFFA600); kit::screenBox(g, getLocalBounds().toFloat(), L); const auto r = plot(); const int W = (int) r.getWidth(); const float X0 = r.getX(); const auto col = [&](int x) { return juce::jmin(Hist::N - 1, x * Hist::N / W); }; const double secs = Hist::N * f.hopSec; const auto xs = [&](double t) { return X0 + (float) (t / secs) * r.getWidth(); };
        const int cursor = (int) (f.at % Hist::N); const float cx = X0 + (float) cursor / Hist::N * (float) W; const auto gap = [&](int i) { const int d = i - cursor; return f.at < Hist::N ? i >= cursor : d >= 0 && d < 60; };
        g.setFont(kit::fMono(11));
        if (f.wave)
        {
            for (int x = 0; x < W; ++x) { const int i = col(x); if (gap(i)) continue; const auto& h = hop(i); double tot = 0, tp = 0; for (int b = 0; b < f.par.bands; ++b) { const double w = std::pow(10., h.env[b] / 10.); tot += w; if (h.tail >> b & 1) tp += w; } if (h.inDb > -85 && tp >= .5 * tot && tot > 0) { g.setColour(pink.withAlpha(h.outDb < h.inDb - 1 ? .24f : .09f)); g.fillRect(X0 + (float) x, r.getY(), 1.f, r.getHeight()); } }
            const float hh = r.getHeight() / 4 - 3; for (int c = 0; c < 2; ++c)
            {
                const float mid = r.getY() + 3 + hh + (float) c * r.getHeight() / 2; for (int d : { 0, -6, -12 }) { const float a = juce::Decibels::decibelsToGain((float) d) * hh; for (float s : { -1.f, 1.f }) { g.setColour(L.ln.withAlpha(.7f)); g.fillRect(X0, std::round(mid + s * a), r.getWidth(), 1.f); } g.setColour(sky); g.drawText(String(d) + " dB", RF(0, mid - a - 7, ML - 6, 14), Just::centredRight, false); } g.setColour(L.ln); g.fillRect(X0, std::round(mid), r.getWidth(), 1.f); g.setColour(sky); g.drawText(c ? "R" : "L", RF(X0 + 4, mid - hh, 14, 14), Just::centredLeft, false);
                auto draw = [&](bool out, Colour cl) { g.setColour(cl); for (int x = 0; x < W; ++x) { float lo = 0, hi = 0; for (int i = col(x), e = juce::jmax(i + 1, col(x + 1)); i < e; ++i) { if (gap(i)) continue; const auto& h = hop(i); lo = juce::jmin(lo, out ? (c ? h.outMinR : h.outMinL) : (c ? h.inMinR : h.inMinL)); hi = juce::jmax(hi, out ? (c ? h.outMaxR : h.outMaxL) : (c ? h.inMaxR : h.inMaxL)); } if (hi - lo <= 0) continue; const float ya = mid - juce::jmin(1.f, hi) * hh, yb = mid - juce::jmax(-1.f, lo) * hh; g.fillRect(X0 + (float) x, ya, 1.f, juce::jmax(1.f, yb - ya)); } }; draw(false, pink); draw(true, mint);
            }
        }
        else
        {
            for (int d = 0; d >= -90; d -= 15) { const float y = dbY(r, (float) d); g.setColour(L.ln.withAlpha(.7f)); g.fillRect(X0, std::round(y), r.getWidth(), 1.f); g.setColour(sky); g.drawText(String(d) + " dB", RF(0, y - 7, ML - 6, 14), Just::centredRight, false); }
            juce::Path in, out, area; bool on = false; for (int x = 0; x < W; ++x) { const int i = col(x); if (gap(i)) { on = false; continue; } const auto& h = hop(i); const float X = X0 + (float) x, a = dbY(r, h.inDb), b = dbY(r, h.outDb); g.setColour(L.selbd.withAlpha(.2f)); g.fillRect(X, a, 1.f, r.getBottom() - a); if (h.outDb < h.inDb - .5f) { g.setColour(pink.withAlpha(.6f)); g.fillRect(X, a, 1.f, b - a); } if (on) { in.lineTo(X, a); out.lineTo(X, b); } else { in.startNewSubPath(X, a); out.startNewSubPath(X, b); } on = true; } g.setColour(L.selbd); g.strokePath(in, juce::PathStrokeType(1.2f)); g.setColour(mint); g.strokePath(out, juce::PathStrokeType(1.6f));
            if (f.par.floor > -89) { const float y = dbY(r, (float) f.par.floor), dash[2] { 6, 4 }; g.setColour(amber); g.drawDashedLine({ X0, y, r.getRight(), y }, dash, 2, 1.5f); g.fillRect(r.getRight() - 14, y - 5, 12.f, 10.f); g.drawText("Floor " + String(juce::roundToInt(f.par.floor)), RF(X0 + 6, y - 17, 90, 14), Just::centredLeft, false); }
        }
        const int nl = f.bands ? f.par.bands : 1; const float dmax = juce::jmax(12.f, (float) f.par.depth); float ly = r.getBottom() + 8;
        for (int k = 0; k < nl; ++k, ly += lane + 2)
        {
            const Colour c = f.bands ? bandCol(k) : pink; g.setColour(juce::Colours::white.withAlpha(.04f)); g.fillRect(X0, ly, r.getWidth(), lane); g.setColour(c); g.setFont(kit::fBold(13)); g.drawText(f.bands ? "B" + String(k + 1) : String("CUT"), RF(0, ly + 2, ML - 30, 16), Just::centredRight, false); g.fillRect(X0 - 26, ly + 3, 3.f, lane - 6); if (f.bands) { g.setFont(kit::fMono(10)); g.drawText((k ? hzText(f.par.xo[(size_t) k - 1]) : String("20")) + "-" + (k == f.par.bands - 1 ? String("20k") : hzText(f.par.xo[(size_t) k])), RF(0, ly + 20, ML - 30, 14), Just::centredRight, false); }
            for (int x = 0; x < W; ++x)
            {
                float v = 0; bool start = false, hit = false; for (int i = col(x), e = juce::jmax(i + 1, col(x + 1)); i < e; ++i) { if (gap(i)) continue; const auto& h = hop(i); const auto& q = hop((i + Hist::N - 1) % Hist::N); const float d = cut(h, k); v = juce::jmin(v, d); start = start || (d < -1 && cut(q, k) >= -1); hit = hit || (f.bands ? (h.hit >> k & 1) : h.hit != 0); }
                const float X = X0 + (float) x; if (v < -.05f) { g.setColour(pink); g.fillRect(X, ly, 1.f, juce::jmin(1.f, -v / dmax) * (lane - 2)); } if (start) { g.setColour(amber.withAlpha(f.bands ? 1.f : .5f)); g.fillRect(X, ly, 1.f, lane); } if (hit) { juce::Path t; t.addTriangle(X, ly + lane - 1, X - 3, ly + lane - 7, X + 3, ly + lane - 7); g.setColour(L.val); g.fillPath(t); }
            }
            g.setColour(L.ln); g.drawRect(RF(X0, ly, r.getWidth(), lane), 1);
        }
        g.setFont(kit::fMono(11)); for (int s = 0; s <= (int) secs; ++s) { const float x = xs(s); g.setColour(juce::Colours::white.withAlpha(.06f)); g.fillRect(std::round(x), r.getY(), 1.f, r.getHeight()); g.setColour(sky); g.drawText(String(s) + "s", RF(juce::jmin(x - 15, (float) getWidth() - 31), ly, 30, 14), Just::centred, false); }
        g.setColour(juce::Colours::white); g.fillRect(cx - .75f, r.getY(), 1.5f, ly - r.getY()); if (f.at == 0) { g.setColour(L.tx.withAlpha(.6f)); g.setFont(kit::fSemi(20)); g.drawText("Play your track: the tails show up here", r, Just::centred, false); }
        if (hover.x >= X0 && hover.x < r.getRight() && f.at > 0) { const int i = juce::jlimit(0, Hist::N - 1, (int) ((hover.x - X0) / r.getWidth() * Hist::N)); if (! gap(i)) { const auto& h = hop(i); float m = 0; for (float q : h.gain) m = juce::jmin(m, q); const String t = "in " + String(juce::jmax(-99.f, h.inDb), 1) + "   out " + String(juce::jmax(-99.f, h.outDb), 1) + "   cut " + String(m, 1) + " dB"; const float w = juce::GlyphArrangement::getStringWidth(kit::fMono(12), t) + 14; const RF b(juce::jmin(r.getRight() - w - 4, hover.x + 8), r.getY() + 2, w, 19); g.setColour(juce::Colours::white.withAlpha(.4f)); g.fillRect(hover.x, r.getY(), 1.f, ly - r.getY()); g.setColour(juce::Colours::black.withAlpha(.85f)); g.fillRect(b); g.setColour(L.val); g.setFont(kit::fMono(12)); g.drawText(t, b, Just::centred, false); } }
    }
    float cut(const Hist::Hop& h, int band) const { if (f.bands) return h.gain[band]; const float d = juce::jmax(-90.f, h.outDb) - juce::jmax(-90.f, h.inDb); return d < -.05f ? d : 0; }
    void mouseMove(const juce::MouseEvent& e) override { hover = e.position; setMouseCursor(onLine(e) ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::CrosshairCursor); repaint(); } void mouseExit(const juce::MouseEvent&) override { hover = { -1, -1 }; repaint(); }
    void mouseDown(const juce::MouseEvent& e) override { drag = onLine(e); if (drag && onFloorGesture) onFloorGesture(true); } void mouseUp(const juce::MouseEvent&) override { if (drag && onFloorGesture) onFloorGesture(false); drag = false; }
    void mouseDrag(const juce::MouseEvent& e) override { hover = e.position; if (drag && onFloor) { const auto r = plot(); onFloor(juce::jlimit(-90.f, -30.f, std::round(-(e.position.y - r.getY()) / r.getHeight() * 90))); } }
private:
    bool onLine(const juce::MouseEvent& e) const { const auto r = plot(); return ! f.wave && e.position.x > ML && std::abs(e.position.y - dbY(r, (float) juce::jmax(-90., f.par.floor))) < 8; }
    kit::Ui& ui; Feed& f; juce::Point<float> hover { -1, -1 }; bool drag = false;
};
class Meters : public kit::Tipped
{
public:
    Meters(kit::Ui& u, Feed& fd) : ui(u), f(fd) {} void mouseDown(const juce::MouseEvent&) override { pk[0] = pk[1] = -90; clip[0] = clip[1] = false; }
    void tick(double dt) { auto fall = [dt](float& v, float d) { v = juce::jmax(d, v - (float) (45 * dt)); }; for (int c = 0; c < 2; ++c) { const float a = juce::Decibels::gainToDecibels(f.p.peakIn[c].exchange(0.f), -90.f), b = juce::Decibels::gainToDecibels(f.p.peakOut[c].exchange(0.f), -90.f); fall(in[c], a); fall(out[c], b); pk[0] = juce::jmax(pk[0], a); pk[1] = juce::jmax(pk[1], b); clip[0] |= a >= -.005f; clip[1] |= b >= -.005f; } const auto at = f.p.live.hist.at.load(); float g = 0; if (at > 0 && at != was) for (float v : f.p.live.hist.h[(size_t) ((at - 1) % Hist::N)].gain) g = juce::jmin(g, v); was = at; cut += (g - cut) * juce::jmin(1.f, (float) dt * 14); }
    void paint(Graphics& g) override
    {
        const auto& L = ui.L(); const float top = 22, bot = (float) getHeight() - 18, len = bot - top, lo = -60; auto Y = [&](float d) { return top + juce::jlimit(lo, 0.f, d) / lo * len; }; const float xs[3] { 4, 53, 88 }, ws[3] { 44, 30, 44 }; const char* n[3] { "IN", "CUT", "OUT" };
        for (int m = 0; m < 3; ++m)
        {
            const float x = xs[m], w = ws[m]; g.setColour(L.ttl); g.setFont(kit::fBold(13, .05f)); g.drawText(n[m], RF(x, 0, w, 15), Just::centred, false); g.setColour(L.dsp); g.fillRect(x, top, w, len);
            if (m == 1) { g.setColour(L.clip); g.fillRect(x, top, w, Y(cut) - top); } else for (int c = 0; c < 2; ++c) { const float v = m ? out[c] : in[c], bx = x + (float) c * 11, y = Y(v); auto seg = [&](float a, float b, Colour q) { const float t = juce::jmax(Y(b), y), e = Y(a); if (e > t) { g.setColour(q); g.fillRect(bx, t, 10.f, e - t); } }; seg(-60, -12, Colour(0xff6CC9F5)); seg(-12, -1, Colour(0xffA43DFF)); seg(-1, 0, L.clip); }
            if (m != 1) { g.setColour(clip[m / 2] ? L.clip : L.dsp); g.fillRect(x, top - 6, w, 4.f); } g.setFont(kit::fMono(10)); for (int d = 0; d >= -60; d -= 12) { const float y = Y((float) d); g.setColour(juce::Colours::white.withAlpha(.15f)); g.fillRect(x, y, w, 1.f); g.setColour(Colour(0xff6CC9F5)); g.drawText(String(d), RF(x, d ? y - 13 : y + 1, w - 1, 12), Just::centredRight, false); }
            const float v = m == 1 ? cut : pk[m / 2]; g.setColour(L.val); g.setFont(kit::fMono(11)); g.drawText(m == 1 ? String(std::abs(v) < .05f ? 0.f : v, 1) : v > -89 ? String(v, 1) : String("-inf"), RF(x - 4, bot + 3, w + 8, 14), Just::centred, false);
        }
    }
private:
    kit::Ui& ui; Feed& f; float in[2] { -90, -90 }, out[2] { -90, -90 }, pk[2] { -90, -90 }, cut = 0; bool clip[2] {}; long long was = 0;
};
/** A small read-out: dim name, yellow value. */
class Chip : public kit::Tipped
{
public:
    Chip(kit::Ui& u, const String& n, const String& tip) : ui(u), name(n) { setTitle(n); setTooltip(tip); } String name, val; int fit() const { return juce::roundToInt(juce::GlyphArrangement::getStringWidth(kit::fMono(12), name + " " + val)) + 18; } void set(const String& v) { if (v != val) { val = v; repaint(); } }
    void paint(Graphics& g) override { const auto& L = ui.L(); kit::screenBox(g, getLocalBounds().toFloat(), L); juce::AttributedString a; a.append(name + " ", kit::fMono(12), L.tx.withAlpha(.7f)); a.append(val, kit::fMono(12), L.val); a.setJustification(Just::centred); a.draw(g, getLocalBounds().toFloat()); }
private:
    kit::Ui& ui;
};
