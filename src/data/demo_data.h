#pragma once

#include <vector>
#include <string>

namespace datavance {
namespace data {

struct DemoDataset {
    std::string id;
    std::string title;
    std::string description;
    std::string design_type;
    std::vector<double> values;
    int k_treatments = 0;
    int r_replicates = 0;
    int b_blocks = 0;
    int levels_a = 0;
    int levels_b = 0;
    int levels_c = 0;
};

class DemoDataRepo {
public:
    static std::vector<DemoDataset> get_all_demos() {
        return {
            {
                "DEMODIC",
                "DEMO DIC (Inteiramente Casualizado)",
                "Exemplo oficial do DataVance: 4 tratamentos com 5 repeticoes (20 observacoes).",
                "DIC",
                {
                    35.0, 19.0, 31.0, 15.0, 30.0, // Trat 1
                    40.0, 35.0, 46.0, 41.0, 33.0, // Trat 2
                    39.0, 27.0, 20.0, 29.0, 45.0, // Trat 3
                    27.0, 12.0, 13.0, 28.0, 30.0  // Trat 4
                },
                4, 5, 0, 0, 0, 0
            },
            {
                "DEMODBC",
                "DEMO DBC (Blocos ao Acaso)",
                "Exemplo oficial do DataVance: 8 tratamentos em 4 blocos casualizados (32 observacoes).",
                "DBC",
                {
                    9.2, 13.4, 11.0, 9.2,   // T1
                    21.1, 27.0, 26.4, 25.7, // T2
                    22.6, 29.9, 24.2, 25.1, // T3
                    15.4, 11.9, 10.1, 12.3, // T4
                    12.7, 18.0, 18.2, 17.1, // T5
                    20.0, 21.1, 20.0, 28.0, // T6
                    23.1, 24.2, 26.4, 16.3, // T7
                    18.0, 24.6, 24.0, 24.6  // T8
                },
                8, 4, 4, 0, 0, 0
            },
            {
                "DEMOQUA",
                "DEMO DQL (Quadrado Latino)",
                "Exemplo oficial do DataVance: Quadrado Latino 5x5 (5 tratamentos, 5 linhas, 5 colunas).",
                "DQL",
                {
                    432.0, 518.0, 458.0, 583.0, 331.0,
                    724.0, 478.0, 524.0, 550.0, 400.0,
                    489.0, 384.0, 556.0, 297.0, 420.0,
                    494.0, 500.0, 313.0, 486.0, 501.0,
                    515.0, 660.0, 438.0, 394.0, 318.0
                },
                5, 5, 5, 0, 0, 0
            },
            {
                "DEMOFAT",
                "DEMO Fatorial 3 x 4 (DIC, 6 repeticoes)",
                "Exemplo do DataVance: fatorial com 3 niveis de A, 4 niveis de B e 6 repeticoes (72 observacoes).",
                "FATORIAL",
                {
                    44.0, 40.0, 33.0, 35.0, 56.0, 60.0, 20.0, 22.0, 17.0, 18.0, 10.0, 12.0,
                    25.0, 26.0, 30.0, 32.0, 44.0, 42.0, 55.0, 56.0, 37.0, 38.0, 48.0, 49.0,
                    52.0, 54.0, 46.0, 45.0, 60.0, 61.0, 85.0, 88.0, 77.0, 76.0, 70.0, 72.0,
                    80.0, 82.0, 78.0, 77.0, 65.0, 66.0, 40.0, 38.0, 33.0, 35.0, 62.0, 64.0,
                    72.0, 74.0, 22.0, 23.0, 16.0, 18.0, 27.0, 28.0, 40.0, 44.0, 72.0, 73.0,
                    81.0, 80.0, 99.0, 95.0, 90.0, 92.0, 47.0, 49.0, 33.0, 34.0, 24.0, 26.0
                },
                12, 6, 0, 3, 4, 0
            },
            {
                "DEMOPAR",
                "DEMO Parcelas Subdivididas (Split-Plot)",
                "Exemplo oficial do DataVance: Experimento em parcelas subdivididas (4 parcelas x 4 subparcelas x 4 blocos).",
                "PARCELAS",
                {
                    86.8, 76.8, 88.6, 81.6, 90.2, 94.0, 86.4, 82.2, 44.0, 56.6, 52.4, 52.2,
                    83.8, 72.2, 88.6, 83.2, 102.4, 90.8, 92.0, 84.8, 120.2, 104.6, 112.0, 113.6,
                    68.4, 55.2, 49.0, 61.2, 91.0, 78.8, 83.4, 91.2, 34.0, 32.4, 24.4, 30.0,
                    57.2, 54.0, 50.8, 46.2, 33.0, 34.8, 32.0, 33.6, 33.6, 33.2, 33.4, 42.6,
                    25.8, 21.6, 19.2, 21.0, 77.0, 62.4, 63.6, 63.4, 138.8, 106.4, 108.0, 81.8,
                    110.2, 80.0, 92.0, 90.6
                },
                16, 4, 4, 4, 4, 0
            }
        };
    }
};

} // namespace data
} // namespace datavance
