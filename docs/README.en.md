# <img src="../src/resources/logo.png" width="44" height="44" alt="DataVance logo" align="center" /> DataVance — Statistical Analysis & Intelligence

🌐 [Português (BR)](../README.md) | **English** | [Español](README.es.md)

[![Platform](https://img.shields.io/badge/Platform-Windows%2011%20%7C%20Windows%2010%20(64--bit)-1F3864?logo=windows&logoColor=white)](instalacao.md)
[![Language](https://img.shields.io/badge/Language-Native%20C%2B%2B%20(Win32%20%2F%20GDI%2B)-00599C?logo=c%2B%2B&logoColor=white)](instalacao.md)
[![Compiler](https://img.shields.io/badge/Compiler-MinGW--w64%20GCC%2014.1-333333)](instalacao.md)
[![Charts](https://img.shields.io/badge/Charts-PNG%20300%20DPI%20%7C%20SVG%20%7C%20PDF-0078D4)](graficos.md)
[![Tests](https://img.shields.io/badge/Tests-100%25%20Passing-success)](../src/test_runner.cpp)
[![License](https://img.shields.io/badge/License-MIT%20(free%20to%20use)-green)](../LICENSE)
[![Documentation](https://img.shields.io/badge/Documentation-Full%20Manual%20(pt--BR)-informational)](index.md)

**DataVance — Statistical Analysis & Intelligence** is a statistical computing and analysis platform written in native **C++ (64-bit)** for Windows 11 and Windows 10. Designed with decimal mathematical rigor and an ergonomic interface based on **Windows 11 Fluent Design**, it serves researchers, graduate students, professors, agronomists, biologists, engineers and analysts of experimental data.

It runs as a standalone application with no expiration locks, performs in-memory analyses in milliseconds, and produces ANOVA tables, letter groupings and scientific charts ready for publication in international journals.

The interface, reports, charts and manual are available in **Portuguese (BR)**, **English** and **Spanish**. The language is changed in the selector at the top right corner, without restarting the program, and the choice is remembered for the next time.

---

## 📑 Official Technical Documentation

The program has a full manual in English: press **F1**, or open the **Manual and Help** section. The documents in the [`docs/`](index.md) folder, listed below, are written **in Portuguese**:

| Category | Document | Main content |
| :--- | :--- | :--- |
| **Manual** | [**DataVance Manual**](manual.md) | When to use each analysis, how to build the table, how to read the result and common mistakes. Same text as the program (F1 key). |
| **Getting started** | [**Installation and Compilation**](instalacao.md) | Requirements, installation by script, compilation with `build.bat` and tests. |
| **Getting started** | [**First Steps Guide**](primeiros-passos.md) | Quick step-by-step tutorial to run your first ANOVA and create charts. |
| **Interface** | [**Graphical Interface Manual**](interface.md) | Side navigation, 11 sections, reports, shortcuts and Fluent Design. |
| **Data** | [**Data and the Rio Engine**](dados-e-importacao.md) | Import of more than 20 formats, web spreadsheets, conversion and transformations. |
| **Experimentation** | [**Experimental Designs**](delineamentos-experimentais.md) | Principles of replication, randomization, blocking and trial planning. |
| **Experimentation** | [**Analysis of Variance (ANOVA)**](anova.md) | Equations, ANOVA tables and examples for CRD, RCBD, Latin square, factorials and split-plots. |
| **Means** | [**Mean Comparison Tests**](testes-de-medias.md) | Tukey (HSD), Scott-Knott, Duncan, Dunnett, SNK and t test with letter groupings. |
| **Modeling** | [**Polynomial Regression and Correlation**](regressao-e-correlacao.md) | 1st to 4th degree polynomials, regression ANOVA, critical points and Pearson's $r$. |
| **Statistics** | [**Descriptive Statistics**](estatistica-descritiva.md) | Mean, median, mode, quantiles, dispersion, skewness ($C_s$) and kurtosis ($K_k$). |
| **Statistics** | [**Normality Tests**](testes-de-normalidade.md) | Shapiro-Wilk (Royston's algorithm AS 181) and Kolmogorov-Smirnov. |
| **Nonparametric** | [**Nonparametric Tests**](testes-nao-parametricos.md) | Mann-Whitney U, Kruskal-Wallis (with Dunn's post-hoc test), Friedman, Cochran and Bartlett. |
| **Multivariate** | [**Multivariate Analysis (PCA and AHP)**](analise-multivariada.md) | Jacobi spectral decomposition, eigenvalues, eigenvectors, scree plot and Saaty's AHP. |
| **Communication** | [**Scientific Charts**](graficos.md) | GDI+ rendering, error bars ($\pm SE$), letters above the bars and fitted curves. |
| **Communication** | [**Exporting Results**](exportacao-de-resultados.md) | PNG (300 DPI), JPEG (95%), vector SVG, native PDF, TXT and HTML files. |
| **Foundations** | [**Statistical Interpretation Guide**](interpretacao-estatistica.md) | p-values, significance vs. practical relevance, multiplicity and good practices. |
| **Support** | [**Troubleshooting**](solucao-de-problemas.md) | Startup failures, locked files and compilation problems. |
| **Support** | [**Frequently Asked Questions (FAQ)**](perguntas-frequentes.md) | Common questions about licensing, academic citation and offline use. |
| **Transparency** | [**Known Limitations**](limitacoes-conhecidas.md) | Scope of the software, format requirements and mathematical limits. |
| **Reference** | [**Statistical Glossary**](glossario.md) | Dictionary of technical terms, acronyms and definitions. |

---

## 🔬 Implemented and Verified Features

All the methods below were inspected directly in the C++ source code and passed the automated validation suite (`bin/test_runner.exe`):

| Module | Feature | Main inputs | Main outputs | Status |
| :--- | :--- | :--- | :--- | :---: |
| **ANOVA** | Completely Randomized Design (CRD) | Treatments ($k$) and replications ($r$) | DF, SS, MS, F calc, F crit (5% and 1%), p-value, CV% | **Implemented and verified** |
| **ANOVA** | Randomized Complete Block Design (RCBD) | Treatments ($k$) and blocks ($b$) | Treatment and block effects, residual, CV% | **Implemented and verified** |
| **ANOVA** | Latin Square Design | Balanced $t \times t$ matrix | Treatment, row and column effects, and residual | **Implemented and verified** |
| **ANOVA** | $A \times B$ factorial experiment | Levels of A, levels of B, replications | Main effects (A, B), $A \times B$ interaction, blocks | **Implemented and verified** |
| **ANOVA** | Split-Plot | Levels of A, levels of B, blocks | Effect of A (Error A), B and $A \times B$ (Error B), CV(A)% and CV(B)% | **Implemented and verified** |
| **ANOVA** | $A \times B \times C$ factorial and factorial + control | Factors, replications or blocks | Two-way and three-way interactions with breakdown; factorial vs. control and Dunnett | **Implemented and verified** |
| **ANOVA** | Split-plot in time (repeated measures) | Treatment, time, block | Mauchly, Greenhouse-Geisser, Huynh-Feldt, multivariate tests, time profiles | **Implemented and verified** |
| **ANOVA** | Joint analysis of locations or years | Location, treatment, block | Individual analyses, homogeneity of the residuals, joint table | **Implemented and verified** |
| **ANOVA** | Covariance (ANCOVA) in CRD and RCBD | Treatment, covariate, response | Parallelism of the lines, adjusted means with Tukey | **Implemented and verified** |
| **ANOVA** | Missing plots in RCBD, Latin square and factorial | NA value in the table | Least squares estimate, type II SS | **Implemented and verified** |
| **ANOVA** | Regression on quantitative treatments | Numeric levels | Linear, quadratic and cubic effects, and deviations | **Implemented and verified** |
| **ANOVA** | Diagnostics, Box-Cox, effect size and power | ANOVA residuals | Shapiro-Wilk, Bartlett, Levene, lambda with CI, eta², omega², Cohen's f | **Implemented and verified** |
| **Means** | Tukey's test (HSD) | $\alpha$ level (5% or 1%), ANOVA residual | Tukey's HSD, critical value $q$, letter grouping (`a`, `b`) | **Implemented and verified** |
| **Means** | Scott-Knott test | $\alpha$ level, treatment means | Optimal maximum likelihood partition ($\lambda_0$), disjoint groups | **Implemented and verified** |
| **Means** | Duncan's test | $\alpha$ level, stepwise ranges | Critical difference per range $p$, letter grouping | **Implemented and verified** |
| **Means** | Dunnett's test | $\alpha$ level, index of the control treatment | Dunnett's critical value, treatments vs. control | **Implemented and verified** |
| **Means** | SNK test (Student-Newman-Keuls) | $\alpha$ level, ANOVA residual | Stepwise critical ranges, letter grouping | **Implemented and verified** |
| **Means** | Student's t test (Fisher's LSD) | $\alpha$ level, ANOVA residual | LSD from the $t$ quantile, individual comparisons | **Implemented and verified** |
| **Means** | Bonferroni, Scheffé, Games-Howell and Waller-Duncan | ANOVA residual or the variance of each treatment | Letter grouping | **Implemented and verified** |
| **Means** | Contrasts and replication planning | Groups or coefficients; difference and power | F, p, Scheffé's p, orthogonality; replications needed | **Implemented and verified** |
| **Regression** | Mitscherlich, Logistic, Gompertz, Linear-plateau and Quadratic-plateau | Ordered pairs $(X, Y)$ | Parameters with standard error, $R^2$, AIC, BIC and model comparison | **Implemented and verified** |
| **Regression** | 1st to 4th degree polynomials | Ordered pairs $(X, Y)$ | Fitted equation, coefficients with error and t test, regression ANOVA | **Implemented and verified** |
| **Regression** | Coefficients of determination | Data and fitted values | $R^2$ and adjusted $R^2$ ($R^2_{\text{adj}}$) | **Implemented and verified** |
| **Regression** | Critical point of the parabola | Fitted quadratic model ($b_2 \ne 0$) | Coordinates $(X_{\text{crit}}, Y_{\text{crit}})$, classified as maximum or minimum | **Implemented and verified** |
| **Regression** | Pearson's linear correlation ($r$) | Ordered pairs $(X, Y)$ | Coefficient $r$, t test of significance, critical $r$ at 5% and 1% | **Implemented and verified** |
| **Descriptive** | Sample summary measures | Quantitative data vector | $N$, mean, median, mode, minimum, maximum, quartiles, IQR, $s^2$, $s$, $SE$, $CV\%$ | **Implemented and verified** |
| **Descriptive** | Shape moments | Data vector | Standardized skewness ($C_s$) and excess kurtosis ($K_k$) | **Implemented and verified** |
| **Normality** | Shapiro-Wilk test ($W$) | Samples ($3 \le n \le 2000$) | $W$ statistic, $Z$ normalization (Royston's algorithm AS 181), p-value | **Implemented and verified** |
| **Normality** | Kolmogorov-Smirnov test ($D$) | Data vector | $D$ statistic of empirical discrepancy and p-value | **Implemented and verified** |
| **Nonparam.** | Mann-Whitney (U test) | 2 independent samples | $U$ statistic, rank sums, normal approximation $Z$ with continuity correction | **Implemented and verified** |
| **Nonparam.** | Kruskal-Wallis ($H$) with Dunn | $k \ge 3$ independent samples | $H$ statistic adjusted for ties + Dunn's pairwise post-hoc test with Bonferroni | **Implemented and verified** |
| **Nonparam.** | Friedman's test | $k$ treatments in $b$ blocks | $\chi_r^2$ statistic based on ranks within blocks and p-value | **Implemented and verified** |
| **Nonparam.** | Cochran's test ($Q$) | Binary matrix ($0$ and $1$) in blocks | $Q$ statistic for paired proportions and p-value | **Implemented and verified** |
| **Nonparam.** | Bartlett's test | $k$ independent samples | Statistic of homogeneity of variances (homoscedasticity) | **Implemented and verified** |
| **Multivariate** | Principal Component Analysis (PCA) | Multivariate data matrix | Correlation/covariance matrix, eigenvalues, eigenvectors, scores, scree plot | **Implemented and verified** |
| **Multivariate** | Correlation matrix (Pearson or Spearman) | One variable per column | $r$, adjusted p (Holm, Bonferroni, FDR) and heat map | **Implemented and verified** |
| **Planning** | Field layout and randomization | Treatments, replications, seed | Map of the area, field book and equivalent R command | **Implemented and verified** |
| **Multivariate** | Thomas Saaty's AHP method | Built-in example ($4 \times 4$) | Normalized priority vector, $\lambda_{\max}$, $CI$, $RI$ and Consistency Ratio ($CR$) | **Implemented and verified** |
| **Data** | Rio engine (multi-format reading) | Local files (.csv, .xlsx, .dbf, etc.) | Dynamic format detection, batch import and synchronization | **Implemented and verified** |
| **Data** | Web and Google Sheets import | Public URL or spreadsheet | Download through Windows WinINet and table extraction | **Implemented and verified** |
| **Data** | Clipboard | Cells copied from Excel or Calc | Tab parsing and instant loading | **Implemented and verified** |
| **Charts** | Scientific rendering (GDI+) | ANOVA, regression and PCA results | Charts with error bars ($\pm SE$), Tukey letters and grid lines | **Implemented and verified** |
| **Export** | Scientific image export | Active chart panel | **PNG at 300 DPI**, JPEG at 95%, **vector SVG**, **vector PDF 1.4** | **Implemented and verified** |
| **Export** | Report export | Active text viewer | Word document (`.docx`) with tables, text copy, TXT files (UTF-8) and HTML pages | **Implemented and verified** |
| **AI Assistant** | Optional interpretation and writing with local or cloud AI | Open report and a server compatible with the OpenAI API (LM Studio, Ollama, OpenAI, Gemini and others) | Text in Portuguese, English or Spanish, with its numbers checked against the report; the AI does no calculations | **Implemented and verified** |

---

## 💻 System Requirements

### To Run the Software
- **Operating system**: Windows 11 or Windows 10 (version 2004 or later recommended).
- **Architecture**: x86_64 processor (64-bit).
- **RAM**: at least 128 MB (typical use while running: ~20 MB).
- **Disk space**: 50 MB available.
- **Runtime**: **no additional runtime is required** to use the native formats (CSV, TSV, DBF, JSON, XML, HTML, ARFF, DIF, YAML).
- *(Optional)*: R (version 4.0+) installed, if you want to import commercial binary formats (`.xlsx`, `.sav`, `.dta`, `.sas7bdat`, `.rds`).

### To Compile From the Source Code
- **C++ compiler**: MinGW-w64 GCC 11.0 or later. `build.bat` uses [w64devkit 1.23.0](https://github.com/skeeto/w64devkit/releases/tag/v1.23.0) (GCC 14.1), downloaded separately and extracted to `build_tools\w64devkit` (the compiler is not in the repository).
- **GNU Binutils**: `windres` to compile the resources and the High-DPI manifest.
- **System libraries**: linked statically (`-lgdiplus -lgdi32 -lcomctl32 -lcomdlg32 -lwininet -luser32 -lkernel32`).

---

## ⚡ Quick Installation and Use

### 1. Direct Execution (Portable)
The repository holds only the source code: compile it first (step 3). Then just run the binary created in `bin/`:
```cmd
bin\DataVance.exe
```

### 2. Installation With Windows Shortcuts
To create Desktop and Start Menu shortcuts automatically and copy the executable to `C:\DataVance`:
```cmd
installer\install.bat
```
*(To remove the shortcuts, run `installer\uninstall.bat`)*.

### 3. Compilation From the Source Code
Download [w64devkit 1.23.0](https://github.com/skeeto/w64devkit/releases/tag/v1.23.0) and extract it so that `build_tools\w64devkit\bin\g++.exe` exists. Then compile the executable and the test suite with a single command:
```cmd
build.bat
```

### 4. Test Suite and Mathematical Validation
To audit all the statistical algorithms and the import functions of the Rio engine:
```cmd
bin\test_runner.exe
```

---

## 🏛️ Repository Structure

```text
datavance/
├── bin/                  # (created by build.bat) DataVance.exe and test_runner.exe
├── build_tools/          # (download separately) w64devkit with MinGW-w64 GCC 14.1
├── docs/                 # Technical documentation (in Portuguese)
│   ├── index.md          # Navigation page and table of contents
│   ├── manual.md         # Same text as the manual in the program
│   ├── README.en.md      # This page
│   └── README.es.md      # This page in Spanish
├── installer/
│   ├── install.bat       # Installs and creates the shortcuts
│   └── uninstall.bat     # Removes the shortcuts
├── src/
│   ├── core/             # Mathematical engines, probability distributions and translations
│   ├── data/             # Rio engine, example data and I/O
│   ├── resources/        # Multi-resolution icon, High-DPI manifest and resources
│   ├── ui/               # Fluent Design shell, main window and GDI+
│   ├── main.cpp          # WinMain entry point
│   └── test_runner.cpp   # Automated test suite
├── build.bat             # Official build script
├── LICENSE               # MIT License
└── README.md             # Home page (in Portuguese)
```

---

## 📜 Citation and Scientific Rigor

**DataVance** was conceived so that any researcher can trace and verify the accuracy of the algorithms used. When publishing scientific papers with results produced by the software, please cite:

> *DataVance — Statistical Analysis & Intelligence (Windows 11 Edition, 64-bit). Available at: https://github.com/LucasCoutoDuarte/DataVance.*

---

## ⚖️ License

Copyright © 2026 **Lucas Couto Duarte**, author of DataVance.

Distributed under the **[MIT License](../LICENSE)**: it is free to use, including for commercial purposes, and anyone may use, copy, modify and redistribute the program, as long as the copyright notice and the license text are kept. The software is provided "as is", without warranties.
