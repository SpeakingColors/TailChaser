// Tail Chaser core: finds reverb and delay tails and quiet leftovers and turns them down.
// A port of core/tailchaser_core.js; tests/parity.js and engine_test check that both give the same cuts.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <vector>

namespace tc
{
using Buf = std::vector<float>; constexpr double kPi = 3.14159265358979323846; constexpr int kWinMs = 10;
struct Params
{
    int bands = 3; std::array<double, 3> xo { 250, 3000, 8000 }; double tailStart = 18, keep = 60, fade = 150, depth = 60, curve = 0, guard = 50, echo = 8, floor = -70, protect = 12, open = 4, smooth = 3, sens = 6, echoMatch = 6, echoTime = 0, center = 100, mix = 100; std::array<double, 4> amount { 100, 100, 100, 100 };
    bool operator== (const Params& o) const { return bands == o.bands && xo == o.xo && tailStart == o.tailStart && keep == o.keep && fade == o.fade && depth == o.depth && curve == o.curve && guard == o.guard && echo == o.echo && floor == o.floor && protect == o.protect && open == o.open && smooth == o.smooth && sens == o.sens && echoTime == o.echoTime && center == o.center && mix == o.mix && amount == o.amount; }
};
struct Bq
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    static Bq make(bool lp, double f, double sr) { const double w = 2 * kPi * std::min(f, sr * .45) / sr, c = std::cos(w), al = std::sin(w) * std::sqrt(.5), a0 = 1 + al; Bq q; q.b0 = q.b2 = (lp ? (1 - c) / 2 : (1 + c) / 2) / a0; q.b1 = (lp ? 1 - c : -(1 + c)) / a0; q.a1 = -2 * c / a0; q.a2 = (1 - al) / a0; return q; }
};
struct BqState { double x1 = 0, x2 = 0, y1 = 0, y2 = 0; double run(const Bq& c, double x) { double y = c.b0 * x + c.b1 * x1 + c.b2 * x2 - c.a1 * y1 - c.a2 * y2; if (! std::isfinite(y) || std::abs(y) > 1e6) { y = 0; x1 = x2 = y1 = y2 = 0; } x2 = x1; x1 = x; y2 = y1; y1 = y; return y; } };
inline Buf zeroPhase(const Buf& x, const Bq& c) { Buf y(x.size()); BqState s; for (size_t i = 0; i < x.size(); ++i) y[i] = (float) s.run(c, x[i]); BqState r; for (size_t i = x.size(); i-- > 0;) y[i] = (float) r.run(c, y[i]); return y; }
inline int hopOf(double sr) { return std::max(1, (int) std::lround(sr / 1000)); } inline int winOf(double sr) { return (int) std::lround(sr * kWinMs / 1000); }
constexpr double kOct[8] = { 63, 125, 250, 500, 1000, 2000, 4000, 8000 };

inline Buf envelope(const Buf& L, const Buf* R, double sr)
{
    const int hop = hopOf(sr), win = winOf(sr), n = (int) L.size(), half = win >> 1; std::vector<double> S((size_t) n + 1); for (int i = 0; i < n; ++i) { const double a = (double) L[(size_t) i] * L[(size_t) i], b = R ? (double) (*R)[(size_t) i] * (*R)[(size_t) i] : a; S[(size_t) i + 1] = S[(size_t) i] + std::max(a, b); }
    Buf e((size_t) (n / hop + 1)); for (int h = 0; h < (int) e.size(); ++h) { const int c = h * hop, lo = std::max(0, c - half), hi = std::min(n, c + half); e[(size_t) h] = (float) (10 * std::log10((hi > lo ? (S[(size_t) hi] - S[(size_t) lo]) / (hi - lo) : 0) + 1e-12)); } return e;
}
struct Analysis { double sr = 44100; int n = 0, nb = 1, hop = 44; std::array<double, 3> xo {}; std::vector<Buf> envs, bandL, bandR, fp; };
inline std::vector<Buf> split(const Buf& x, double sr, int nb, const std::array<double, 3>& xo) { std::vector<Buf> o; Buf rest = x; for (int b = 0; b < nb - 1; ++b) { Buf lo = zeroPhase(rest, Bq::make(true, xo[(size_t) b], sr)); for (size_t i = 0; i < rest.size(); ++i) rest[i] -= lo[i]; o.push_back(std::move(lo)); } o.push_back(std::move(rest)); return o; }
inline Analysis analyze(const Buf& L, const Buf& R, double sr, int bands, const std::array<double, 3>& xo)
{
    Analysis a; a.sr = sr; a.n = (int) L.size(); a.nb = std::clamp(bands, 1, 4); a.hop = hopOf(sr); a.xo = xo; a.bandL = split(L, sr, a.nb, xo); a.bandR = split(R, sr, a.nb, xo); for (int b = 0; b < a.nb; ++b) a.envs.push_back(envelope(a.bandL[(size_t) b], &a.bandR[(size_t) b], sr));
    Buf m(L.size()); for (size_t i = 0; i < m.size(); ++i) m[i] = (float) (.5 * ((double) L[i] + R[i])); for (double f : kOct) a.fp.push_back(envelope(zeroPhase(zeroPhase(m, Bq::make(false, f / 1.41, sr)), Bq::make(true, f * 1.41, sr)), nullptr, sr)); return a;
}

// ---------- decide where the tails are
struct Tail { int t0, from, to; double peak; }; struct Hit { int a, ip; double peak; };
struct Band { Buf gain; std::vector<Tail> tails; std::vector<Hit> hits; double echoMs = 0; };
/** One stream of sudden rises in a level curve. Can be fed bit by bit. */
struct Rises
{
    bool gate = false; int last = -1000000000; std::vector<int> at;
    void feed(const float* e, const float* whole, int from, int N, double sens) { const int k = gate ? 12 : 20; for (int i = std::max(k, from); i < N; ++i) { if (e[i] < -85 || i - last < 40) continue; if (gate && e[i] < std::max(-60.f, whole[i] - 40)) continue; float mn = 1e9f; for (int j = i - k; j < i; ++j) mn = std::min(mn, e[j]); if (e[i] - mn >= sens + (gate ? 6 : 0) && e[i] >= e[i - 1]) { int s = i; while (s > 1 && e[s - 1] < e[s] - .3 && i - s < k) --s; at.push_back(s); last = i; } } }
    void shift(int by) { last -= by; size_t w = 0; for (int s : at) if (s - by >= 0) at[w++] = s - by; at.resize(w); }
};
/** Room for the decision, reused so that nothing is allocated while audio runs. */
struct Scratch
{
    struct Cand { int a, ip; double peak, D; std::array<float, 8> sh; }; std::vector<int> all; std::vector<Cand> C, real; struct Pair { double d, drop; }; std::vector<Pair> pairs; std::vector<const Cand*> seen; Buf raw;
    void reserve(int hops) { all.reserve((size_t) hops); C.reserve((size_t) hops / 40 + 8); real.reserve((size_t) hops / 40 + 8); pairs.reserve((size_t) hops / 40 + 8); seen.reserve((size_t) hops / 40 + 8); raw.assign((size_t) hops, 0); }
};
inline double avgDb(const float* e, int N, int a, int b) { double s = 0; int n = 0; for (int i = std::max(0, a); i < std::min(N, b); ++i) { s += e[i]; ++n; } return n ? s / n : -120; }
inline double openGain(double a0, double u) { return 20 * std::log10(a0 + (1 - a0) * (.5 - .5 * std::cos(kPi * u))); }
/** Gain (dB, one value per ms) for one band. Only the part from "want" on is worked out, so live use stays light. */
inline void deriveBand(const float* env, int N, const Params& p, double amount, const std::array<const float*, 8>& fp, const std::vector<int>& cmp, const std::vector<int>* const* rises, int nRises, int want, Scratch& S, Band& out)
{
    auto ms = [](double v) { return std::max(0, (int) std::lround(v)); }; out.gain.assign((size_t) N, 0); out.tails.clear(); out.hits.clear(); out.echoMs = 0;
    S.all.clear(); for (int r = 0; r < nRises; ++r) for (int s : *rises[r]) S.all.push_back(s); std::sort(S.all.begin(), S.all.end()); auto& C = S.C; C.clear(); int lastA = -1000;
    for (int a : S.all)
    {
        if (! C.empty() && a - lastA < 40) continue; lastA = a; Scratch::Cand c { a, a, -1e9, 0, {} }; for (int q = a; q < std::min(N, a + 120); ++q) if (env[q] > c.peak) { c.peak = env[q]; c.ip = q; }
        float mx = -1e9f; const int pre = std::max(0, a - 3); for (size_t u = 0; u < cmp.size(); ++u) { const float* f = fp[(size_t) cmp[u]]; const double d = std::pow(10., f[c.ip] / 10.) - std::pow(10., f[pre] / 10.); c.sh[u] = (float) (10 * std::log10(std::max(d, 1e-12))); mx = std::max(mx, c.sh[u]); } for (size_t u = 0; u < cmp.size(); ++u) c.sh[u] = std::max(c.sh[u] - mx, -40.f); C.push_back(c);
    }
    auto sameSound = [&](const Scratch::Cand& x, const Scratch::Cand& y) { float ds[8]; int n = 0; for (size_t f = 0; f < cmp.size(); ++f) if (x.sh[f] > -30 || y.sh[f] > -30) ds[n++] = std::abs(x.sh[f] - y.sh[f]); if (! n) return false; std::sort(ds, ds + n); return (n % 2 ? ds[n / 2] : .5f * (ds[n / 2 - 1] + ds[n / 2])) <= p.echoMatch; };
    const double tol = 15, fixedD = p.echoTime > 0 ? p.echoTime : 0; double songD = fixedD; auto onGrid = [tol](double d, double D) { if (D <= 0) return false; const double k = std::round(d / D); return k >= 1 && k <= 16 && std::abs(d - k * D) <= tol; }; const int echoWin = 2000;
    if (fixedD <= 0 && p.echo > 0)
    {
        S.pairs.clear(); S.seen.clear(); for (auto& z : C) { const Scratch::Cand* h0 = nullptr; for (size_t r = S.seen.size(); r-- > 0;) { auto* h = S.seen[r]; if (z.a - h->a > echoWin) break; if (z.peak < h->peak - p.echo && sameSound(z, *h)) { h0 = h; break; } } if (h0) S.pairs.push_back({ (double) (z.a - h0->a), h0->peak - z.peak }); else S.seen.push_back(&z); }
        double best = 0; int bestN = 0; for (auto& i1 : S.pairs) { int cnt = 0; double sum = 0; for (auto& i2 : S.pairs) if (std::abs(i2.d - i1.d) <= tol && std::abs(i2.drop - i1.drop) <= 3) { ++cnt; sum += i2.d; } if (cnt > bestN) { bestN = cnt; best = sum / cnt; } } if (bestN >= 4) songD = best;
    }
    auto& real = S.real; real.clear();
    for (size_t c2 = 0; c2 < C.size(); ++c2)
    {
        auto& x = C[c2]; bool isEcho = false; Scratch::Cand* src = nullptr; if (p.echo > 0) for (size_t r = real.size(); r-- > 0;) { auto& h = real[r]; if (x.a - h.a > echoWin) break; if (x.peak < h.peak - p.echo && sameSound(x, h)) { src = &h; break; } }
        if (src) { const double d = x.a - src->a; if (onGrid(d, src->D > 0 ? src->D : songD)) isEcho = true; else if (fixedD <= 0) for (size_t m = c2 + 1; m < C.size() && C[m].a - src->a <= 2 * d + tol; ++m) if (std::abs((C[m].a - src->a) - 2 * d) <= tol && C[m].peak <= x.peak + 1.5 && sameSound(C[m], *src)) { isEcho = true; src->D = d; if (songD <= 0) songD = d; break; } }
        if (! isEcho) { out.hits.push_back({ x.a, x.ip, x.peak }); real.push_back(x); real.back().D = 0; }
    }
    const double depth = p.depth * amount / 100; out.echoMs = songD; if (depth <= .001) return;
    const int keepH = ms(p.keep), fadeH = std::max(1, ms(p.fade)), openH = std::max(3, ms(p.open)), lead = 8; const double slopeMin = 30 * p.guard / 100, kk = std::pow(2., p.curve / 100 * 2); auto& g = out.gain; auto avg = [&](int a, int b) { return avgDb(env, N, a, b); };
    for (size_t h = 0; h < out.hits.size(); ++h)
    {
        const auto& hit = out.hits[h]; const int b = h + 1 < out.hits.size() ? out.hits[h + 1].a : N; if (b + 8 < want) continue; const double P = hit.peak; int t0 = -1; bool fromFloor = false; const int from = std::max(hit.ip, hit.a + ms(p.protect));
        for (int t = from; t < b; ++t) if (env[t] <= P - p.tailStart) { t0 = t; break; } if (p.floor > -89) for (int u = from; u < b; ++u) if (env[u] <= p.floor) { if (t0 < 0 || u < t0) { t0 = u; fromFloor = true; } break; } if (t0 < 0) continue;
        if (! fromFloor && slopeMin > 0)
        {
            bool ok = false; for (int tt = t0; tt < b - 20; tt += 10)      // a level that drops and then holds is a held note, not a tail: slide on
            {
                const int wd = std::min(250, b - tt), hf = wd >> 1; if (wd < 20) break; const double e1 = avg(tt, tt + 10), e2 = avg(tt + hf - 5, tt + hf + 5), e3 = avg(tt + wd - 10, tt + wd), need = slopeMin * wd / 1000; double mn2 = 1e9, mx2 = -1e9, mnAll = 1e9; for (int w = tt; w < tt + wd; ++w) mnAll = std::min(mnAll, (double) env[w]);
                for (int w = tt + hf; w + 20 <= tt + wd; w += 5) { const double av = avg(w, w + 20); mn2 = std::min(mn2, av); mx2 = std::max(mx2, av); } if (mx2 < -1e8) mn2 = mx2 = e3; const bool hold = e3 > -85 && mx2 - mn2 <= 5 && e2 - e3 < need * .25; if (! hold && e1 - mnAll >= need) { t0 = tt; ok = true; break; }
            } if (! ok) continue;
        }
        const int iF = t0 + keepH, iE = iF + fadeH, rs = b >= N ? N + 1000000 : b - lead - openH; if (rs <= iF) continue; const int endFade = std::min(iE, rs); double gAt = 0;
        for (int m = iF; m <= std::min(N - 1, rs); ++m) { double v; if (m > endFade) v = gAt; else { v = -depth * (1 - std::pow(1 - std::min(1., (double) (m - iF) / fadeH), kk)); gAt = v; } g[(size_t) m] = (float) v; }
        if (b < N) { const double a0 = std::pow(10., gAt / 20); for (int r = 1; r <= openH && rs + r < N; ++r) g[(size_t) (rs + r)] = (float) openGain(a0, (double) r / openH); } out.tails.push_back({ t0, iF, b >= N ? N - 1 : rs, P });
    }
    const int sh = std::clamp((int) std::lround(p.smooth), 0, 6); if (! sh) return; S.raw = g; const auto& o = S.raw; const double tot = (sh + 1) * (sh + 1);
    for (int i = std::max(0, want - 8); i < N; ++i) { if (o[(size_t) i] == 0) { bool z = true; for (int k = -sh; k <= sh && z; ++k) { const int j = i + k; if (j >= 0 && j < N && o[(size_t) j] != 0) z = false; } if (z) { g[(size_t) i] = 0; continue; } } double a = 0; for (int k = -sh; k <= sh; ++k) a += o[(size_t) std::clamp(i + k, 0, N - 1)] * (double) (sh + 1 - std::abs(k)); g[(size_t) i] = (float) (a / tot); }
}
inline void octaves(int b, int nb, const std::array<double, 3>& xo, std::vector<int>& octs, std::vector<int>& cmp) { const double lo = b == 0 ? 0 : xo[(size_t) b - 1], hi = b == nb - 1 ? 1e9 : xo[(size_t) b]; octs.clear(); cmp.clear(); for (int o = 0; o < 8; ++o) { if (kOct[o] >= 500 && kOct[o] >= lo && kOct[o] < hi) octs.push_back(o); if (kOct[o] * 2 >= lo && kOct[o] / 2 < hi) cmp.push_back(o); } }
inline Band deriveOne(const Buf& env, const Analysis& a, const Params& p, double amount, const std::vector<int>& octs, const std::vector<int>& cmp) { const int N = (int) env.size(); std::array<const float*, 8> fp {}; for (size_t i = 0; i < 8; ++i) fp[i] = a.fp[i].data(); std::vector<Rises> r(octs.size() + 1); std::vector<const std::vector<int>*> q; r[0].feed(env.data(), env.data(), 0, N, p.sens); q.push_back(&r[0].at); for (size_t o = 0; o < octs.size(); ++o) { r[o + 1].gate = true; r[o + 1].feed(fp[(size_t) octs[o]], env.data(), 0, N, p.sens); q.push_back(&r[o + 1].at); } Scratch s; s.reserve(N); Band b; deriveBand(env.data(), N, p, amount, fp, cmp, q.data(), (int) q.size(), 0, s, b); return b; }
inline std::vector<Band> derive(const Analysis& a, const Params& p) { std::vector<Band> v; std::vector<int> o, c; for (int b = 0; b < a.nb; ++b) { octaves(b, a.nb, a.xo, o, c); v.push_back(deriveOne(a.envs[(size_t) b], a, p, p.amount[(size_t) b], o, c)); } return v; }

inline double hopGain(const Buf& g, double x) { const size_t i0 = (size_t) x, i1 = std::min(i0 + 1, g.size() - 1); return g[i0] + (g[i1] - (double) g[i0]) * (x - (double) i0); }
inline double lin(double db) { return db == 0 ? 1 : std::pow(10., db / 20); }
inline void render(const Analysis& a, const std::vector<Band>& d, const Params& p, const Buf& L, const Buf& R, Buf& oL, Buf& oR)
{
    oL = L; oR = R; const double mix = p.mix / 100, cen = std::clamp(p.center, 0., 100.) / 100;
    for (int b = 0; b < a.nb; ++b) { const auto& g = d[(size_t) b].gain; if (std::all_of(g.begin(), g.end(), [](float v) { return v == 0; })) continue; const auto &bl = a.bandL[(size_t) b], &br = a.bandR[(size_t) b]; for (int i = 0; i < a.n; ++i) { const double db = hopGain(g, (double) i / a.hop); if (db == 0) continue; const size_t s = (size_t) i; const double ds = (lin(db) - 1) * mix, dm = (lin(db * cen) - 1) * mix, m = .5 * (bl[s] + (double) br[s]), q = .5 * (bl[s] - (double) br[s]); oL[s] += (float) (dm * m + ds * q); oR[s] += (float) (dm * m - ds * q); } }
}

// ---------- Auto: listen and suggest
struct Advice { double tailStart, floor, keep, fade, echo, echoTime; int hits = 0; bool noise = false, clean = false, turned = false, delay = false; int gap = 0; double noiseDb = 0; };
inline Advice suggest(const Analysis& an, const Params& cur)
{
    Advice r { cur.tailStart, cur.floor, cur.keep, cur.fade, cur.echo, cur.echoTime }; const int n = (int) an.envs[0].size(); Buf env((size_t) n); for (int i = 0; i < n; ++i) { double s = 0; for (auto& e : an.envs) s += std::pow(10., e[(size_t) i] / 10.); env[(size_t) i] = (float) (10 * std::log10(s + 1e-12)); }
    std::vector<double> lv; for (int i = 0; i < n; i += 2) if (env[(size_t) i] > -100) lv.push_back(env[(size_t) i]); std::sort(lv.begin(), lv.end()); const double p10 = lv.empty() ? -120 : lv[(size_t) ((double) lv.size() * .1)]; Params q; const auto one = deriveOne(env, an, q, 100, { 3, 4, 5, 6, 7 }, { 0, 1, 2, 3, 4, 5, 6, 7 }); const auto& H = one.hits; r.hits = (int) H.size();
    std::vector<double> pk; for (auto& h : H) pk.push_back(h.peak); std::sort(pk.begin(), pk.end()); const double loud = pk.empty() ? 0 : pk[(size_t) ((double) pk.size() * .75)]; r.noiseDb = p10; if (p10 <= -88) { r.floor = -90; r.clean = true; } else if (loud - p10 >= 45) { r.floor = std::clamp(std::round(p10 + 6), -90., -55.); r.noise = true; } if (H.size() < 2) return r;
    std::vector<double> gaps, knees; for (size_t m = 0; m + 1 < H.size(); ++m) gaps.push_back(H[m + 1].a - H[m].a); auto med = [](std::vector<double> v) { std::sort(v.begin(), v.end()); return v[v.size() / 2]; };
    for (size_t h = 0; h < H.size(); ++h)
    {
        const int a = H[h].ip, end = h + 1 < H.size() ? H[h + 1].a : n; if (end - a < 120) continue; std::vector<std::pair<int, double>> sl; double mx = 0; for (int t = a; t + 10 < std::min(end, a + 1500); t += 5) { const double d = (env[(size_t) t] - (double) env[(size_t) t + 10]) / 10; sl.push_back({ t, d }); if (t < a + 60) mx = std::max(mx, d); } if (mx <= .02) continue;
        std::vector<double> late; for (size_t i = (size_t) ((double) sl.size() * .4); i < sl.size(); ++i) late.push_back(sl[i].second); const double ls = late.empty() ? 0 : std::max(0., med(late)), thr = std::max(.25 * mx, 1.6 * ls); if (thr >= .8 * mx) continue; for (size_t k = 2; k < sl.size(); ++k) if (sl[k].second < thr && sl[k - 1].second < thr) { const double drop = H[h].peak - env[(size_t) sl[k].first]; if (drop > 3) knees.push_back(drop); break; }
    }
    if (! knees.empty()) { r.tailStart = std::clamp(std::round(med(knees)), 8., 36.); r.turned = true; } const double g = med(gaps); r.gap = (int) std::lround(g); r.keep = std::clamp(std::round(g * .12), 10., 400.); r.fade = std::clamp(std::round(g * .3), 20., 1200.);
    Params t = cur; t.tailStart = r.tailStart; t.floor = r.floor; t.keep = r.keep; t.fade = r.fade; t.echoTime = 0; if (t.echo <= 0) t.echo = 8; double em = 0; for (auto& b : derive(an, t)) em = std::max(em, b.echoMs); if (em > 0) { r.echo = t.echo; r.echoTime = std::round(em); r.delay = true; } else r.echoTime = 0; return r;
}
}
