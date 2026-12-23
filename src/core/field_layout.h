#pragma once
// Randomized field layouts (croqui) for DIC, DBC, DQL, factorials and split plots.
// Header-only. The random number generator is R's default (Mersenne-Twister, set.seed scrambling,
// sample() with rejection sampling, R >= 3.6), so a layout drawn with seed S can be reproduced in R:
//   DIC:   set.seed(S); trt <- rep(1:t, each = r)[sample(t * r)]
//   DBC:   set.seed(S); for (k in 1:r) print(sample(t))
//   DQL:   set.seed(S); rr <- sample(t); cc <- sample(t); lab <- sample(t)
//          L <- outer(0:(t-1), 0:(t-1), "+") %% t; L <- lab[L[rr, cc] + 1]
//   Split: set.seed(S); for (k in 1:r) { pa <- sample(a); for (i in 1:a) sb <- sample(b) }

#include "i18n.h"
#include <cstdint>
#include <cmath>
#include <string>
#include <vector>
#include <sstream>
#include <algorithm>

namespace datavance {
namespace core {
namespace layout {

// ---------------------------------------------------------------
// R's random number generator
// ---------------------------------------------------------------
class RRandom {
public:
    explicit RRandom(uint32_t seed) { set_seed(seed); }

    void set_seed(uint32_t seed) {
        for (int j = 0; j < 50; ++j) seed = 69069u * seed + 1u;          // initial scrambling (RNG_Init)
        for (int j = 0; j < 625; ++j) { seed = 69069u * seed + 1u; s_[j] = seed; }
        s_[0] = 624;                                                        // FixupSeeds: mti = N
        mti_ = 624;
    }

    double unif_rand() {
        const double i2_32m1 = 2.328306437080797e-10;
        double x = genrand();
        if (x <= 0.0) return 0.5 * i2_32m1;
        if (1.0 - x <= 0.0) return 1.0 - 0.5 * i2_32m1;
        return x;
    }

    // R_unif_index: uniform integer in [0, n) by rejection sampling
    int unif_index(int n) {
        if (n <= 0) return 0;
        int bits = (int)std::ceil(std::log2((double)n));
        double dv;
        do { dv = rbits(bits); } while ((double)n <= dv);
        return (int)dv;
    }

    // sample(n): random permutation of 1..n (returned 0-based), same sequence as R
    std::vector<int> sample(int n) {
        std::vector<int> x(n), y(n);
        for (int i = 0; i < n; ++i) x[i] = i;
        if (n < 2) return x;
        int m = n;
        for (int i = 0; i < n; ++i) {
            int j = unif_index(m);
            y[i] = x[j];
            x[j] = x[--m];
        }
        return y;
    }

private:
    uint32_t s_[625];   // s_[0] = mti, s_[1..624] = mt
    int mti_ = 624;

    double genrand() {
        const int N = 624, M = 397;
        const uint32_t MATRIX_A = 0x9908b0dfu, UPPER = 0x80000000u, LOWER = 0x7fffffffu;
        static const uint32_t mag01[2] = { 0x0u, MATRIX_A };
        uint32_t* mt = s_ + 1;
        uint32_t y;
        if (mti_ >= N) {
            int kk;
            for (kk = 0; kk < N - M; ++kk) {
                y = (mt[kk] & UPPER) | (mt[kk + 1] & LOWER);
                mt[kk] = mt[kk + M] ^ (y >> 1) ^ mag01[y & 0x1u];
            }
            for (; kk < N - 1; ++kk) {
                y = (mt[kk] & UPPER) | (mt[kk + 1] & LOWER);
                mt[kk] = mt[kk + (M - N)] ^ (y >> 1) ^ mag01[y & 0x1u];
            }
            y = (mt[N - 1] & UPPER) | (mt[0] & LOWER);
            mt[N - 1] = mt[M - 1] ^ (y >> 1) ^ mag01[y & 0x1u];
            mti_ = 0;
        }
        y = mt[mti_++];
        y ^= (y >> 11);
        y ^= (y << 7) & 0x9d2c5680u;
        y ^= (y << 15) & 0xefc60000u;
        y ^= (y >> 18);
        s_[0] = (uint32_t)mti_;
        return (double)y * 2.3283064365386963e-10;
    }

    double rbits(int bits) {
        int64_t v = 0;
        for (int n = 0; n <= bits; n += 16) {
            int v1 = (int)std::floor(unif_rand() * 65536);
            v = 65536 * v + v1;
        }
        const int64_t one64 = 1;
        return (double)(v & ((one64 << bits) - 1));
    }
};

// ---------------------------------------------------------------
// Layouts
// ---------------------------------------------------------------
enum class Design { DIC = 0, DBC = 1, DQL = 2, FactorialDIC = 3, FactorialDBC = 4, SplitPlot = 5 };

struct Factor {
    std::string name;                 // "Trat", "Adubo", "Dose"...
    std::vector<std::string> levels;
};

struct Plot {
    std::string number;               // "7", "203", "203.2" (split-plot subplot)
    int block = 0;                    // 0-based block (DBC, factorial DBC, split); row in DQL
    int row = 0, col = 0;             // position in the field drawing (0-based)
    int a = 0, b = -1;                // level of the treatment / factor A and factor B (-1 = none)
};

struct FieldLayout {
    Design design = Design::DIC;
    uint32_t seed = 0;
    Factor fa, fb;
    int reps = 0;                     // replicates (DIC) or blocks
    int rows = 0, cols = 0;           // drawing grid
    std::vector<Plot> plots;          // in field order (the order of the field book)
    std::string error;
};

inline std::string treatment_label(const FieldLayout& L, const Plot& p) {
    std::string s = p.a >= 0 && p.a < (int)L.fa.levels.size() ? L.fa.levels[p.a] : "?";
    if (p.b >= 0 && p.b < (int)L.fb.levels.size()) s += " x " + L.fb.levels[p.b];
    return s;
}

// t treatments (or a x b combinations) and r replicates/blocks; dic_cols = columns of the DIC drawing
inline FieldLayout generate(Design d, const Factor& fa, const Factor& fb, int r, uint32_t seed, int dic_cols = 0) {
    FieldLayout L;
    L.design = d; L.seed = seed; L.fa = fa; L.fb = fb; L.reps = r;
    bool two = d == Design::FactorialDIC || d == Design::FactorialDBC || d == Design::SplitPlot;
    int a = (int)fa.levels.size(), b = two ? (int)fb.levels.size() : 1;
    if (!two) L.fb.levels.clear();
    int t = a * b;
    if (a < 2 || (two && b < 2)) { L.error = two ? tr("rep.informe_pelo_menos_2_niveis_em_cada_fator") : tr("rep.informe_pelo_menos_2_tratamentos"); return L; }
    if (d != Design::DQL && r < 2) { L.error = tr("rep.informe_pelo_menos_2_repeticoes_ou_blocos"); return L; }
    if (t > 400 || (long)t * std::max(r, 1) > 5000) { L.error = tr("rep.experimento_grande_demais_para_o_croqui"); return L; }
    RRandom rng(seed);
    auto combo = [&](int k, Plot& p) { p.a = two ? k / b : k; p.b = two ? k % b : -1; };

    if (d == Design::DIC || d == Design::FactorialDIC) {
        int n = t * r;
        std::vector<int> base(n);
        for (int i = 0; i < n; ++i) base[i] = i / r;                  // rep(1:t, each = r)
        std::vector<int> perm = rng.sample(n);
        int cols = dic_cols > 0 ? dic_cols : (r >= 2 && r <= 12 ? r : std::max(2, (int)std::ceil(std::sqrt((double)n))));
        L.cols = std::min(cols, n);
        L.rows = (n + L.cols - 1) / L.cols;
        for (int i = 0; i < n; ++i) {
            Plot p;
            p.number = std::to_string(i + 1);
            p.row = i / L.cols; p.col = i % L.cols;
            combo(base[perm[i]], p);
            L.plots.push_back(p);
        }
    } else if (d == Design::DBC || d == Design::FactorialDBC) {
        L.rows = r; L.cols = t;
        for (int k = 0; k < r; ++k) {
            std::vector<int> perm = rng.sample(t);
            for (int i = 0; i < t; ++i) {
                Plot p;
                p.number = std::to_string((k + 1) * 100 + i + 1);
                p.block = k; p.row = k; p.col = i;
                combo(perm[i], p);
                L.plots.push_back(p);
            }
        }
    } else if (d == Design::DQL) {
        if (t > 20) { L.error = tr("rep.o_quadrado_latino_aceita_no_maximo_20"); return L; }
        L.reps = t; L.rows = t; L.cols = t;
        std::vector<int> rr = rng.sample(t), cc = rng.sample(t), lab = rng.sample(t);
        for (int i = 0; i < t; ++i)
            for (int j = 0; j < t; ++j) {
                Plot p;
                p.number = std::to_string((i + 1) * 100 + j + 1);
                p.block = i; p.row = i; p.col = j;
                p.a = lab[(rr[i] + cc[j]) % t];
                L.plots.push_back(p);
            }
    } else { // Split plot in blocks: A in the plots, B in the subplots
        L.rows = r; L.cols = a;
        for (int k = 0; k < r; ++k) {
            std::vector<int> pa = rng.sample(a);
            for (int i = 0; i < a; ++i) {
                std::vector<int> sb = rng.sample(b);
                for (int j = 0; j < b; ++j) {
                    Plot p;
                    p.number = std::to_string((k + 1) * 100 + i + 1) + "." + std::to_string(j + 1);
                    p.block = k; p.row = k; p.col = i;
                    p.a = pa[i]; p.b = sb[j];
                    L.plots.push_back(p);
                }
            }
        }
    }
    return L;
}

// Parses "4", "Ureia; Sulfato; Nitrato" or "Dose: 0; 50; 100" (a bare number n gives prefix1..prefixn)
inline Factor parse_factor(const std::string& text, const std::string& default_name, const std::string& prefix) {
    auto trim = [](std::string x) {
        size_t i = x.find_first_not_of(" \t\r\n");
        if (i == std::string::npos) return std::string();
        size_t j = x.find_last_not_of(" \t\r\n");
        return x.substr(i, j - i + 1);
    };
    Factor f;
    f.name = default_name;
    std::string s = text;
    size_t colon = s.find(':');
    if (colon != std::string::npos) {
        std::string nm = trim(s.substr(0, colon));
        if (!nm.empty()) f.name = nm;
        s = s.substr(colon + 1);
    }
    std::string body = trim(s);
    bool all_digits = !body.empty() && std::all_of(body.begin(), body.end(), [](char c) { return c >= '0' && c <= '9'; });
    if (all_digits && body.size() <= 3) {
        int n = std::stoi(body);
        for (int i = 1; i <= n; ++i) f.levels.push_back(prefix + std::to_string(i));
        return f;
    }
    std::string cur;
    for (char c : body) {
        if (c == ';' || c == '\n' || c == '\t') { std::string x = trim(cur); if (!x.empty()) f.levels.push_back(x); cur.clear(); }
        else cur += c;
    }
    std::string x = trim(cur);
    if (!x.empty()) f.levels.push_back(x);
    return f;
}

} // namespace layout
} // namespace core
} // namespace datavance
