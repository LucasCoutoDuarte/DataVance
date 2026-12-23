# Manual dos Testes de Comparação de Médias

Quando a Análise de Variância (ANOVA) acusa significância estatística para a fonte de variação Tratamentos ($F_{\text{calc}} \ge F_{\text{tab}}$, com $p < 0{,}05$), conclui-se que **existe pelo menos uma diferença significativa entre as médias dos tratamentos**. No entanto, o teste $F$ global não identifica quais tratamentos diferem entre si nem quais são estatisticamente equivalentes.

Para discriminar essas diferenças mantendo o controle apropriado do erro experimental, o **DataVance** implementa dez procedimentos. Seis são detalhados nesta página: **Tukey (HSD)**, **Scott-Knott**, **Duncan**, **Dunnett**, **Student-Newman-Keuls (SNK)** e **Teste t de Student (DMS de Fisher)**.

---

## 1. Quadro Comparativo dos Métodos Disponíveis

| Teste | Tipo de Controle | Distribuição Utilizada | Risco de Ambiguidade (Letras `ab`) | Indicação Principal |
| :--- | :--- | :--- | :---: | :--- |
| **Tukey (HSD)** | Rigoroso por experimento ($\alpha_{\text{exp}}$) | Amplitude Estudentizada ($q$) | Sim (sobreposições possíveis) | Comparações par a par entre todos os tratamentos; padrão ouro em revistas internacionais. |
| **Scott-Knott** | Agrupamento por partição de verossimilhança | Qui-Quadrado ($\chi^2$) e estatística $\lambda_0$ | **Não** (grupos disjuntos exclusivos) | Experimentos com muitos tratamentos ($k \ge 5$); cultivares, clones, progênies. |
| **Duncan** | Proteção escalonada por amplitude | Amplitude de Duncan escalonada | Sim | Triagens exploratórias onde se aceita maior poder em detrimento do erro tipo I. |
| **Dunnett** | Comparações exclusivas contra testemunha | Distribuição t multivariada de Dunnett | Não aplicável (apenas contra o controle) | Ensaios de defensivos, doses vs. testemunha, tratamentos novos vs. padrão comercial. |
| **SNK** | Procedimento *step-down* por amplitudes | Amplitude Estudentizada ($q$) | Sim | Alternativa intermediária entre a parcimônia de Tukey e a sensibilidade de Duncan. |
| **Teste t (LSD)** | Por comparação individual ($\alpha_{\text{comp}}$) | $t$ de Student clássico | Sim | Apenas quando o teste F foi altamente significativo e há interesse em comparações pré-planejadas. |
| **Bonferroni** | Rigoroso por experimento | $t$ com $\alpha / m$ ($m$ pares) | Sim | Poucas comparações planejadas. |
| **Scheffé** | Protege qualquer contraste | $F$ | Sim | Contrastes sugeridos pelos dados; é o mais conservador. |
| **Games-Howell** | Por experimento, com variâncias próprias | Amplitude Estudentizada com GL de Welch | Sim | DIC com variâncias desiguais. |
| **Waller-Duncan** | Bayesiano (razão $K$ = 100 ou 500) | $t$ de Waller | Sim | Alternativa que considera o F de tratamentos. |

---

## 2. Teste de Tukey (Honestly Significant Difference — HSD)

### 2.1. Fundamentação e Fórmula
O teste de Tukey baseia-se na **distribuição da amplitude estudentizada ($q$)**. Ele estabelece uma única Diferença Mínima Significativa ($DMS$) para todos os pares de tratamentos, garantindo que a taxa de erro Tipo I de toda a família de comparações não ultrapasse o nível $\alpha$ estipulado (tipicamente 5% ou 1%):

$$DMS = q_{(\alpha; \, k; \, GL_{\text{Res}})} \times \sqrt{\frac{QM_{\text{Res}}}{r}}$$

Em ensaios desbalanceados (com número desigual de repetições $r_i$ e $r_j$), o DataVance aplica automaticamente o **ajuste de Tukey-Kramer**:
$$DMS_{ij} = q_{(\alpha; \, k; \, GL_{\text{Res}})} \times \sqrt{\frac{QM_{\text{Res}}}{2} \left( \frac{1}{r_i} + \frac{1}{r_j} \right)}$$

### 2.2. Regra de Decisão
Dois tratamentos $i$ e $j$ diferem estatisticamente se a diferença absoluta entre suas médias for maior ou igual à $DMS$:
$$|\bar{Y}_i - \bar{Y}_j| \ge DMS$$

---

## 3. Teste de Scott-Knott

### 3.1. Por que o Teste de Scott-Knott é Tão Utilizado?
Nos testes tradicionais baseados em amplitudes (como Tukey e Duncan), quando o número de tratamentos é elevado ($k \ge 6$), é comum a ocorrência de resultados sobrepostos com atribuições ambíguas de letras (por exemplo, médias classificadas como `abc`, `bcd`), o que dificulta conclusões agronômicas objetivas.

O procedimento de **Scott-Knott (1974)** soluciona esse problema utilizando uma técnica de **análise de agrupamento hierárquica baseada na razão de máxima verossimilhança**. Ele particiona os tratamentos em **grupos homogêneos disjuntos (mutuamente exclusivos)**.

### 3.2. Mecanismo de Partição
1. As médias são ordenadas em ordem crescente: $\bar{Y}_{(1)} \le \bar{Y}_{(2)} \le \dots \le \bar{Y}_{(m)}$.
2. Para cada possível ponto de divisão em dois subgrupos $G_1$ (tamanho $j$) e $G_2$ (tamanho $m - j$), calcula-se a soma de quadrados entre grupos:
   $$B_0 = \frac{j(m - j)}{m} \left( \bar{Y}_1 - \bar{Y}_2 \right)^2$$
3. Identifica-se a partição que maximiza $B_0$.
4. Avalia-se a significância da partição através da estatística $\lambda_0$:
   $$\lambda_0 = \frac{\pi}{2(\pi - 2)} \frac{B_0}{s_0^2}, \quad \text{onde } s_0^2 = \frac{QM_{\text{Res}}}{r}$$
5. Compara-se $\lambda_0$ com o valor crítico da distribuição Qui-Quadrado ($\chi^2$) com graus de liberdade $\nu = \frac{m}{\pi - 2} \approx \frac{m}{1{,}1416}$.
6. Se significativo, a divisão é confirmada e o algoritmo repete o processo recursivamente em cada subgrupo até que nenhuma partição adicional seja estatisticamente válida.
7. **Resultado**: Cada tratamento recebe **uma única letra** (`a`, `b`, `c`...), sem sobreposições.

---

## 4. Teste de Duncan (New Multiple Range Test)

O teste de Duncan utiliza valores críticos escalonados conforme a distância ($p$) entre as médias após a ordenação:
$$DMS_p = z_{(\alpha; \, p; \, GL_{\text{Res}})} \times \sqrt{\frac{QM_{\text{Res}}}{r}}, \quad \text{para } p = 2, 3, \dots, k$$

À medida que o intervalo $p$ aumenta, o valor crítico torna-se mais exigente. É mais sensível que o teste de Tukey para detectar pequenas diferenças entre tratamentos, porém possui menor controle da taxa de erro familiar.

---

## 5. Teste de Dunnett (Comparações com Testemunha)

### 5.1. Objetivo
Desenvolvido especificamente para situações em que o objetivo **não é comparar todos os tratamentos entre si**, mas exclusivamente **comparar cada um dos novos tratamentos contra um tratamento controle (testemunha)**.
- Exemplos: novos fungicidas contra o padrão de mercado; linhagens transgênicas contra a cultivar parental; doses de defensivo contra a dose zero (controle).

### 5.2. Configuração no DataVance
Na aba **Testes de Médias**:
1. Selecione `Teste de Dunnett (Controle)`.
2. No campo **Índice do Controle (Dunnett)**, indique a posição do tratamento controle (padrão: `1`).
3. O software calcula o valor crítico de Dunnett ($d$) e reporta individualmente quais tratamentos são superiores, inferiores ou equivalentes ao controle.

---

## 6. Teste de Student-Newman-Keuls (SNK)

O procedimento SNK é um método *step-down* que utiliza a distribuição da amplitude estudentizada ($q$), ajustando o número de tratamentos abrangidos pela amplitude $p$:
$$W_p = q_{(\alpha; \, p; \, GL_{\text{Res}})} \times \sqrt{\frac{QM_{\text{Res}}}{r}}$$
Possui poder estatístico intermediário entre o teste de Tukey e o teste de Duncan.

---

## 7. Teste t de Student (Diferença Mínima Significativa de Fisher — LSD)

Utiliza o valor crítico da distribuição t de Student bicaudal:
$$DMS = t_{(\alpha/2; \, GL_{\text{Res}})} \times \sqrt{\frac{2 \cdot QM_{\text{Res}}}{r}}$$
É o teste mais sensível (com menor taxa de erro Tipo II), mas deve ser utilizado com cautela, pois a probabilidade de encontrar pelo menos um falso positivo aumenta rapidamente conforme o número de tratamentos cresce ($1 - (1 - \alpha)^c$).

---

## 8. Como Interpretar as Letras Estatísticas

O DataVance utiliza o algoritmo formal de **cliques maximais em grafos de não-diferença** para atribuir letras de agrupamento:
- **Médias que compartilham pelo menos uma letra comum NÃO diferem estatisticamente entre si** ao nível de significância testado.
- **Médias que NÃO possuem nenhuma letra em comum apresentam diferença estatisticamente significativa**.

### Exemplo Didático de Interpretação:

| Tratamento | Média | Letra Atribuída | Interpretação Científica |
| :--- | :---: | :---: | :--- |
| **Tratamento A** | 45,2 | `a` | Maior média; difere significativamente de C e D, mas **não difere de B**. |
| **Tratamento B** | 41,8 | `ab` | Média intermediária; estatisticamente equivalente tanto a A quanto a C. |
| **Tratamento C** | 36,4 | `b` | Não difere de B, mas é significativamente inferior a A e superior a D. |
| **Tratamento D** | 22,1 | `c` | Menor média; difere significativamente de todos os demais tratamentos. |

> [!NOTE]
> No teste de **Scott-Knott**, letras compostas como `ab` ou `bc` nunca ocorrem, pois cada tratamento é rigorosamente confinado a um grupo homogêneo independente.
