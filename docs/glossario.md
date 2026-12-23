# Glossário Estatístico

Este glossário reúne as definições técnicas, terminologias e fórmulas dos principais conceitos matemáticos e estatísticos utilizados no **DataVance**, com foco em experimentação científica e análise de dados aplicados.

---

### A
- **AHP (Analytic Hierarchy Process)**: Método multicritério de auxílio à tomada de decisão formulado por Thomas Saaty, baseado na comparação par a par de critérios e alternativas utilizando uma escala de 1 a 9 e cálculo do vetor próprio de prioridades.
- **Amplitude Estudentizada ($q$)**: Distribuição amostral da diferença entre a maior e a menor observação de uma amostra dividida pela estimativa do desvio padrão residual. É a base matemática dos testes de Tukey e SNK.
- **Amplitude Total ($R$)**: Diferença absoluta entre o valor máximo e o valor mínimo observado em um conjunto de dados ($R = X_{\max} - X_{\min}$).
- **ANOVA (Análise de Variância)**: Procedimento inferencial que decompõe a variabilidade total de uma variável resposta em frações associadas a fatores controlados e ao resíduo experimental, testando a igualdade de médias pelo teste F.
- **Assimetria ($C_s$)**: Medida de forma que avalia a falta de simetria de uma distribuição em torno da média. Valores positivos indicam cauda mais longa à direita; valores negativos indicam cauda à esquerda; valores próximos de zero indicam simetria.
- **Autovalor (*Eigenvalue*, $\lambda$)**: Escalar resultante da decomposição espectral de uma matriz que expressa a quantidade de variância retida por um determinado Componente Principal.
- **Autovetor (*Eigenvector*, $\mathbf{v}$)**: Vetor ortogonal associado a um autovalor, cujos coeficientes atuam como pesos para a combinação linear das variáveis originais na ACP.

---

### B
- **Bartlett (Teste de)**: Teste estatístico utilizado para verificar a hipótese de homocedasticidade (igualdade de variâncias) entre dois ou mais tratamentos. Requer atenção à normalidade dos dados por ser sensível a desvios de curtose.
- **Bloco**: Grupo homogêneo de unidades experimentais que visa isolar uma fonte conhecida de variação do ambiente, aumentando a precisão do experimento através do princípio do controle local.

---

### C
- **Casualização (Aleatorização)**: Distribuição estocástica dos tratamentos entre as unidades experimentais, assegurando a independência dos erros e a validade das estimativas de probabilidade.
- **Cochran ($Q$) (Teste de)**: Teste não paramétrico para avaliar a igualdade de proporções entre $k$ tratamentos aplicados às mesmas unidades experimentais quando a variável resposta é binária (0 ou 1).
- **Coeficiente de Determinação ($R^2$)**: Proporção da variância total da variável dependente explicada pelo modelo de regressão ajustado ($0 \le R^2 \le 1$).
- **Coeficiente de Determinação Ajustado ($R^2_{\text{adj}}$)**: Versão do $R^2$ que penaliza a inclusão de parâmetros adicionais no modelo, evitando conclusões equivocadas decorrentes de sobreajuste.
- **Coeficiente de Variação ($CV\%$)**: Expressão do desvio padrão residual como porcentagem da média geral do experimento, utilizado como indicador padrão da precisão experimental.
- **Correlação de Pearson ($r$)**: Medida adimensional que quantifica a intensidade e a direção da associação linear entre duas variáveis quantitativas contínuas ($-1 \le r \le +1$).
- **Curtose ($K_k$)**: Medida de forma que avalia o achatamento e a concentração de observações nas caudas de uma distribuição em relação à curva Normal (onde a curtose excessiva é igual a zero).

---

### D
- **DBC (Delineamento em Blocos ao Acaso)**: Arranjo experimental em que as unidades experimentais são agrupadas em blocos para controlar um gradiente unilateral de heterogeneidade ambiental.
- **DIC (Delineamento Inteiramente Casualizado)**: Arranjo experimental mais simples, no qual os tratamentos são distribuídos aleatoriamente sem qualquer restrição de bloqueamento; indicado para condições homogêneas.
- **Diferença Mínima Significativa (DMS / LSD)**: Valor crítico mínimo que a diferença entre duas médias amostrais deve atingir para ser considerada estatisticamente significativa a um determinado nível $\alpha$.
- **DQL (Delineamento em Quadrado Latino)**: Arranjo experimental balanceado ($t \times t$) com duplo bloqueamento (linhas e colunas), controlando duas fontes independentes de heterogeneidade ambiental.
- **Duncan (Teste de)**: Procedimento de comparações múltiplas de médias baseado em amplitudes escalonadas, com poder intermediário entre o teste de Tukey e o teste t.
- **Dunnett (Teste de)**: Teste de comparações múltiplas desenvolvido especificamente para contrastar vários tratamentos contra uma única testemunha (controle).
- **Dunn (Teste de)**: Procedimento não paramétrico de comparações múltiplas par a par pós Kruskal-Wallis, ajustado pelo critério de Bonferroni.

---

### E
- **Erro Experimental (Resíduo)**: Variação aleatória não controlada observada entre parcelas tratadas de forma idêntica, devida à variabilidade biológica inerente e pequenas oscilações ambientais não mensuradas.
- **Erro Padrão da Média ($SE$)**: Desvio padrão da distribuição amostral da média, medindo a incerteza da estimativa da média populacional ($SE = s / \sqrt{n}$).

---

### F
- **Fatorial ($A \times B$)**: Arranjo experimental no qual se avaliam todas as combinações possíveis entre os níveis de dois ou mais fatores, permitindo estimar os efeitos principais e a interação mútua.
- **Friedman (Teste de)**: Alternativa não paramétrica à ANOVA em blocos casualizados, avaliando o efeito de tratamentos através de postos ordenados internamente em cada bloco.

---

### G
- **Graus de Liberdade ($GL$)**: Número de informações independentes disponíveis em um conjunto de dados para a estimativa de um determinado parâmetro estatístico.

---

### H
- **Homocedasticidade**: Pressuposto da ANOVA que assume que todas as populações ou tratamentos comparados possuem a mesma variância populacional ($\sigma_1^2 = \sigma_2^2 = \dots = \sigma_k^2$).

---

### K
- **Kolmogorov-Smirnov ($D$) (Teste de)**: Teste de aderência não paramétrico que compara a distribuição empírica acumulada dos dados com a distribuição teórica acumulada da Normal.
- **Kruskal-Wallis ($H$) (Teste de)**: Teste não paramétrico para comparar três ou mais grupos independentes, correspondendo à versão não paramétrica da ANOVA do DIC.

---

### M
- **Mann-Whitney ($U$) (Teste de)**: Teste não paramétrico de soma de postos utilizado para avaliar a equivalência estocástica entre duas amostras independentes.
- **Mediana**: Separatriz que divide a amostra ordenada em duas metades iguais (Percentil 50).
- **Moda**: Valor que se repete com maior frequência em um conjunto de dados.

---

### P
- **Parcelas Subdivididas (*Split-Plot*)**: Delineamento experimental com casualização em dois níveis (parcelas principais e subparcelas), gerando duas estimativas independentes de erro experimental (Erro A e Erro B).
- **PCA / ACP (Análise de Componentes Principais)**: Técnica multivariada de redução de dados que constrói combinações lineares ortogonais não correlacionadas a partir da matriz de covariância ou correlação.
- **Ponto Crítico**: Vértice da parábola em uma regressão quadrática ($X_{\text{crítico}} = -b_1 / (2 b_2)$), indicando a dose de máxima ou mínima resposta biológica.
- **p-valor (Probabilidade de Significância)**: Probabilidade de se observar uma estatística de teste igual ou mais extrema do que a calculada, assumindo que a hipótese nula seja verdadeira.

---

### Q
- **Quadrado Médio ($QM$)**: Estimativa de variância obtida pela divisão de uma Soma de Quadrados pelos seus respectivos Graus de Liberdade ($QM = SQ / GL$).

---

### R
- **Razão de Consistência ($CR$)**: Índice do método AHP que compara o índice de consistência observado ($CI$) com o índice aleatório ($RI$), sendo considerado aceitável quando $CR \le 0{,}10$.
- **Regressão Polinomial**: Ajuste de curvas de tendência contínuas expressas por polinômios de grau $1$ a $4$ através do método dos mínimos quadrados ordinários.

---

### S
- **Scott-Knott (Teste de)**: Procedimento de agrupamento de médias por máxima verossimilhança que separa os tratamentos em grupos homogêneos disjuntos sem sobreposição de letras.
- **Shapiro-Wilk ($W$) (Teste de)**: Teste de aderência à distribuição Normal baseado na correlação entre dados ordenados e escores normais teóricos via Algoritmo Royston AS 181.
- **Soma de Quadrados ($SQ$)**: Medida da variação total associada a uma fonte de variação, obtida pela soma dos desvios quadráticos das observações.

---

### T
- **Tukey (HSD) (Teste de)**: Teste de comparação múltipla par a par de médias que controla a taxa de erro Tipo I por experimento através da amplitude estudentizada.
