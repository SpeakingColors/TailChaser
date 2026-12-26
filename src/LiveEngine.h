// Tail Chaser, live: the same decisions as TailCore, made on the last eight seconds with 190 ms of look-ahead.
// Everything runs in blocks of 16 ms on the audio thread, without allocating. The delay is fixed and reported to the host.
#pragma once
#include "TailCore.h"
#include <atomic>

namespace tc
{
constexpr int kBlock = 16, kAhead = 190, kAlign = 64, kSpan = 8192;      // all in hops of 1 ms

/** Zero phase filter on a stream: forward as it comes, then backward over the block and a little of what follows it. */
struct StreamZP
{
    Bq c; BqState st; Buf y; int n = 0, ov = 0;
    void prepare(int block, int overlap) { n = block; ov = overlap; y.assign((size_t) (n + ov), 0); st = {}; }
    void run(const float* in, float* out) { std::memmove(y.data(), y.data() + n, sizeof(float) * (size_t) ov); for (int i = 0; i < n; ++i) y[(size_t) (ov + i)] = (float) st.run(c, in[i]); BqState r; for (int i = n + ov; --i >= 0;) { const float v = (float) r.run(c, y[(size_t) i]); if (i < n) out[i] = v; } }
};
struct Line { Buf b; int d = 0; void prepare(int delay, int block) { d = delay; b.assign((size_t) (delay + block), 0); } void run(const float* in, float* out, int n) { std::memmove(b.data(), b.data() + n, sizeof(float) * (size_t) d); std::memcpy(b.data() + d, in, sizeof(float) * (size_t) n); std::memcpy(out, b.data(), sizeof(float) * (size_t) n); } };
/** Level per hop of a stream, 10 ms window centred on the hop; comes out "late" samples after the input. */
struct StreamEnv
{
    Buf p; std::vector<double> S; int hop = 44, win = 441, late = 0, n = 0;
    void prepare(int h, int w, int lateSamples, int block) { hop = h; win = w; late = lateSamples; n = block; p.assign((size_t) (late + win + block), 1e-20f); S.assign(p.size() + 1, 0); }
    void run(const float* a, const float* b, float* out) { std::memmove(p.data(), p.data() + n, sizeof(float) * (p.size() - (size_t) n)); float* e = p.data() + p.size() - (size_t) n; for (int i = 0; i < n; ++i) e[i] = b ? std::max(a[i] * a[i], b[i] * b[i]) : a[i] * a[i]; for (size_t i = 0; i < p.size(); ++i) S[i + 1] = S[i] + p[i]; const int half = win >> 1, first = (int) p.size() - n - late; for (int h = 0; h < kBlock; ++h) { const int c = first + h * hop, lo = std::max(0, c - half), hi = c + half; out[h] = (float) (10 * std::log10((S[(size_t) hi] - S[(size_t) lo]) / (hi - lo) + 1e-12)); } }
};

/** What the window draws: the last eight seconds, one entry per hop, written by the audio thread. */
struct History
{
    static constexpr int N = 8192; struct Hop { float inMinL, inMaxL, inMinR, inMaxR, outMinL, outMaxL, outMinR, outMaxR, inDb, outDb, gain[4], env[4]; unsigned char hit, tail; }; std::array<Hop, N> h {}; std::atomic<long long> at { 0 };
};

class Live
{
public:
    enum Listen { Original, Cleaned, Removed }; History hist; std::atomic<float> echoMs { 0 }; std::atomic<int> tails { 0 };
    int latency() const { return (kAlign + kAhead + kBlock) * hop; }
    void prepare(double rate)
    {
        sr = rate; hop = hopOf(sr); n = kBlock * hop; auto smp = [&](int ms) { return ms * hop; }; static constexpr int ovX[3] = { 40, 9, 4 }, ov8[8] = { 36, 19, 10, 5, 3, 2, 1, 1 }, ov9[8] = { 18, 9, 5, 3, 2, 1, 1, 1 };
        for (int c = 0; c < 2; ++c) { inFifo[c].assign((size_t) n, 0); outFifo[c].assign((size_t) n, 0); x[c].assign((size_t) n, 0); tmp[c].assign((size_t) n, 0); dry[c].prepare(smp(kAlign + kAhead), n); for (int s = 0; s < 3; ++s) { zp[c][s].prepare(n, smp(ovX[s])); restDelay[c][s].prepare(smp(ovX[s]), n); } for (int b = 0; b < 4; ++b) { band[c][b].assign((size_t) n, 0); wait[c][b].prepare(smp(kAhead + 5), n); } }
        setBands(cur.bands, cur.xo); for (int o = 0; o < 8; ++o) { hp[o].c = Bq::make(false, kOct[o] / 1.41, sr); hp[o].prepare(n, smp(ov8[o])); lp[o].c = Bq::make(true, kOct[o] * 1.41, sr); lp[o].prepare(n, smp(ov9[o])); fpEnv[o].prepare(hop, winOf(sr), smp(kAlign - ov8[o] - ov9[o]), n); fpLev[o].assign(kSpan, -120); }
        for (int b = 0; b < 4; ++b) { lev[b].assign(kSpan, -120); plan[b].gain.reserve(kSpan); plan[b].tails.reserve(kSpan / 40); plan[b].hits.reserve(kSpan / 40 + 8); prevG[b] = 0; for (int r = 0; r < 7; ++r) { rises[b][r] = {}; rises[b][r].at.reserve(kSpan / 40 + 8); rises[b][r].gate = r > 0; } } S.reserve(kSpan); mono.assign((size_t) n, 0); fill = 0; wet = 0; hist.at = 0; for (auto& q : hist.h) { q = {}; q.inDb = q.outDb = -120; for (auto& e : q.env) e = -120; } mixS = cur.mix / 100; cenS = cur.center / 100;
    }
    void set(const Params& p, Listen l) { next = p; listen = l; }
    void process(float* L, float* R, int count_) { for (int i = 0; i < count_; ++i) { inFifo[0][(size_t) fill] = std::isfinite(L[i]) ? L[i] : 0; inFifo[1][(size_t) fill] = std::isfinite(R[i]) ? R[i] : 0; L[i] = outFifo[0][(size_t) fill]; R[i] = outFifo[1][(size_t) fill]; if (++fill == n) { fill = 0; block(); } } }
private:
    void setBands(int nb, const std::array<double, 3>& xo)
    {
        for (int c = 0; c < 2; ++c) for (int s = 0; s < 3; ++s) zp[c][s].c = Bq::make(true, xo[(size_t) s], sr); static constexpr int ovX[3] = { 40, 9, 4 }; int acc = 0;
        for (int b = 0; b < nb; ++b) { if (b < nb - 1) acc += ovX[b]; const int have = acc; for (int c = 0; c < 2; ++c) pad[c][b].prepare((kAlign - 5 - have) * hop, n); bandEnv[b].prepare(hop, winOf(sr), 5 * hop, n); octaves(b, nb, xo, octs[b], cmp[b]); std::fill(lev[b].begin(), lev[b].end(), -120.f); for (auto& r : rises[b]) { r.at.clear(); r.last = -1000000; } }
    }
    void block()
    {
        const bool other = next.bands != cur.bands || next.xo != cur.xo; if (other && wet <= 0) { cur = next; setBands(cur.bands, cur.xo); hold = (kAlign + kAhead) / kBlock + 2; } else { const auto b = cur.bands; const auto xo = cur.xo; cur = next; cur.bands = b; cur.xo = xo; } const double sens = cur.sens; if (sens != lastSens) { lastSens = sens; again = true; }
        const int nb = cur.bands; const double wetTo = other || hold > 0 ? 0 : 1; if (hold > 0) --hold;
        for (int c = 0; c < 2; ++c)
        {
            std::memcpy(x[c].data(), inFifo[c].data(), sizeof(float) * (size_t) n); std::memcpy(tmp[c].data(), x[c].data(), sizeof(float) * (size_t) n);
            for (int b = 0; b < nb; ++b) { if (b < nb - 1) { zp[c][b].run(tmp[c].data(), band[c][b].data()); restDelay[c][b].run(tmp[c].data(), tmp[c].data(), n); for (int i = 0; i < n; ++i) tmp[c][(size_t) i] -= band[c][b][(size_t) i]; } else std::memcpy(band[c][b].data(), tmp[c].data(), sizeof(float) * (size_t) n); pad[c][b].run(band[c][b].data(), band[c][b].data(), n); }
        }
        for (int i = 0; i < n; ++i) mono[(size_t) i] = .5f * (x[0][(size_t) i] + x[1][(size_t) i]); auto push = [](Buf& a) { std::memmove(a.data(), a.data() + kBlock, sizeof(float) * (size_t) (kSpan - kBlock)); return a.data() + kSpan - kBlock; };
        for (int o = 0; o < 8; ++o) { hp[o].run(mono.data(), fpTmp()); lp[o].run(fpTmp(), fpTmp()); fpEnv[o].run(fpTmp(), nullptr, push(fpLev[o])); } std::array<const float*, 8> fp {}; for (size_t o = 0; o < 8; ++o) fp[o] = fpLev[o].data();
        const int want = kSpan - kAhead - kBlock; int nt = 0; double em = 0; std::array<std::array<float, kBlock + 1>, 4> g {};
        for (int b = 0; b < nb; ++b)
        {
            bandEnv[b].run(band[0][b].data(), band[1][b].data(), push(lev[b])); const int nr = (int) octs[b].size() + 1; const std::vector<int>* q[7]; for (int r = 0; r < nr; ++r) { auto& R = rises[b][r]; if (again) { R.at.clear(); R.last = -1000000; } else R.shift(kBlock); R.feed(r ? fp[(size_t) octs[b][(size_t) r - 1]] : lev[b].data(), lev[b].data(), again ? 0 : kSpan - kBlock, kSpan, sens); q[r] = &R.at; }
            deriveBand(lev[b].data(), kSpan, cur, cur.amount[(size_t) b], fp, cmp[b], q, nr, want, S, plan[b]); const auto& G = plan[b].gain; em = std::max(em, plan[b].echoMs); nt += (int) plan[b].tails.size();
            const double a = lin(prevG[b]), d = a - lin(G[(size_t) want]); for (int h = 0; h <= kBlock; ++h) { const double w = h < 10 ? .5 + .5 * std::cos(kPi * h / 10) : 0; const double v = std::abs(d) < 1e-5 || w == 0 ? G[(size_t) (want + h)] : 20 * std::log10(std::max(1e-6, lin(G[(size_t) (want + h)]) * (1 - w) + a * w)); g[(size_t) b][(size_t) h] = (float) v; } prevG[b] = g[(size_t) b][kBlock];
            for (int c = 0; c < 2; ++c) wait[c][b].run(band[c][b].data(), band[c][b].data(), n);
        }
        again = false; echoMs = (float) em; tails = nt; for (int c = 0; c < 2; ++c) dry[c].run(x[c].data(), x[c].data(), n);
        const double mix0 = mixS, cen0 = cenS, wet0 = wet; mixS = cur.mix / 100; cenS = cur.center / 100; wet = std::clamp(wet + (wetTo > wet ? .5 : wetTo < wet ? -.5 : 0), 0., 1.); auto& oL = outFifo[0]; auto& oR = outFifo[1]; std::memcpy(oL.data(), x[0].data(), sizeof(float) * (size_t) n); std::memcpy(oR.data(), x[1].data(), sizeof(float) * (size_t) n);
        for (int b = 0; b < nb; ++b) for (int h = 0; h < kBlock; ++h)
        {
            const double g0 = g[(size_t) b][(size_t) h], g1 = g[(size_t) b][(size_t) h + 1]; if (g0 == 0 && g1 == 0) continue;
            for (int i = 0; i < hop; ++i) { const size_t s = (size_t) (h * hop + i); const double t = (double) s / n, db = g0 + (g1 - g0) * i / hop, m = (mix0 + (mixS - mix0) * t) * (wet0 + (wet - wet0) * t), ce = cen0 + (cenS - cen0) * t, ds = (lin(db) - 1) * m, dm = ce >= 1 ? ds : (lin(db * ce) - 1) * m, bl = band[0][b][s], br = band[1][b][s], M = .5 * (bl + br), Q = .5 * (bl - br); oL[s] += (float) (dm * M + ds * Q); oR[s] += (float) (dm * M - ds * Q); }
        }
        long long at = hist.at.load(); for (int h = 0; h < kBlock; ++h)
        {
            auto& q = hist.h[(size_t) ((at + h) % History::N)]; q.inMinL = q.inMaxL = q.inMinR = q.inMaxR = q.outMinL = q.outMaxL = q.outMinR = q.outMaxR = 0; double e = 0, u = 0; for (int i = 0; i < hop; ++i) { const size_t s = (size_t) (h * hop + i); const float a = x[0][s], b = x[1][s], c = oL[s], d = oR[s]; q.inMinL = std::min(q.inMinL, a); q.inMaxL = std::max(q.inMaxL, a); q.inMinR = std::min(q.inMinR, b); q.inMaxR = std::max(q.inMaxR, b); q.outMinL = std::min(q.outMinL, c); q.outMaxL = std::max(q.outMaxL, c); q.outMinR = std::min(q.outMinR, d); q.outMaxR = std::max(q.outMaxR, d); e += std::max(a * a, b * b); u += std::max(c * c, d * d); }
            eIn += (e / hop - eIn) * .2; eOut += (u / hop - eOut) * .2; q.inDb = (float) (10 * std::log10(eIn + 1e-12)); q.outDb = (float) (10 * std::log10(eOut + 1e-12)); for (int b = 0; b < 4; ++b) { q.gain[b] = b < nb ? g[(size_t) b][(size_t) h] : 0; q.env[b] = b < nb ? lev[b][(size_t) (want + h)] : -120; } q.hit = q.tail = 0; for (int b = 0; b < nb; ++b) { for (auto& t : plan[b].hits) if (t.a == want + h) q.hit |= (unsigned char) (1 << b); for (auto& t : plan[b].tails) if (want + h >= t.t0 && want + h < t.to) q.tail |= (unsigned char) (1 << b); }
        } hist.at = at + kBlock;
        const Listen l = listen; const float a0 = lisO, b0 = lisC; const float a1 = l == Original ? 1.f : l == Removed ? 1.f : 0.f, b1 = l == Cleaned ? 1.f : l == Removed ? -1.f : 0.f; lisO = a1; lisC = b1; if (a0 != 0 || a1 != 0 || b0 != 1 || b1 != 1) for (int i = 0; i < n; ++i) { const size_t s = (size_t) i; const float t = (float) i / (float) n, a = a0 + (a1 - a0) * t, b = b0 + (b1 - b0) * t; oL[s] = a * x[0][s] + b * oL[s]; oR[s] = a * x[1][s] + b * oR[s]; }
    }
    float* fpTmp() { return tmp[0].data(); }
    double sr = 44100; int hop = 44, n = 704, fill = 0, hold = 0; Params cur, next; Listen listen = Cleaned; float lisO = 0, lisC = 1; double wet = 0, mixS = 1, cenS = 1, lastSens = 6, eIn = 0, eOut = 0; bool again = false;
    std::array<Buf, 2> inFifo, outFifo, x, tmp; Buf mono; Line dry[2], restDelay[2][3], pad[2][4], wait[2][4]; StreamZP zp[2][3], hp[8], lp[8]; Buf band[2][4]; StreamEnv bandEnv[4], fpEnv[8]; Buf lev[4], fpLev[8]; Rises rises[4][7]; std::vector<int> octs[4], cmp[4]; Band plan[4]; Scratch S; float prevG[4] {};
};
}
