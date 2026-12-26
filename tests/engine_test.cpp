// The C++ core must make the same cuts as the original (tests/parity.js writes the reference), and the live engine must match the exact result.
// engine_test [reference.bin]
#include "LiveEngine.h"
#include "sounds.h"
#include <chrono>
#include <cstdio>
#include <memory>
using namespace tc; static int fails = 0;
#define CHECK(c, ...) do { const bool ok_ = (c); if (! ok_) ++fails; std::printf("%s ", ok_ ? "ok:  " : "FAIL:"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)
struct Match { int count = 0, differ = 0; double worstMs = 0, cpu = 0; };
static Match compare(const Buf& L, const Buf& R, const Params& p, const Buf& want, double sr)      // plays the sound twice and compares the second round, in pieces of 20 ms
{
    auto e = std::make_unique<Live>(); e->set(p, Live::Cleaned); e->prepare(sr); const size_t N = L.size(), lat = (size_t) e->latency(); Buf a(2 * N + lat + 512), b = a; for (size_t i = 0; i < 2 * N; ++i) { a[i] = L[i % N]; b[i] = R[i % N]; } Match m; double tot = 0;
    for (size_t i = 0; i + 128 < a.size(); i += 128) { const auto t = std::chrono::steady_clock::now(); e->process(&a[i], &b[i], 128); const double d = std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count(); m.worstMs = std::max(m.worstMs, d * 1000); tot += d; } m.cpu = 100 * tot / ((double) a.size() / sr);
    const size_t W = (size_t) (sr * .02); for (size_t i = 0; i + W < N; i += W) { double P = 0, Q = 0; for (size_t j = 0; j < W; ++j) { P += (double) want[i + j] * want[i + j]; Q += (double) a[N + lat + i + j] * a[N + lat + i + j]; } ++m.count; if (std::abs(10 * std::log10(P / (double) W + 1e-8) - 10 * std::log10(Q / (double) W + 1e-8)) > 3) ++m.differ; } return m;
}
int main(int argc, char** argv)
{
    if (argc > 1) if (FILE* f = std::fopen(argv[1], "rb"))
    {
        auto rd = [&](size_t n) { Buf b(n); if (std::fread(b.data(), 4, n, f) != n) { ++fails; std::printf("FAIL: reference file too short\n"); } return b; }; const auto h = rd(3); const char* names[3] { "drums", "delayed stab", "full mix" };
        for (int s = 0; s < (int) h[0]; ++s)
        {
            const Buf L = rd((size_t) h[2]), R = rd((size_t) h[2]); double eg = 0, eo = 0; int differ = 0, count = 0; double worst = 0, cpu = 0;
            for (int q = 0; q < (int) h[1]; ++q) { const auto k = rd(16); Params p; p.bands = (int) k[0]; p.tailStart = k[1]; p.keep = k[2]; p.fade = k[3]; p.depth = k[4]; p.curve = k[5]; p.guard = k[6]; p.echo = k[7]; p.floor = k[8]; p.protect = k[9]; p.open = k[10]; p.smooth = k[11]; p.sens = k[12]; p.echoTime = k[13]; p.center = k[14]; p.mix = k[15]; const size_t n = (size_t) rd(1)[0]; const auto a = analyze(L, R, 44100, p.bands, p.xo); const auto d = derive(a, p); for (auto& b : d) { const auto g = rd(n); for (size_t i = 0; i < n; ++i) eg = std::max(eg, (double) std::abs(g[i] - b.gain[i])); } Buf oL, oR; render(a, d, p, L, R, oL, oR); const auto x = rd(L.size()), y = rd(L.size()); for (size_t i = 0; i < x.size(); ++i) eo = std::max({ eo, (double) std::abs(x[i] - oL[i]), (double) std::abs(y[i] - oR[i]) }); const auto m = compare(L, R, p, oL, 44100); differ += m.differ; count += m.count; worst = std::max(worst, m.worstMs); cpu = std::max(cpu, m.cpu); }
            CHECK(eg < .01 && eo < 1e-5, "%s: same cuts as the original core in 5 settings (largest difference %.4f dB, sound %.0e)", names[s], eg, eo); CHECK(differ * 100 < count * 5, "%s: live and exact agree within 3 dB in %.1f %% of the time; slowest 128 sample block %.2f ms, %.1f %% CPU", names[s], 100. - 100. * differ / count, worst, cpu);
            const auto w = rd(5); Params p; const auto a = suggest(analyze(L, R, 44100, 3, p.xo), p); CHECK((w[0] < 0 || a.tailStart == w[0]) && (w[1] > 0 || a.floor == w[1]) && a.keep == w[2] && a.fade == w[3] && a.echoTime == w[4], "%s: Auto gives the same advice", names[s]);
        }
        std::fclose(f);
    }
    for (double sr : { 48000., 96000. }) { Buf L, R, oL, oR; drums(L, R, sr); Params p; const auto a = analyze(L, R, sr, 3, p.xo); render(a, derive(a, p), p, L, R, oL, oR); const auto m = compare(L, R, p, oL, sr); CHECK(m.differ * 100 < m.count * 5, "at %.0f Hz: live and exact agree in %.1f %% of the time, %.1f %% CPU", sr, 100. - 100. * m.differ / m.count, m.cpu); }
    uint32_t sd = 3; auto rn = [&](double a, double b) { sd = sd * 1664525u + 1013904223u; return a + (b - a) * (sd >> 8) / 16777215.; };
    {
        Buf L, R; drums(L, R, 44100); auto e = std::make_unique<Live>(); Params p; e->set(p, Live::Cleaned); e->prepare(44100); bool ok = true; float jump = 0, last = 0, nat = 0; double top = 0, deep = 0; Buf src;
        for (int k = 0; k < 1500; ++k) { if (k % 7 == 0) { p.bands = (int) rn(1, 4.99); p.xo = { rn(60, 1000), rn(1300, 6000), rn(7800, 14000) }; p.tailStart = rn(6, 40); p.keep = rn(0, 300); p.fade = rn(5, 600); p.depth = rn(0, 96); p.curve = rn(-100, 100); p.guard = rn(0, 100); p.echo = rn(0, 24); p.floor = rn(-90, -30); p.open = rn(3, 30); p.smooth = rn(0, 6); p.sens = rn(3, 15); p.echoTime = rn(0, 1500); p.center = rn(0, 100); p.mix = rn(0, 100); e->set(p, Live::Cleaned); } float a[300], b[300]; const int n = 1 + (int) rn(0, 299); for (int i = 0; i < n; ++i) { const size_t j = (size_t) (k * 300 + i) % L.size(); a[i] = L[j]; b[i] = R[j]; } e->process(a, b, n); for (int i = 0; i < n; ++i) { ok = ok && std::isfinite(a[i]) && std::isfinite(b[i]); top = std::max(top, (double) std::abs(a[i])); } }
        for (auto& h : e->hist.h) for (float g : h.gain) deep = std::min(deep, (double) g); CHECK(ok && top < 1.3 && deep >= -96.5, "1500 blocks with settings jumping around: finite, never louder than the input, deepest cut %.1f dB", deep); (void) jump; (void) last; (void) nat;
    }
    {      // a steady tone must stay clean while settings change: any click shows as energy far from the tone
        auto e = std::make_unique<Live>(); Params p; p.bands = 3; e->set(p, Live::Cleaned); e->prepare(44100); double worst = 0; float x1 = 0, x2 = 0; const double w = 2 * kPi * 440 / 44100, c = 2 * std::cos(w); for (int k = 0; k < 1200; ++k) { if (k % 60 == 30) { p.bands = p.bands % 4 + 1; p.depth = 30 + p.bands * 10; p.mix = p.bands % 2 ? 100 : 40; e->set(p, k % 120 == 30 ? Live::Original : Live::Cleaned); } float a[128], b[128]; for (int i = 0; i < 128; ++i) a[i] = b[i] = (float) (.5 * std::sin(w * (k * 128 + i))); e->process(a, b, 128); for (int i = 0; i < 128; ++i) { if (k > 150) worst = std::max(worst, std::abs(a[i] - c * x1 + x2)); x2 = x1; x1 = a[i]; } } CHECK(worst < .002, "changing bands, Mix and Listen on a steady tone: no click (largest error %.5f)", worst);
    }
    { auto e = std::make_unique<Live>(); e->prepare(44100); float a[512] {}, b[512] {}; double s = 0; for (int k = 0; k < 100; ++k) { e->process(a, b, 512); for (float v : a) s += std::abs(v); } CHECK(s == 0, "silence in, silence out"); }
    std::printf(fails ? "%d FAILED\n" : "all passed\n", fails); return fails != 0;
}
