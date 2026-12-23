# Manual de Análise Multivariada: PCA e AHP

A **Análise Multivariada** estuda simultaneamente múltiplas características ou variáveis mensuradas em cada unidade experimental, considerando a estrutura de correlação e interdependência entre elas.

O **DataVance** implementa dois métodos multivariados essenciais: a **Análise de Componentes Principais (ACP / PCA)** e o **Processo Analítico Hierárquico (AHP de Saaty)**.

---

## 1. Análise de Componentes Principais (ACP / PCA)

### 1.1. Finalidade e Conceito
A ACP é uma técnica de redução de dimensionalidade que transforma um conjunto de $p$ variáveis originais correlacionadas em um novo conjunto de $p$ variáveis não correlacionadas denominadas **Componentes Principais (CPs)**.
- Os componentes são dispostos em ordem decrescente de variância explicada: o **CP1** retém a maior proporção possível da variabilidade total; o **CP2** retém a segunda maior variabilidade e é ortogonal ao primeiro, e assim sucessivamente.
- Permite sintetizar dezenas de variáveis biométricas ou químicas em dois ou três eixos principais de interpretação.

### 1.2. Matriz Base: Correlação vs. Covariância
Na aba **Análise Multivariada**, o seletor **Matriz Base (PCA)** permite alternar entre:

| Matriz Base | Quando Utilizar | Efeito nos Dados |
| :--- | :--- | :--- |
| **Matriz de Correlação** *(Recomendada)* | Variáveis mensuradas em unidades diferentes (ex: altura em cm, produtividade em kg/ha, teor de óleo em %) | Todas as variáveis são previamente padronizadas ($Z = \frac{X - \mu}{\sigma}$), tendo média 0 e variância 1. Impede que variáveis com escalas numéricas grandes dominem artificialmente a análise. |
| **Matriz de Covariância** | Variáveis expressas na mesma escala e unidade de medida | Preserva as variâncias originais das variáveis. Só deve ser utilizada quando as diferenças de dispersão possuírem significado biológico relevante. |

### 1.3. Decomposição Espectral via Algoritmo de Jacobi
O DataVance utiliza o algoritmo iterativo de **rotações de Jacobi** para matrizes simétricas reais. O algoritmo converte a matriz de correlação ou covariância $R$ em sua forma diagonal:
$$R \mathbf{v}_i = \lambda_i \mathbf{v}_i$$
Em que:
- $\lambda_i$: $i$-ésimo **autovalor** (*eigenvalue*), correspondente à quantidade de variância retida pelo componente $i$.
- $\mathbf{v}_i$: $i$-ésimo **autovetor** (*eigenvector*), cujos elementos representam os coeficientes lineares (pesos) das variáveis originais no componente.

### 1.4. Percentual de Variância Explicada
O percentual de variância retido pelo $i$-ésimo componente é dado por:
$$\% \text{ Variância}_i = \left( \frac{\lambda_i}{\sum_{j=1}^p \lambda_j} \right) \times 100$$
O relatório exibe a tabela completa com autovalores, variância individual e variância acumulada.

### 1.5. Cargas dos Componentes (*Loadings*) e Escores (*Scores*)
- **Cargas (*Loadings*)**: Medem o grau de correlação linear entre a variável original $j$ e o componente principal $i$:
  $$l_{ji} = v_{ji} \sqrt{\lambda_i}$$
- **Escores dos Componentes (*Scores*)**: Coordenadas de cada parcela ou observação no espaço multidimensional dos componentes, permitindo identificar agrupamentos naturais de tratamentos.

### 1.6. Gráfico de Sedimentação (*Scree Plot*)
Na aba **Gráficos Visuais**, ao selecionar `Scree Plot de Autovalores (PCA)`, o DataVance renderiza a curva de decaimento dos autovalores em função do número de componentes. O ponto de inflexão (*cotovelo*) da curva auxilia o pesquisador a definir o número ótimo de componentes a serem retidos para interpretação.

> [!NOTE]
> O DataVance calcula os autovalores, autovetores, cargas e a matriz de escores de todas as observações no relatório textual, e renderiza o *Scree Plot* no visualizador gráfico. Gráficos de dispersão bidimensional tipo *biplot* (CP1 vs. CP2) não são renderizados na interface gráfica nesta versão.

---

## 2. Processo Analítico Hierárquico (AHP de Thomas Saaty)

### 2.1. Finalidade
O método **AHP (Analytic Hierarchy Process)** é uma técnica multicritério de auxílio à tomada de decisão amplamente empregada no planejamento agropecuário, seleção de genótipos, escolha de fornecedores, priorização de investimentos e zoneamento ambiental.

### 2.2. Matriz de Julgamento Par a Par e Escala de Saaty
Os decisores comparam a importância relativa de cada par de critérios utilizando a escala fundamental de Saaty (de 1 a 9):

| Intensidade de Importância | Definição Qualitativa |
| :---: | :--- |
| **1** | Importância igual entre ambos os critérios |
| **3** | Importância moderada de um critério sobre o outro |
| **5** | Importância forte |
| **7** | Importância muito forte ou demonstrada |
| **9** | Importância extrema ou absoluta |
| **2, 4, 6, 8** | Valores intermediários entre os julgamentos adjacentes |
| **Recíprocos ($1/3, 1/5, \dots$)**| Se o critério $A$ tem importância 3 em relação a $B$, então $B$ tem importância $1/3$ em relação a $A$ |

### 2.3. Vetor de Prioridades (Pesos)
O DataVance calcula o vetor de prioridades relativas normalizado através do **método da média geométrica das linhas**:
$$w_i = \frac{\left( \prod_{j=1}^n a_{ij} \right)^{1/n}}{\sum_{k=1}^n \left( \prod_{j=1}^n a_{kj} \right)^{1/n}}$$
A soma de todos os pesos $w_i$ é rigorosamente igual a $1{,}0$ ($100\%$).

### 2.4. Avaliação da Consistência dos Julgamentos
Como julgamentos humanos podem apresentar intransitividades (ex: julgar que $A > B$, $B > C$, mas declarar que $C > A$), o AHP calcula métricas formais de coerência lógica:

1. **Maior Autovalor ($\lambda_{\max}$)**:
   $$\lambda_{\max} = \frac{1}{n} \sum_{i=1}^n \frac{[A \mathbf{w}]_i}{w_i}$$
2. **Índice de Consistência ($CI$)**:
   $$CI = \frac{\lambda_{\max} - n}{n - 1}$$
3. **Índice Aleatório ($RI$)**: Valor empírico esperado para matrizes de mesma ordem preenchidas aleatoriamente (tabela de Saaty).
4. **Razão de Consistência ($CR$)**:
   $$CR = \frac{CI}{RI}$$

### 2.5. Critério de Aceitação de Saaty:
- **Se $CR \le 0{,}10$ ($10\%$)**: A matriz de julgamento é **CONSISTENTE**. Os pesos calculados são estatisticamente válidos e confiáveis para a tomada de decisão.
- **Se $CR > 0{,}10$**: A matriz é **INCONSISTENTE**. O software alerta que os julgamentos par a par contêm contradições lógicas e recomenda a revisão das comparações pelo decisor.
