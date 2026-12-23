#pragma once

#include <cmath>
#include <string>

namespace datavance {
namespace math {

// Logarithm of Gamma function
double log_gamma(double x);

// Standard Error Function and Normal Distribution
double normal_pdf(double x);
double normal_cdf(double z);
double normal_inv_cdf(double p);

// Incomplete Gamma Functions
double gamma_p(double a, double x); // Regularized lower incomplete gamma: P(a, x)
double gamma_q(double a, double x); // Regularized upper incomplete gamma: Q(a, x) = 1 - P(a, x)

// Incomplete Beta Function
double beta_inc(double a, double b, double x); // Regularized incomplete beta: I_x(a, b)

// Chi-Square Distribution
double chi_square_cdf(double x, double df);
double chi_square_p_value(double x, double df);
double chi_square_inv_cdf(double p, double df);

// Student's t Distribution
double student_t_cdf(double t, double df);
double student_t_p_value(double t, double df, bool two_tailed = true);
double student_t_inv_cdf(double p, double df);

// Fisher-Snedecor F Distribution
double f_cdf(double f, double df1, double df2);
double f_p_value(double f, double df1, double df2);
double f_inv_cdf(double p, double df1, double df2);

// Studentized Range Distribution (Tukey q)
double studentized_range_cdf(double q, double k, double df);
double studentized_range_p_value(double q, double k, double df);
double studentized_range_inv_cdf(double p, double k, double df);

// Duncan's Multiple Range critical value
double duncan_critical_value(double alpha, int range_p, double df);

// Dunnett's distribution CDF: P(max |T_i| <= d) for k comparisons with a control (rho = 0.5)
double dunnett_cdf(double d, int k_treatments, double df, bool two_sided = true);

// Dunnett's test critical value (comparing k treatments against 1 control)
double dunnett_critical_value(double alpha, int k_treatments, double df, bool two_sided = true);

// Significance code helper: "**" (p < 0.01), "*" (p < 0.05), "ns" (p >= 0.05)
std::string significance_code(double p_value);

} // namespace math
} // namespace datavance
