# Manual dos Testes de Normalidade

A suposição de que os erros amostrais seguem uma **distribuição Normal com média zero e variância comum $\sigma^2$** ($\epsilon_{ij} \sim \text{NID}(0, \sigma^2)$) é um dos pressupostos teóricos centrais da Análise de Variância (ANOVA) e da regressão linear pelo método dos mínimos quadrados.

O **DataVance** disponibiliza dois testes formais de hipótese para avaliar a aderência dos dados à distribuição Normal: o teste de **Shapiro-Wilk ($W$)** e o teste de **Kolmogorov-Smirnov ($D$)**.

---

## 1. Conceito: Estatística Descritiva vs. Teste de Hipótese

> [!IMPORTANT]
> É fundamental diferenciar uma medida descritiva de um teste de hipótese formal:
> - **Medidas descritivas de forma (assimetria e curtose)** indicam o formato visual da distribuição na amostra observada.
> - **Testes de normalidade (Shapiro-Wilk e Kolmogorov-Smirnov)** realizam uma inferência estatística probabilística com hipóteses nula ($H_0$) e alternativa ($H_1$), gerando uma estatística de teste e um **p-valor**.

### Formulação das Hipóteses:
- **Hipótese Nula ($H_0$)**: Os dados provêm de uma população com distribuição Normal.
- **Hipótese Alternativa ($H_1$)**: Os dados NÃO provêm de uma população com distribuição Normal.

### Regra de Decisão pelo p-valor (com $\alpha = 0{,}05$):
- **Se $p \ge 0{,}05$**: **Não se rejeita $H_0$**. Conclui-se que os desvios observados em relação à curva gaussiana são atribuíveis ao acaso amostral. A normalidade é assumida para procedimentos paramétricos.
- **Se $p < 0{,}05$**: **Rejeita-se $H_0$**. Conclui-se, com 95% de confiança, que há desvio estatisticamente significativo da normalidade. Recomenda-se aplicar transformações de variáveis (aba Banco de Dados) ou utilizar testes não paramétricos.

> [!WARNING]
> Um teste de hipótese **nunca "prova" definitivamente a normalidade** de uma população. Ele apenas atesta que não foram detectadas evidências estatísticas suficientes para rejeitar a hipótese gaussiana sob o tamanho amostral disponível.

---

## 2. Teste de Shapiro-Wilk ($W$) — Algoritmo Royston AS 181

O teste de Shapiro-Wilk é considerado na literatura científica internacional como o **teste de normalidade mais poderoso e sensível** para tamanhos amostrais pequenos e moderados ($3 \le n \le 2000$).

### 2.1. Princípio Matemático
O teste compara a variância amostral clássica com uma estimativa linear da variância obtida a partir da ordem dos dados e dos escores esperados da distribuição Normal:

$$W = \frac{\left( \sum_{i=1}^n a_i X_{(i)} \right)^2}{\sum_{i=1}^n (X_i - \bar{X})^2}$$

Em que:
- $X_{(i)}$: $i$-ésimo valor ordenado da amostra ($X_{(1)} \le X_{(2)} \le \dots \le X_{(n)}$).
- $a_i$: coeficientes de ponderação calculados pelas ordens normais esperadas via aproximação de Blom e matriz de covariância de Royston (Algoritmo AS 181 / AS R94).

A estatística $W$ varia entre 0 e 1. Quanto mais próximo de 1 for o valor de $W$, maior é a conformidade com a distribuição Normal.

### 2.2. Transformação Normal de Royston para o p-valor
O DataVance transforma a estatística $W$ em uma variável padronizada $Z$ via aproximação polinomial de Royston e calcula a probabilidade exata da cauda superior, garantindo exatidão decimal sem depender de interpolações em tabelas impressas legadas.

---

## 3. Teste de Kolmogorov-Smirnov ($D$)

O teste de Kolmogorov-Smirnov avalia a máxima discrepância vertical entre a função de distribuição acumulada empírica da amostra ($S_n(x)$) e a função de distribuição acumulada teórica da Normal padrão ($F_0(x)$):

$$D = \max_{1 \le i \le n} \left| S_n(X_{(i)}) - F_0(X_{(i)}) \right|$$

- É um teste clássico não paramétrico de aderência.
- É mais adequado para amostras maiores ($n > 50$).
- É menos sensível a desvios localizados nas caudas da distribuição do que o teste de Shapiro-Wilk.

---

## 4. Cuidados Práticos com o Tamanho Amostral ($n$)

Ao realizar testes de normalidade, o pesquisador deve levar em consideração o comportamento das hipóteses sob diferentes tamanhos de amostra:

### Amostras Pequenas ($n < 15$):
Os testes de normalidade possuem **baixo poder estatístico**. Desvios moderados da normalidade podem não ser detectados (p-valor $> 0{,}05$) devido à escassez de dados. O exame visual da dispersão e do delineamento é indispensável.

### Amostras Muito Grandes ($n > 500$):
Os testes tornam-se **excessivamente sensíveis**. Qualquer assimetria mínima e sem relevância prática gerará um p-valor menor que $0{,}05$, rejeitando a normalidade. Em grandes amostras, o Teorema Central do Limite garante a robustez das estimativas da ANOVA mesmo sob ligeiros desvios da normalidade.
