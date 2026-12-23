# Manual de Regressão Polinomial e Correlação

Enquanto a Análise de Variância avalia se tratamentos qualitativos (cultivares, tipos de manejo) produzem médias distintas, a **Análise de Regressão** é a ferramenta indicada para estudar respostas a **fatores quantitativos contínuos** (doses de adubo, lâminas de irrigação, densidades de semeadura, temperaturas, tempos de armazenamento).

O **DataVance** ajusta modelos polinomiais de 1º a 4º grau através do método dos mínimos quadrados ordinários (MQO) matricial, apresentando a ANOVA da regressão, o teste $t$ individual para cada coeficiente, o coeficiente de determinação ($R^2$ e $R^2$ ajustado), o cálculo analítico do ponto crítico (máximo ou mínimo) e a correlação de Pearson ($r$).

---

## 1. Modelos Polinomiais Disponíveis

Na aba **Regressão e Curvas**, o usuário pode escolher o grau do polinômio no seletor **Grau do Modelo Polinomial**:

| Grau | Tipo do Modelo | Equação Ajustada | Significado Prático |
| :---: | :--- | :--- | :--- |
| **1º** | Linear Simples | $\hat{Y} = b_0 + b_1 X$ | Resposta com taxa de variação constante em toda a faixa avaliada. |
| **2º** | Quadrático (Parábola) | $\hat{Y} = b_0 + b_1 X + b_2 X^2$ | Lei dos rendimentos decrescentes; permite calcular a dose de máxima eficiência técnica ou econômica. |
| **3º** | Cúbico | $\hat{Y} = b_0 + b_1 X + b_2 X^2 + b_3 X^3$ | Curvas com ponto de inflexão e duas mudanças de concavidade. |
| **4º** | Quártico | $\hat{Y} = b_0 + b_1 X + b_2 X^2 + b_3 X^3 + b_4 X^4$ | Comportamentos biológicos complexos com múltiplos picos ou platôs. |

---

## 2. Estrutura do Relatório de Regressão

Ao clicar em `[Ajustar Regressão Polinomial]`, o DataVance gera o relatório estruturado:

### 2.1. Equação e Coeficientes com Teste t
Para cada parâmetro do modelo, o software estima:
- **Estimativa pontual ($b_i$)**: magnitude e sentido do efeito.
- **Erro padrão ($SE_{b_i}$)**: $\sqrt{QM_{\text{Res}} \times (X^T X)^{-1}_{ii}}$.
- **$t$ calculado**: $t = b_i / SE_{b_i}$.
- **p-valor e significância**: probabilidade bicaudal sob $GL = n - p$ graus de liberdade do resíduo.

```text
=========================================================================================
                           ANALISE DE REGRESSAO POLINOMIAL
=========================================================================================
Equacao Ajustada: Y = 18.4500 + 4.2800*X - 0.3500*X^2
-----------------------------------------------------------------------------------------
COEFICIENTES ESTIMADOS:
Termo                      Estimativa    Erro Padrao         t calc    p-valor  Sig
-----------------------------------------------------------------------------------------
b0 (Constante)                18.4500         1.8210        10.1318    0.00001   **
b1 (Linear)                    4.2800         0.6120         6.9935    0.00012   **
b2 (Quadratico)               -0.3500         0.0480        -7.2917    0.00009   **
-----------------------------------------------------------------------------------------
```

### 2.2. Quadro da ANOVA da Regressão
Avalia a significância global do modelo proposto:

| Fonte de Variação | $GL$ | $SQ$ | $QM$ | $F$ Calculado |
| :--- | :---: | :---: | :---: | :---: |
| **Regressão** | $p - 1$ | $SQ_{\text{Reg}} = \sum (\hat{Y}_i - \bar{Y})^2$ | $SQ_{\text{Reg}} / GL_{\text{Reg}}$ | $QM_{\text{Reg}} / QM_{\text{Res}}$ |
| **Resíduo** | $n - p$ | $SQ_{\text{Res}} = \sum (Y_i - \hat{Y}_i)^2$ | $SQ_{\text{Res}} / GL_{\text{Res}}$ | — |
| **Total** | $n - 1$ | $SQ_{\text{Tot}} = \sum (Y_i - \bar{Y})^2$ | — | — |

### 2.3. Coeficientes de Determinação ($R^2$ e $R^2$ Ajustado)
- **$R^2$ (Coeficiente de Determinação)**:
  $$R^2 = \frac{SQ_{\text{Reg}}}{SQ_{\text{Total}}} = 1 - \frac{SQ_{\text{Res}}}{SQ_{\text{Total}}}$$
  Representa a proporção da variação total da variável resposta explicada pelo modelo polinomial.
- **$R^2$ Ajustado ($R^2_{\text{adj}}$)**:
  $$R^2_{\text{adj}} = 1 - \left[ (1 - R^2) \frac{n - 1}{n - p} \right]$$
  Penaliza a inclusão de graus polinomiais adicionais que não contribuam significativamente para a melhoria do ajuste, evitando o sobreajuste (*overfitting*).

---

## 3. Ponto Crítico em Modelos Quadráticos (Máximo ou Mínimo)

Quando o modelo quadrático ($Y = b_0 + b_1 X + b_2 X^2$) é selecionado, o DataVance calcula analiticamente as coordenadas do vértice da parábola através da primeira derivada:

$$\frac{dY}{dX} = b_1 + 2 b_2 X = 0 \implies X_{\text{crítico}} = -\frac{b_1}{2 b_2}$$

O valor correspondente da variável resposta no ponto crítico é obtido substituindo $X_{\text{crítico}}$ na equação ajustada:
$$Y_{\text{crítico}} = b_0 + b_1 X_{\text{crítico}} + b_2 X_{\text{crítico}}^2$$

### Classificação do Vértice:
- **Ponto de Máximo**: Ocorre quando $b_2 < 0$ (concavidade voltada para baixo). Em agronomia, corresponde à **Dose de Máxima Eficiência Técnica (MET)**.
- **Ponto de Mínimo**: Ocorre quando $b_2 > 0$ (concavidade voltada para cima). Representa, por exemplo, a dose ou condição que minimiza a incidência de uma doença, perda de biomassa ou custo operacional.

> [!WARNING]
> **Cuidado com a Extrapolação:** O pesquisador deve verificar se o $X_{\text{crítico}}$ calculado situa-se **dentro do intervalo de valores testados no experimento**. Pontos críticos situados muito além dos limites estudados não possuem respaldo biológico confiável.

---

## 4. Coeficiente de Correlação Linear de Pearson ($r$)

Clicando no botão `[Correlação de Pearson (r)]`, o sistema calcula a intensidade e o sentido da associação linear entre as variáveis $X$ e $Y$:

$$r = \frac{\sum (X_i - \bar{X})(Y_i - \bar{Y})}{\sqrt{\sum (X_i - \bar{X})^2 \sum (Y_i - \bar{Y})^2}}$$

### Teste de Significância de $r$:
Para testar a hipótese nula $H_0: \rho = 0$ contra $H_1: \rho \ne 0$:
$$t = \frac{r \sqrt{n - 2}}{\sqrt{1 - r^2}}$$
O relatório apresenta o valor exato de $t$, o p-valor e os valores críticos de $r$ tabelados a 5% e 1% sob $n - 2$ graus de liberdade.

### Interpretação do Valor de $r$:
- **$r = +1$**: Correlação linear positiva perfeita.
- **$0{,}7 \le |r| < 1{,}0$**: Correlação linear forte.
- **$0{,}4 \le |r| < 0{,}7$**: Correlação linear moderada.
- **$0{,}0 < |r| < 0{,}4$**: Correlação linear fraca.
- **$r = 0$**: Ausência de correlação linear (não exclui relações não lineares!).

> [!IMPORTANT]
> **Correlação não implica Causalidade:** A existência de uma correlação forte entre duas variáveis indica apenas que elas variam conjuntamente, e não que uma é a causa direta da outra. A causalidade depende do delineamento experimental, do isolamento de fatores e da fundamentação teórica.
