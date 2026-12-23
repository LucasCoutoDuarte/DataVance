# Manual dos Testes Não-Paramétricos

Os **Testes Não-Paramétricos** (ou testes de distribuição livre) são métodos inferenciais que não exigem a suposição de que os dados sigam uma distribuição teórica específica (como a Normal), nem pressupõem variâncias homogêneas. São especialmente recomendados para dados em escalas ordinais (notas, escores sensoriais), contagens ou variáveis contínuas com forte assimetria ou presença de valores discrepantes (*outliers*).

O **DataVance** implementa cinco métodos não-paramétricos fundamentais: **Mann-Whitney**, **Kruskal-Wallis (com pós-teste de Dunn)**, **Friedman**, **Cochran Q** e **Bartlett**.

---

## 1. Quadro Geral dos Métodos Implementados

| Método | Estrutura Amostral | Tipo de Variável | Hipótese Principal | Equivalente Paramétrico |
| :--- | :--- | :--- | :--- | :--- |
| **Mann-Whitney (Teste U)** | 2 amostras independentes | Contínua ou ordinal | Equivalência de distribuição estocástica ($P(X > Y) = 0{,}5$) | Teste t de Student para duas amostras |
| **Kruskal-Wallis ($H$)** | $k \ge 3$ amostras independentes | Contínua ou ordinal | Igualdade das funções de distribuição dos $k$ grupos | ANOVA em DIC |
| **Pós-teste de Dunn** | Comparações par a par pós Kruskal-Wallis | Contínua ou ordinal | Diferença entre pares de postos médios com ajuste de Bonferroni | Teste de Tukey / SNK |
| **Friedman** | $k$ amostras relacionadas em blocos | Contínua ou ordinal | Igualdade dos efeitos dos tratamentos nos blocos | ANOVA em DBC |
| **Cochran ($Q$)** | $k$ amostras relacionadas em blocos | Dicotômica binária ($0$ ou $1$) | Igualdade da proporção de sucessos entre tratamentos | ANOVA em DBC para variáveis 0/1 |
| **Bartlett** | $k \ge 2$ amostras independentes | Contínua | Homogeneidade de variâncias ($\sigma_1^2 = \sigma_2^2 = \dots = \sigma_k^2$) | Teste F de variâncias / Levene |

---

## 2. Teste de Mann-Whitney (Teste U)

### 2.1. Objetivo e Hipóteses
Utilizado para comparar duas amostras independentes de tamanhos $n_1$ e $n_2$. Todos os dados de ambos os grupos são combinados e ordenados em postos (*ranks*) de $1$ a $N = n_1 + n_2$.

> [!IMPORTANT]
> **Esclarecimento Rigoroso:** O teste de Mann-Whitney não deve ser descrito automaticamente como um teste de diferença entre medianas em qualquer situação. Ele avalia se uma distribuição é estocasticamente superior à outra ($P(X > Y) \ne 0{,}5$). A conclusão de diferença estrita entre **medianas** só é matematicamente válida quando ambas as distribuições apresentam o mesmo formato e a mesma variância, diferindo apenas por uma translação de posição.

### 2.2. Estatística de Teste
Calculam-se os valores $U_1$ e $U_2$:
$$U_1 = n_1 n_2 + \frac{n_1(n_1 + 1)}{2} - R_1, \quad U_2 = n_1 n_2 - U_1$$
Em que $R_1$ é a soma dos postos da primeira amostra. O DataVance adota a estatística $U = \min(U_1, U_2)$, aplicando a correção de empates (*ties correction*) e a correção de continuidade para calcular a probabilidade bicaudal através da aproximação normal $Z$.

---

## 3. Teste de Kruskal-Wallis ($H$) e Comparações de Dunn

### 3.1. Objetivo
Extensão do teste de Mann-Whitney para três ou mais grupos independentes ($k \ge 3$), servindo como alternativa à ANOVA do DIC quando os pressupostos de normalidade ou homocedasticidade são violados.

### 3.2. Estatística $H$ com Correção de Empates
Todas as $N = \sum n_i$ observações são ordenadas conjuntamente:
$$H = \left[ \frac{12}{N(N + 1)} \sum_{i=1}^k \frac{R_i^2}{n_i} \right] - 3(N + 1)$$
Havendo empates numéricos, o DataVance aplica o fator corretivo:
$$H_{\text{ajustado}} = \frac{H}{1 - \frac{\sum (t_j^3 - t_j)}{N^3 - N}}$$
Sob $H_0$, a estatística $H_{\text{ajustado}}$ segue aproximadamente a distribuição Qui-Quadrado com $k - 1$ graus de liberdade.

### 3.3. Pós-teste de Comparações Múltiplas de Dunn
> [!IMPORTANT]
> Assim como o teste $F$ na ANOVA, o teste de Kruskal-Wallis **não identifica individualmente quais pares de grupos diferem entre si**.

Por essa razão, quando $H$ é significativo, o DataVance executa automaticamente o **Pós-teste de Dunn (Siegel & Castellan, 1988)** para todos os $k(k - 1)/2$ pares de tratamentos:
$$Z_{ij} = \frac{|\bar{R}_i - \bar{R}_j|}{\sqrt{\left( \frac{N(N + 1)}{12} - \frac{\sum (t^3 - t)}{12(N - 1)} \right) \left( \frac{1}{n_i} + \frac{1}{n_j} \right)}}$$
O sistema aplica a **correção de Bonferroni** para controlar o erro familiar decorrente de múltiplos testes simultâneos, reportando a diferença de postos, o valor de $Z$ e a significância de cada par.

---

## 4. Teste de Friedman para Blocos Casualizados

### 4.1. Objetivo
Utilizado quando os dados estão organizados em **blocos** (unidades experimentais pareadas ou homogêneas), funcionando como alternativa à ANOVA do Delineamento em Blocos ao Acaso (DBC).

### 4.2. Procedimento
1. Diferente do Kruskal-Wallis, no teste de Friedman a atribuição de postos é feita **estritamente dentro de cada bloco**, atribuindo postos de $1$ a $k$ para os tratamentos daquele bloco.
2. Somam-se os postos recebidos por cada tratamento através dos $b$ blocos ($R_i$).
3. Calcula-se a estatística de Friedman:
   $$\chi_r^2 = \frac{12}{b \cdot k(k + 1)} \sum_{i=1}^k R_i^2 - 3 b(k + 1)$$
   Avaliando-se contra a distribuição $\chi^2$ com $k - 1$ graus de liberdade.

---

## 5. Teste de Cochran ($Q$) para Dados Binários

### 5.1. Objetivo
Apropriado para experimentos em blocos onde a variável resposta é **dicotômica** (codificada como $0$ ou $1$, como presente/ausente, vivo/morto, sucesso/fracasso, aprovado/reprovado).
- Exemplo: eficácia de $k$ inseticidas testados nos mesmos lotes de plantas, avaliando sobrevivência (1) ou mortalidade (0).

### 5.2. Estatística $Q$
Seja $L_j$ o total de sucessos no bloco $j$ e $T_i$ o total de sucessos do tratamento $i$:
$$Q = \frac{(k - 1) \left[ k \sum_{i=1}^k T_i^2 - \left( \sum T_i \right)^2 \right]}{k \sum_{j=1}^b L_j - \sum_{j=1}^b L_j^2}$$
Segue distribuição Qui-Quadrado com $GL = k - 1$.

---

## 6. Teste de Bartlett de Homogeneidade de Variâncias

### 6.1. Finalidade
O teste de Bartlett avalia a hipótese nula de que $k$ populações possuem variâncias iguais (homocedasticidade):
$$H_0: \sigma_1^2 = \sigma_2^2 = \dots = \sigma_k^2 \quad \text{vs.} \quad H_1: \text{Pelo menos uma variância é diferente}$$

### 6.2. Formulação
Baseia-se na média ponderada das variâncias amostrais ($s_p^2$, variância agrupada):
$$M = (N - k) \ln(s_p^2) - \sum_{i=1}^k (n_i - 1) \ln(s_i^2)$$
Aplicando-se o fator de correção $C = 1 + \frac{1}{3(k - 1)} \left( \sum \frac{1}{n_i - 1} - \frac{1}{N - k} \right)$:
$$B_{\text{calc}} = \frac{M}{C} \sim \chi^2_{(k - 1)}$$

> [!WARNING]
> **Sensibilidade à Normalidade:** O teste de Bartlett é reconhecidamente **muito sensível a desvios da distribuição Normal**. Se os dados apresentarem curtose acentuada, o teste de Bartlett pode rejeitar a hipótese nula devido à não-normalidade e não pela heterogeneidade real de variâncias. Caso haja dúvidas sobre a normalidade, recomenda-se cautela ou aplicação prévia do teste de Shapiro-Wilk.
