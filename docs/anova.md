# Manual de Análise de Variância (ANOVA)

A **Análise de Variância (ANOVA)** é uma técnica estatística desenvolvida por Sir Ronald A. Fisher que permite particionar a variação total observada em um experimento em frações atribuíveis a causas controladas (tratamentos, blocos, fatores) e a uma fração não controlada atribuível ao acaso (resíduo ou erro experimental).

O **DataVance** realiza o cálculo em precisão dupla de 64 bits em memória, gerando o quadro de ANOVA completo com Graus de Liberdade ($GL$), Soma de Quadrados ($SQ$), Quadrado Médio ($QM$), $F$ calculado, $F$ tabelado a 5% e 1%, p-valor exato e Coeficiente de Variação ($CV\%$).

---

## 1. Delineamento Inteiramente Casualizado (DIC)

### 1.1. Finalidade e Características
O DIC é o delineamento mais simples, indicado para ensaios em que as condições experimentais são perfeitamente homogêneas (laboratórios, ensaios microbiológicos, estufas e experimentos industriais controlados). Cada unidade experimental é distribuída aleatoriamente entre os tratamentos.

### 1.2. Modelo Estatístico
$$Y_{ij} = \mu + \tau_i + \epsilon_{ij}$$
Em que:
- $Y_{ij}$: valor observado na repetição $j$ do tratamento $i$.
- $\mu$: média geral do experimento.
- $\tau_i$: efeito do tratamento $i$ ($i = 1, 2, \dots, k$).
- $\epsilon_{ij}$: erro experimental aleatório, assumindo $\epsilon_{ij} \sim \text{NID}(0, \sigma^2)$.

### 1.3. Estrutura do Quadro da ANOVA

| Fonte de Variação (FV) | Graus de Liberdade ($GL$) | Soma de Quadrados ($SQ$) | Quadrado Médio ($QM$) | $F$ Calculado |
| :--- | :---: | :---: | :---: | :---: |
| **Tratamentos** | $k - 1$ | $SQ_{\text{Trat}} = \sum \frac{T_i^2}{r_i} - C$ | $\frac{SQ_{\text{Trat}}}{k - 1}$ | $\frac{QM_{\text{Trat}}}{QM_{\text{Res}}}$ |
| **Resíduo** | $N - k$ | $SQ_{\text{Total}} - SQ_{\text{Trat}}$ | $\frac{SQ_{\text{Res}}}{N - k}$ | — |
| **Total** | $N - 1$ | $SQ_{\text{Total}} = \sum Y_{ij}^2 - C$ | — | — |

*Constante de correção:* $C = \frac{(\sum Y_{ij})^2}{N}$, onde $N = \sum r_i$.

### 1.4. Exemplo Prático: Conjunto DEMODIC
O conjunto **DEMODIC** embutido no DataVance avalia 4 tratamentos com 5 repetições cada ($N = 20$ parcelas):

```text
Tratamento 1: 35.0, 19.0, 31.0, 15.0, 30.0
Tratamento 2: 40.0, 35.0, 46.0, 41.0, 33.0
Tratamento 3: 39.0, 27.0, 20.0, 29.0, 45.0
Tratamento 4: 27.0, 12.0, 13.0, 28.0, 30.0
```

#### Saída Gerada pelo DataVance:
```text
=========================================================================================
               QUADRO DA ANALISE DE VARIANCIA (ANOVA) - DIC
=========================================================================================
FV                   GL            SQ            QM         F calc    p-valor  Sig
-----------------------------------------------------------------------------------------
Tratamentos           3      630.0000      210.0000         3.1064    0.05607   ns
Residuo              16     1081.6000       67.6000
-----------------------------------------------------------------------------------------
Total                19     1711.6000
=========================================================================================
Media Geral: 30.7000 | C.V. (%): 26.78 %
F critico (5%): 3.2389 | F critico (1%): 5.2922
=========================================================================================
```
*Interpretação:* Como o p-valor ($0{,}05607$) é ligeiramente superior a $0{,}05$, a hipótese nula $H_0$ não é rejeitada ao nível de significância de 5% (`ns`), indicando que não há evidência estatística suficiente para afirmar que os tratamentos diferem entre si a esse nível.

---

## 2. Delineamento em Blocos ao Acaso (DBC)

### 2.1. Finalidade e Características
Indicado quando existe uma fonte conhecida de heterogeneidade no ambiente que varia em uma única direção (gradiente de umidade, fertilidade do solo, declividade, lotes de animais). O ensaio é dividido em $b$ blocos homogêneos, e cada tratamento aparece exatamente uma vez dentro de cada bloco.

### 2.2. Modelo Estatístico
$$Y_{ij} = \mu + \tau_i + \beta_j + \epsilon_{ij}$$
Em que:
- $\beta_j$: efeito do bloco $j$ ($j = 1, 2, \dots, b$).

### 2.3. Estrutura do Quadro da ANOVA

| FV | $GL$ | $SQ$ | $QM$ | $F$ Calculado |
| :--- | :---: | :---: | :---: | :---: |
| **Tratamentos** | $k - 1$ | $\sum \frac{T_i^2}{b} - C$ | $\frac{SQ_{\text{Trat}}}{k - 1}$ | $\frac{QM_{\text{Trat}}}{QM_{\text{Res}}}$ |
| **Blocos** | $b - 1$ | $\sum \frac{B_j^2}{k} - C$ | $\frac{SQ_{\text{Bloco}}}{b - 1}$ | $\frac{QM_{\text{Bloco}}}{QM_{\text{Res}}}$ |
| **Resíduo** | $(k - 1)(b - 1)$ | $SQ_{\text{Tot}} - SQ_{\text{Trat}} - SQ_{\text{Bloco}}$ | $\frac{SQ_{\text{Res}}}{GL_{\text{Res}}}$ | — |
| **Total** | $k \cdot b - 1$ | $\sum Y_{ij}^2 - C$ | — | — |

### 2.4. Exemplo Prático: Conjunto DEMODBC
O conjunto **DEMODBC** avalia 8 tratamentos distribuídos em 4 blocos casualizados ($N = 32$ observações). Ao carregar o exemplo e executar a ANOVA, o DataVance calcula os efeitos simultâneos de tratamentos e de blocos, testando ambos contra o quadrado médio do resíduo.

---

## 3. Delineamento em Quadrado Latino (DQL)

### 3.1. Finalidade e Características
O DQL é utilizado quando existem **dois gradientes independentes e perpendiculares de heterogeneidade** no ambiente (por exemplo, um gradiente nas linhas e outro nas colunas de uma lavoura, ou dias da semana e operadores em um laboratório).
- Exige que o número de tratamentos ($t$), o número de linhas ($t$) e o número de colunas ($t$) sejam rigorosamente iguais ($t \times t$).
- Cada tratamento ocorre exatamente uma vez em cada linha e uma vez em cada coluna.

### 3.2. Modelo Estatístico
$$Y_{ijk} = \mu + \tau_i + \rho_j + \gamma_k + \epsilon_{ijk}$$
Em que:
- $\rho_j$: efeito da linha $j$ ($j = 1, 2, \dots, t$).
- $\gamma_k$: efeito da coluna $k$ ($k = 1, 2, \dots, t$).

### 3.3. Estrutura do Quadro da ANOVA

| FV | $GL$ | $QM$ | $F$ Calculado |
| :--- | :---: | :---: | :---: |
| **Tratamentos** | $t - 1$ | $SQ_{\text{Trat}} / (t - 1)$ | $QM_{\text{Trat}} / QM_{\text{Res}}$ |
| **Linhas** | $t - 1$ | $SQ_{\text{Linhas}} / (t - 1)$ | $QM_{\text{Linhas}} / QM_{\text{Res}}$ |
| **Colunas** | $t - 1$ | $SQ_{\text{Colunas}} / (t - 1)$ | $QM_{\text{Colunas}} / QM_{\text{Res}}$ |
| **Resíduo** | $(t - 1)(t - 2)$ | $SQ_{\text{Res}} / GL_{\text{Res}}$ | — |
| **Total** | $t^2 - 1$ | — | — |

> [!WARNING]
> Para quadrados pequenos ($t < 4$), os graus de liberdade do resíduo tornam-se muito reduzidos (por exemplo, em um quadrado $3 \times 3$, $GL_{\text{Res}} = 2$), o que diminui o poder do teste F. Nesses casos, a literatura recomenda a repetição de múltiplos quadrados latinos.

---

## 4. Experimentos Fatoriais ($A \times B$)

### 4.1. Finalidade e Efeitos
Em um experimento fatorial, dois ou mais fatores são testados simultaneamente em todas as combinações possíveis de seus níveis. O DataVance suporta fatoriais $A \times B$ tanto em delineamento inteiramente casualizado quanto em blocos ao acaso.

### 4.2. Efeitos Principais vs. Interação
- **Efeitos Principais ($A$ e $B$)**: Avaliam a resposta média de cada fator independentemente dos níveis do outro fator.
- **Interação ($A \times B$)**: Avalia se o efeito de um fator depende do nível em que o outro fator se encontra.
  - **Interação Não Significativa ($p \ge 0{,}05$)**: Os fatores agem de forma independente. As conclusões podem ser feitas diretamente pelas médias gerais de cada fator.
  - **Interação Significativa ($p < 0{,}05$)**: Há dependência mútua. O efeito de $A$ varia conforme o nível de $B$. O pesquisador deve proceder ao **desdobramento** de um fator dentro de cada nível do outro.

### 4.3. Estrutura da ANOVA Fatorial em Blocos

| FV | $GL$ | $QM$ | $F$ Calculado |
| :--- | :---: | :---: | :---: |
| **Blocos** | $r - 1$ | $SQ_{\text{Bloco}} / (r - 1)$ | $QM_{\text{Bloco}} / QM_{\text{Res}}$ |
| **Fator A** | $a - 1$ | $SQ_A / (a - 1)$ | $QM_A / QM_{\text{Res}}$ |
| **Fator B** | $b - 1$ | $SQ_B / (b - 1)$ | $QM_B / QM_{\text{Res}}$ |
| **Interação $A \times B$** | $(a - 1)(b - 1)$ | $SQ_{AB} / GL_{AB}$ | $QM_{AB} / QM_{\text{Res}}$ |
| **Resíduo** | $(a \cdot b - 1)(r - 1)$ | $SQ_{\text{Res}} / GL_{\text{Res}}$ | — |
| **Total** | $a \cdot b \cdot r - 1$ | — | — |

---

## 5. Experimentos em Parcelas Subdivididas (*Split-Plot*)

### 5.1. Finalidade
O esquema em parcelas subdivididas é utilizado quando dois fatores são avaliados conjuntamente, mas um deles exige unidades experimentais significativamente maiores (o fator da **parcela principal**, como métodos de preparo do solo ou sistemas de irrigação), enquanto o outro fator pode ser aplicado em unidades menores dentro da parcela (o fator da **subparcela**, como cultivares ou doses de adubo).

### 5.2. As Duas Estruturas de Erro
Diferente dos fatoriais comuns, o split-plot possui **dois resíduos distintos**:
1. **Erro A (Resíduo da Parcela)**: Utilizado como denominador para testar o efeito de **Blocos** e do **Fator da Parcela (A)**.
   $$F_{\text{Blocos}} = \frac{QM_{\text{Blocos}}}{QM_{\text{Erro A}}}, \quad F_A = \frac{QM_A}{QM_{\text{Erro A}}}$$
2. **Erro B (Resíduo da Subparcela)**: Utilizado como denominador para testar o efeito do **Fator da Subparcela (B)** e da **Interação $A \times B$**.
   $$F_B = \frac{QM_B}{QM_{\text{Erro B}}}, \quad F_{AB} = \frac{QM_{AB}}{QM_{\text{Erro B}}}$$

O DataVance calcula separadamente o $CV(A)\%$ e o $CV(B)\%$, permitindo avaliar a precisão experimental em ambos os níveis de amostragem.

---

## 6. Coeficiente de Variação ($CV\%$) e Avaliação da Precisão

O Coeficiente de Variação residual expressa a dispersão do erro experimental como porcentagem da média geral:
$$CV\% = \frac{\sqrt{QM_{\text{Res}}}}{\bar{Y}} \times 100$$

### Faixas de Classificação em Experimentação Agronômica (Gomes, 2009)
- **Baixo ($CV < 10\%$)**: Alta precisão experimental.
- **Médio ($10\% \le CV \le 20\%$)**: Precisão experimental boa e aceitável na maioria das culturas.
- **Alto ($20\% < CV \le 30\%$)**: Precisão experimental baixa; sugere maior heterogeneidade ambiental ou número reduzido de repetições.
- **Muito Alto ($CV > 30\%$)**: Precisão insatisfatória; os resultados devem ser analisados com cautela.
