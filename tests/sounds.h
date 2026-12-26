// Made-up test sounds: drums with a room reverb, and stabs with a ping-pong delay.
#pragma once
#include "TailCore.h"
#include <cstdint>
struct Noise { uint32_t s = 1; double operator()() { s = s * 1664525u + 1013904223u; return s / 4294967296. * 2 - 1; } };
template <class F> inline void add(tc::Buf& L, tc::Buf& R, double t, double len, double sr, F f) { const size_t i0 = (size_t) std::lround(t * sr); for (size_t i = 0; i < (size_t) (len * sr) && i0 + i < L.size(); ++i) { double l = 0, r = 0; f((double) i / sr, l, r); L[i0 + i] += (float) l; R[i0 + i] += (float) r; } }
inline void drums(tc::Buf& L, tc::Buf& R, double sr, int beats = 16)
{
    const double B = .46875; L.assign((size_t) (beats * B * sr), 0); R = L; Noise n; n.s = 11;
    for (int b = 0; b < beats; ++b)
    {
        const double t = .02 + b * B; if (b % 2 == 0) { double ph = 0; add(L, R, t, .35, sr, [&](double x, double& l, double& r) { ph += 2 * tc::kPi * (48 + 110 * std::exp(-x / .025)) / sr; l = r = .6 * std::exp(-x / .11) * std::sin(ph); }); }
        if (b % 4 == 2) { double lp = 0, a = 0, c = 0; add(L, R, t, .22, sr, [&](double x, double& l, double& r) { lp += (n() - lp) * .7; l = r = .3 * std::exp(-x / .06) * (lp * .8 + .5 * std::sin(2 * tc::kPi * 190 * x)); }); add(L, R, t, 2.1, sr, [&](double x, double& l, double& r) { const double e = .12 * std::exp(-x * 6.9078 / 1.8); a += (n() - a) * .45; c += (n() - c) * .45; l = e * a; r = e * c; }); }
        double h = 0; add(L, R, t + B / 2, .05, sr, [&](double x, double& l, double& r) { const double q = n(), y = q - h; h = q; l = .13 * std::exp(-x / .012) * y; r = l * .9; });
    }
}
