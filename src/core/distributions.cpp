#include "distributions.h"
#include <algorithm>
#include <map>
#include <tuple>
#include <limits>
#include <vector>

namespace datavance {
namespace math {

constexpr double PI = 3.14159265358979323846;
constexpr double SQRT_2PI = 2.50662827463100050242;

double log_gamma(double x) {
    if (x <= 0.0) return 0.0;
    // Lanczos approximation (g = 7)
    static const double p[] = {
        0.99999999999980993,
        676.5203681218851,
        -1259.1392167224028,
        771.32342877765313,
        -176.61502916214059,
        12.507343278686905,
        -0.138571095836524,
        9.9843695780195716e-6,
        1.5056327351493116e-7
    };
    double z = x - 1.0;
    double sum = p[0];
    for (int i = 1; i < 9; ++i) {
        sum += p[i] / (z + i);
    }
    double t = z + 7.5;
    return 0.5 * std::log(2.0 * PI) + (z + 0.5) * std::log(t) - t + std::log(sum);
}

double normal_pdf(double x) {
    return std::exp(-0.5 * x * x) / SQRT_2PI;
}

double normal_cdf(double z) {
    return 0.5 * std::erfc(-z / std::sqrt(2.0));
}

double normal_inv_cdf(double p) {
    if (p <= 0.0) return -8.0;
    if (p >= 1.0) return 8.0;
    if (p == 0.5) return 0.0;

    // Rational approximation (Beasley-Springer-Moro)
    static const double a[4] = {
        2.50662823884,
        -18.61500062529,
        41.39119773534,
        -25.44106049637
    };
    static const double b[4] = {
        -8.47351093090,
        23.08336743743,
        -21.06224101826,
        3.13082909833
    };
    static const double c[9] = {
        0.3374754822726147,
        0.9761690190917186,
        0.1607979714918209,
        0.0276438810330051,
        0.0038405729373609,
        0.0003951804142957,
        0.0000321767881768,
        0.0000002888167364,
        0.0000003960315187
    };

    double y = p - 0.5;
    if (std::abs(y) < 0.42) {
        double r = y * y;
        double x = y * (((a[3] * r + a[2]) * r + a[1]) * r + a[0]) /
                   ((((b[3] * r + b[2]) * r + b[1]) * r + b[0]) * r + 1.0);
        return x;
    }

    double r = p;
    if (y > 0.0) r = 1.0 - p;
    r = std::log(-std::log(r));
    double x = c[0] + r * (c[1] + r * (c[2] + r * (c[3] + r * (c[4] +
               r * (c[5] + r * (c[6] + r * (c[7] + r * c[8])))))));
    if (y < 0.0) x = -x;

    // Refine with Halley iteration
    double err = normal_cdf(x) - p;
    double pdf = normal_pdf(x);
    if (pdf > 1e-12) {
        x -= err / pdf * (1.0 + 0.5 * x * err / pdf);
    }
    return x;
}

// Incomplete Gamma helper series
static double gamma_series(double a, double x) {
    double sum = 1.0 / a;
    double term = sum;
    for (int n = 1; n < 200; ++n) {
        term *= x / (a + n);
        sum += term;
        if (std::abs(term) < std::abs(sum) * 1e-15) break;
    }
    return sum * std::exp(-x + a * std::log(x) - log_gamma(a));
}

// Incomplete Gamma helper continued fraction
static double gamma_cont_frac(double a, double x) {
    double b = x + 1.0 - a;
    double c = 1.0 / 1e-30;
    double d = 1.0 / b;
    double h = d;
    for (int i = 1; i < 200; ++i) {
        double an = -i * (i - a);
        b += 2.0;
        d = an * d + b;
        if (std::abs(d) < 1e-30) d = 1e-30;
        c = b + an / c;
        if (std::abs(c) < 1e-30) c = 1e-30;
        d = 1.0 / d;
        double del = d * c;
        h *= del;
        if (std::abs(del - 1.0) < 1e-15) break;
    }
    return h * std::exp(-x + a * std::log(x) - log_gamma(a));
}

double gamma_p(double a, double x) {
    if (x <= 0.0) return 0.0;
    if (x < a + 1.0) {
        return gamma_series(a, x);
    } else {
        return 1.0 - gamma_cont_frac(a, x);
    }
}

double gamma_q(double a, double x) {
    if (x <= 0.0) return 1.0;
    if (x < a + 1.0) {
        return 1.0 - gamma_series(a, x);
    } else {
        return gamma_cont_frac(a, x);
    }
}

// Continued fraction helper for incomplete beta (Numerical Recipes betacf)
static double betacf(double a, double b, double x) {
    const int MAXIT = 300;
    const double EPS = 3.0e-14;
    const double FPMIN = 1.0e-30;
    double qab = a + b;
    double qap = a + 1.0;
    double qam = a - 1.0;
    double c = 1.0;
    double d = 1.0 - qab * x / qap;
    if (std::abs(d) < FPMIN) d = FPMIN;
    d = 1.0 / d;
    double h = d;

    for (int m = 1; m <= MAXIT; ++m) {
        int m2 = 2 * m;
        double aa = (double)m * (b - m) * x / ((qam + m2) * (a + m2));
        d = 1.0 + aa * d;
        if (std::abs(d) < FPMIN) d = FPMIN;
        c = 1.0 + aa / c;
        if (std::abs(c) < FPMIN) c = FPMIN;
        d = 1.0 / d;
        h *= d * c;

        aa = -(a + m) * (qab + m) * x / ((a + m2) * (qap + m2));
        d = 1.0 + aa * d;
        if (std::abs(d) < FPMIN) d = FPMIN;
        c = 1.0 + aa / c;
        if (std::abs(c) < FPMIN) c = FPMIN;
        d = 1.0 / d;
        double del = d * c;
        h *= del;

        if (std::abs(del - 1.0) < EPS) break;
    }
    return h;
}

// Regularized incomplete beta
double beta_inc(double a, double b, double x) {
    if (x <= 0.0) return 0.0;
    if (x >= 1.0) return 1.0;

    double bt = std::exp(log_gamma(a + b) - log_gamma(a) - log_gamma(b) + a * std::log(x) + b * std::log(1.0 - x));

    if (x < (a + 1.0) / (a + b + 2.0)) {
        return bt * betacf(a, b, x) / a;
    } else {
        return 1.0 - bt * betacf(b, a, 1.0 - x) / b;
    }
}

// Chi-Square
double chi_square_cdf(double x, double df) {
    if (x <= 0.0 || df <= 0.0) return 0.0;
    return gamma_p(df * 0.5, x * 0.5);
}

double chi_square_p_value(double x, double df) {
    if (x <= 0.0 || df <= 0.0) return 1.0;
    return gamma_q(df * 0.5, x * 0.5);
}

double chi_square_inv_cdf(double p, double df) {
    if (p <= 0.0) return 0.0;
    if (p >= 1.0) return 1e6;

    // Initial guess via Wilson-Hilferty transformation
    double z = normal_inv_cdf(p);
    double h = 2.0 / (9.0 * df);
    double guess = df * std::pow(std::max(0.01, 1.0 - h + z * std::sqrt(h)), 3.0);
    if (guess <= 0.0) guess = 0.01;

    // Newton-Raphson refinement
    for (int iter = 0; iter < 50; ++iter) {
        double cdf = chi_square_cdf(guess, df);
        double err = cdf - p;
        if (std::abs(err) < 1e-12) break;
        // PDF of chi-square
        double lpdf = (df * 0.5 - 1.0) * std::log(guess) - guess * 0.5 - df * 0.5 * std::log(2.0) - log_gamma(df * 0.5);
        double pdf = std::exp(lpdf);
        if (pdf <= 1e-15) break;
        double step = err / pdf;
        guess -= step;
        if (guess <= 0.0) guess = 0.5 * (guess + step);
    }
    return guess;
}

// Student's t Distribution
double student_t_cdf(double t, double df) {
    if (df <= 0.0) return 0.5;
    double x = df / (df + t * t);
    double ib = beta_inc(df * 0.5, 0.5, x);
    if (t >= 0.0) {
        return 1.0 - 0.5 * ib;
    } else {
        return 0.5 * ib;
    }
}

double student_t_p_value(double t, double df, bool two_tailed) {
    if (df <= 0.0) return 1.0;
    // Upper tail computed directly from the incomplete beta (no 1 - cdf cancellation)
    double x = df / (df + t * t);
    double two_tail = beta_inc(df * 0.5, 0.5, x);
    two_tail = std::min(1.0, std::max(0.0, two_tail));
    return two_tailed ? two_tail : 0.5 * two_tail;
}

double student_t_inv_cdf(double p, double df) {
    if (p <= 0.0) return -1e6;
    if (p >= 1.0) return 1e6;
    if (p == 0.5) return 0.0;

    // Normal approximation for large df or initial guess
    double z = normal_inv_cdf(p);
    if (df > 1e7) return z;

    // Hill's expansion
    double g1 = (z * z + 1.0) / 4.0;
    double g2 = ((5.0 * z * z + 16.0) * z * z + 3.0) / 96.0;
    double t = z + (g1 * z) / df + (g2 * z) / (df * df);

    // Newton-Raphson refinement
    for (int iter = 0; iter < 30; ++iter) {
        double cdf = student_t_cdf(t, df);
        double err = cdf - p;
        if (std::abs(err) < 1e-12) break;
        // PDF of Student's t
        double lpdf = log_gamma((df + 1.0) * 0.5) - log_gamma(df * 0.5) - 0.5 * std::log(df * PI)
                      - (df + 1.0) * 0.5 * std::log(1.0 + t * t / df);
        double pdf = std::exp(lpdf);
        if (pdf <= 1e-15) break;
        t -= err / pdf;
    }
    return t;
}

// Fisher-Snedecor F Distribution
double f_cdf(double f, double df1, double df2) {
    if (f <= 0.0 || df1 <= 0.0 || df2 <= 0.0) return 0.0;
    double x = (df1 * f) / (df1 * f + df2);
    return beta_inc(df1 * 0.5, df2 * 0.5, x);
}

double f_p_value(double f, double df1, double df2) {
    if (f <= 0.0 || df1 <= 0.0 || df2 <= 0.0) return 1.0;
    double x2 = df2 / (df1 * f + df2);
    return std::max(0.0, std::min(1.0, beta_inc(df2 * 0.5, df1 * 0.5, x2)));
}

double f_inv_cdf(double p, double df1, double df2) {
    if (p <= 0.0) return 0.0;
    if (p >= 1.0) return 1e6;

    // Initial guess via Paulson's approximation
    double z = normal_inv_cdf(p);
    double h1 = 2.0 / (9.0 * df1);
    double h2 = 2.0 / (9.0 * df2);
    double term2 = z * std::sqrt((1.0 - h1) * (1.0 - h1) * h2 + (1.0 - h2) * (1.0 - h2) * h1 - h1 * h2 * z * z);
    double term3 = (1.0 - h2) * (1.0 - h2) - h2 * z * z;
    double f = 1.0;
    if (term3 > 0.0) {
        double y = ((1.0 - h1) * (1.0 - h2) + term2) / term3;
        f = std::max(0.01, std::pow(y, 3.0));
    }

    // Binary search / Newton refinement
    double low = 0.0001, high = std::max(100.0, f * 5.0);
    while (f_cdf(high, df1, df2) < p && high < 1e6) high *= 2.0;

    for (int iter = 0; iter < 40; ++iter) {
        double mid = 0.5 * (low + high);
        double cdf = f_cdf(mid, df1, df2);
        if (std::abs(cdf - p) < 1e-9) return mid;
        if (cdf < p) low = mid;
        else high = mid;
    }
    return 0.5 * (low + high);
}

// Studentized Range Distribution (Tukey's q)
// Port of the Copenhaver & Holland (1988) algorithm used by R's ptukey()/qtukey():
// Gauss-Legendre quadrature over the range of a normal sample (wprob) and over
// the chi distribution of the residual standard deviation (outer integral).
static double srange_wprob(double w, double rr, double cc) {
    const int nleg = 12, ihalf = 6;
    const double C1 = -30.0, C2 = -50.0, C3 = 60.0;
    const double bb = 8.0, wlar = 3.0, wincr1 = 2.0, wincr2 = 3.0;
    static const double xleg[ihalf] = {
        0.981560634246719250690549090149, 0.904117256370474856678465866119,
        0.769902674194304687036893833213, 0.587317954286617447296702418941,
        0.367831498998180193752691536644, 0.125233408511468915472441369464};
    static const double aleg[ihalf] = {
        0.047175336386511827194615961485, 0.106939325995318430960254718194,
        0.160078328543346226334652529543, 0.203167426723065921749064455810,
        0.233492536538354808760849898925, 0.249147045813402785000562436043};

    double qsqz = w * 0.5;
    if (qsqz >= bb) return 1.0;

    double pr_w = 2.0 * normal_cdf(qsqz) - 1.0;
    if (pr_w >= std::exp(C2 / cc)) pr_w = std::pow(pr_w, cc);
    else pr_w = 0.0;

    double wincr = (w > wlar) ? wincr1 : wincr2;
    double blb = qsqz;
    double binc = (bb - qsqz) / wincr;
    double bub = blb + binc;
    long double einsum = 0.0;
    double cc1 = cc - 1.0;

    for (double wi = 1; wi <= wincr; wi++) {
        long double elsum = 0.0;
        double a = 0.5 * (bub + blb);
        double b = 0.5 * (bub - blb);
        for (int jj = 1; jj <= nleg; jj++) {
            int j;
            double xx;
            if (ihalf < jj) { j = (nleg - jj) + 1; xx = xleg[j - 1]; }
            else { j = jj; xx = -xleg[j - 1]; }
            double c = b * xx;
            double ac = a + c;
            double qexpo = ac * ac;
            if (qexpo > C3) break;
            double pplus = 2.0 * normal_cdf(ac);
            double pminus = 2.0 * normal_cdf(ac - w);
            double rinsum = (pplus * 0.5) - (pminus * 0.5);
            if (rinsum >= std::exp(C1 / cc1)) {
                rinsum = (aleg[j - 1] * std::exp(-(0.5 * qexpo))) * std::pow(rinsum, cc1);
                elsum += rinsum;
            }
        }
        elsum *= (((2.0 * b) * cc) / SQRT_2PI);
        einsum += elsum;
        blb = bub;
        bub += binc;
    }

    pr_w += (double)einsum;
    if (pr_w <= std::exp(C1 / rr)) return 0.0;
    pr_w = std::pow(pr_w, rr);
    if (pr_w >= 1.0) return 1.0;
    return pr_w;
}

double studentized_range_cdf(double q, double k, double df) {
    if (q <= 0.0) return 0.0;
    if (k < 2.0) return 1.0;
    if (df < 2.0) df = 2.0;
    const double rr = 1.0, cc = k;

    const int nlegq = 16, ihalfq = 8;
    const double eps1 = -30.0, eps2 = 1.0e-14;
    const double dhaf = 100.0, dquar = 800.0, deigh = 5000.0, dlarg = 25000.0;
    static const double xlegq[ihalfq] = {
        0.989400934991649932596154173450, 0.944575023073232576077988415535,
        0.865631202387831743880467897712, 0.755404408355003033895101194847,
        0.617876244402643748446671764049, 0.458016777657227386342419442984,
        0.281603550779258913230460501460, 0.950125098376374401853193354250e-1};
    static const double alegq[ihalfq] = {
        0.271524594117540948517805724560e-1, 0.622535239386478928628438369944e-1,
        0.951585116824927848099251076022e-1, 0.124628971255533872052476282192,
        0.149595988816576732081501730547, 0.169156519395002538189312079030,
        0.182603415044923588866763667969, 0.189450610455068496285396723208};

    if (df > dlarg) return srange_wprob(q, rr, cc);

    double f2 = df * 0.5;
    double f2lf = ((f2 * std::log(df)) - (df * std::log(2.0))) - log_gamma(f2);
    double f21 = f2 - 1.0;
    double ff4 = df * 0.25;
    double ulen;
    if (df <= dhaf) ulen = 1.0;
    else if (df <= dquar) ulen = 0.5;
    else if (df <= deigh) ulen = 0.25;
    else ulen = 0.125;
    f2lf += std::log(ulen);

    double ans = 0.0, otsum = 0.0;
    for (int i = 1; i <= 50; i++) {
        otsum = 0.0;
        double twa1 = (2 * i - 1) * ulen;
        for (int jj = 1; jj <= nlegq; jj++) {
            int j;
            double t1;
            if (ihalfq < jj) {
                j = jj - ihalfq - 1;
                t1 = (f2lf + (f21 * std::log(twa1 + (xlegq[j] * ulen)))) - (((xlegq[j] * ulen) + twa1) * ff4);
            } else {
                j = jj - 1;
                t1 = (f2lf + (f21 * std::log(twa1 - (xlegq[j] * ulen)))) + (((xlegq[j] * ulen) - twa1) * ff4);
            }
            if (t1 >= eps1) {
                double qsqz;
                if (ihalfq < jj) qsqz = q * std::sqrt(((xlegq[j] * ulen) + twa1) * 0.5);
                else qsqz = q * std::sqrt(((-(xlegq[j] * ulen)) + twa1) * 0.5);
                double wprb = srange_wprob(qsqz, rr, cc);
                otsum += (wprb * alegq[j]) * std::exp(t1);
            }
        }
        if (i * ulen >= 1.0 && otsum <= eps2) break;
        ans += otsum;
    }
    if (ans > 1.0) ans = 1.0;
    if (ans < 0.0) ans = 0.0;
    return ans;
}

double studentized_range_p_value(double q, double k, double df) {
    return std::max(0.0, 1.0 - studentized_range_cdf(q, k, df));
}

double studentized_range_inv_cdf(double p, double k, double df) {
    if (p <= 0.0) return 0.0;
    if (p >= 1.0) return 1e6;
    if (k < 2.0) return 0.0;

    // Bracket the root (expanding the upper bound as needed), then bisection
    // to full double precision. The CDF is monotone in q.
    double low = 0.0, high = 8.0;
    while (studentized_range_cdf(high, k, df) < p && high < 1e5) {
        low = high;
        high *= 2.0;
    }
    for (int iter = 0; iter < 200; ++iter) {
        double mid = 0.5 * (low + high);
        if (studentized_range_cdf(mid, k, df) < p) low = mid;
        else high = mid;
        if (high - low < 1e-9 * std::max(1.0, high)) break;
    }
    return 0.5 * (low + high);
}

// Duncan's Multiple Range critical value
double duncan_critical_value(double alpha, int range_p, double df) {
    // Duncan's protection level: alpha_p = 1 - (1 - alpha)^(p - 1),
    // evaluated on the studentized range distribution with p means.
    double alpha_d = 1.0 - std::pow(1.0 - alpha, range_p - 1);
    return studentized_range_inv_cdf(1.0 - alpha_d, range_p, df);
}

// Dunnett's distribution: probability that all k |T_i| <= d, where the T_i are
// equicorrelated multivariate t (rho = 0.5, balanced design) with df degrees of
// freedom. Exact double integral evaluated with composite Gauss-Legendre rules:
//   P = int_0^inf f_S(s) int phi(z) [Phi(sqrt2*d*s + z) - Phi(-sqrt2*d*s + z)]^k dz ds
// (with rho = 0.5 the shared normal factor enters with weight 1 after scaling).
static const double GL8_X[8] = {
    -0.960289856497536, -0.796666477413627, -0.525532409916329, -0.183434642495650,
     0.183434642495650,  0.525532409916329,  0.796666477413627,  0.960289856497536};
static const double GL8_W[8] = {
     0.101228536290376,  0.222381034453374,  0.313706645877887,  0.362683783378362,
     0.362683783378362,  0.313706645877887,  0.222381034453374,  0.101228536290376};

static double dunnett_inner(double ds, int k, bool two_sided) {
    // integral over z of phi(z) * G(z)^k, z in [-8, 8]
    const int nsub = 32;
    const double zlo = -8.0, zhi = 8.0, h = (zhi - zlo) / nsub;
    double total = 0.0;
    const double r2 = std::sqrt(2.0);
    for (int s = 0; s < nsub; ++s) {
        double a = zlo + s * h, mid = a + 0.5 * h;
        for (int g = 0; g < 8; ++g) {
            double z = mid + 0.5 * h * GL8_X[g];
            double upper = normal_cdf(r2 * ds + z);
            double inner = two_sided ? (upper - normal_cdf(-r2 * ds + z)) : upper;
            if (inner <= 0.0) continue;
            total += 0.5 * h * GL8_W[g] * normal_pdf(z) * std::pow(inner, k);
        }
    }
    return total;
}

double dunnett_cdf(double d, int k_treatments, double df, bool two_sided) {
    if (d <= 0.0) return 0.0;
    if (k_treatments < 1) return 1.0;
    if (df > 1e6) return dunnett_inner(d, k_treatments, two_sided);
    // Density of S = sqrt(chi2_df / df)
    double lconst = std::log(2.0) + (df * 0.5) * std::log(df * 0.5) - log_gamma(df * 0.5);
    double sd = 1.0 / std::sqrt(2.0 * df);
    double slo = std::max(0.0, 1.0 - 12.0 * sd);
    double shi = std::min(9.0, 1.0 + 14.0 * sd);
    if (df < 30) { slo = 0.0; shi = 9.0; }
    const int nsub = 48;
    double h = (shi - slo) / nsub, total = 0.0;
    for (int s = 0; s < nsub; ++s) {
        double mid = slo + (s + 0.5) * h;
        for (int g = 0; g < 8; ++g) {
            double sv = mid + 0.5 * h * GL8_X[g];
            if (sv <= 0.0) continue;
            double fs = std::exp(lconst + (df - 1.0) * std::log(sv) - 0.5 * df * sv * sv);
            if (fs < 1e-300) continue;
            total += 0.5 * h * GL8_W[g] * fs * dunnett_inner(d * sv, k_treatments, two_sided);
        }
    }
    return std::min(1.0, std::max(0.0, total));
}

// Dunnett's critical value (comparing k treatments against 1 control)
double dunnett_critical_value(double alpha, int k_treatments, double df, bool two_sided) {
    if (k_treatments < 1) return 0.0;
    static std::map<std::tuple<double, int, double, bool>, double> known;      // the search takes seconds; the arguments repeat
    const auto id = std::make_tuple(alpha, k_treatments, df, two_sided);
    const auto found = known.find(id);
    if (found != known.end()) return found->second;
    double target = 1.0 - alpha;
    double low = 0.0, high = 4.0;
    while (dunnett_cdf(high, k_treatments, df, two_sided) < target && high < 1e3) {
        low = high;
        high *= 2.0;
    }
    for (int iter = 0; iter < 60; ++iter) {
        double mid = 0.5 * (low + high);
        if (dunnett_cdf(mid, k_treatments, df, two_sided) < target) low = mid;
        else high = mid;
        if (high - low < 1e-7) break;
    }
    return known[id] = 0.5 * (low + high);
}


std::string significance_code(double p_value) {
    if (p_value < 0.01) return "**";
    if (p_value < 0.05) return "*";
    return "ns";
}

} // namespace math
} // namespace datavance
