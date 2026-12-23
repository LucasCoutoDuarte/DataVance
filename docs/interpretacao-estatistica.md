# Guia de Interpretação Estatística para Pesquisadores

Um dos maiores desafios enfrentados por estudantes e pesquisadores na elaboração de artigos e dissertações é a **interpretação correta e crítica dos resultados estatísticos**. O cálculo matemático automatizado pelo DataVance fornece estimativas exatas, mas a interpretação científica e a discussão dos resultados continuam sendo responsabilidade do pesquisador.

Este guia oferece diretrizes conceituais para evitar equívocos comuns na interpretação dos testes estatísticos.

---

## 1. O Significado do p-valor e da Significância

### 1.1. O que é o p-valor?
O **p-valor** (*probabilidade de significância*) representa a probabilidade de se obter uma estatística de teste tão ou mais extrema do que a observada na amostra, **assumindo-se que a hipótese nula ($H_0$) seja verdadeira**.

- O p-valor **NÃO é** a probabilidade de a hipótese nula ser verdadeira.
- O p-valor **NÃO é** a probabilidade de o tratamento ter funcionado por acaso.
- Ele mede a compatibilidade dos seus dados empíricos com a hipótese de igualdade de tratamentos.

### 1.2. Códigos de Significância no DataVance:
- `**` ($p < 0{,}01$): Diferença altamente significativa ao nível de 1% de probabilidade.
- `*` ($0{,}01 \le p < 0{,}05$): Diferença significativa ao nível de 5% de probabilidade.
- `ns` ($p \ge 0{,}05$): Diferença não significativa ao nível de 5% de probabilidade.

---

## 2. Significância Estatística vs. Relevância Prática ou Biológica

> [!IMPORTANT]
> **Significância Estatística não é sinônimo de Importância Prática!**
> Um resultado pode ser altamente significativo do ponto de vista probabilístico ($p < 0{,}001$), mas expressar uma diferença de magnitude insignificante no campo ou na indústria.

### Exemplo Agronômico:
Imagine um ensaio comparando duas cultivares de soja com 20 repetições cada:
- A cultivar $A$ produz $3.850 \text{ kg/ha}$ e a cultivar $B$ produz $3.865 \text{ kg/ha}$ (uma diferença de apenas $15 \text{ kg/ha}$, ou $0{,}39\%$).
- Com um erro experimental extremamente baixo e muitas repetições, o teste de Tukey pode apontar diferença estatisticamente significativa ($p = 0{,}032$, `a` vs. `b`).
- No entanto, sob o ponto de vista prático de um produtor rural, uma diferença de $15 \text{ kg/ha}$ é economicamente irrelevante e não justifica o custo de substituição de sementes.

O pesquisador deve sempre analisar o **tamanho do efeito** (*effect size*) e a magnitude das diferenças entre as médias, e não apenas o p-valor.

---

## 3. O Problema da Multiplicidade de Testes

Quando múltiplos testes estatísticos independentes são executados sobre o mesmo conjunto de dados, a taxa de erro Tipo I acumulada de toda a família de testes ($\alpha_{\text{familiar}}$) cresce rapidamente:

$$\alpha_{\text{familiar}} = 1 - (1 - \alpha)^m$$
Em que $m$ é o número de comparações realizadas.

Por exemplo, ao comparar $6$ tratamentos par a par sem ajuste de multiplicidade, são realizadas $\frac{6 \times 5}{2} = 15$ comparações. Se cada teste for feito a $\alpha = 0{,}05$, a probabilidade de encontrar pelo menos um falso positivo ao acaso sobe para:
$$1 - (1 - 0{,}05)^{15} = 1 - 0{,}463 = 53{,}7\%$$

É por essa razão que o DataVance utiliza procedimentos que controlam rigorosamente o erro familiar:
- **Tukey (HSD)**: controla a taxa familiar para todas as comparações par a par.
- **Scott-Knott**: agrupa as médias através da partição de máxima verossimilhança sem inflar o erro.
- **Pós-teste de Dunn**: aplica a correção de Bonferroni para comparações não paramétricas.

---

## 4. Avaliação do Coeficiente de Variação ($CV\%$)

O $CV\%$ mede a precisão do experimento:
- Um $CV\%$ excessivamente elevado ($> 30\%$) indica que o erro experimental foi muito grande, o que pode mascarar diferenças reais entre tratamentos (aumentando o erro Tipo II).
- Um $CV\%$ excessivamente baixo ($< 2\%$) em ensaios de campo pode sugerir homogeneidade artificial ou dados pouco variáveis.

A interpretação do $CV\%$ deve sempre considerar a natureza da variável:
- Variáveis de **produção/rendimento de grãos**: tipicamente apresentam $CV$ entre $8\%$ e $18\%$.
- Variáveis de **germinação em laboratório**: tipicamente apresentam $CV < 8\%$.
- Variáveis de **contagem de pragas e incidência de doenças**: comumente apresentam $CV$ mais elevados ($25\%$ a $40\%$), sendo muitas vezes recomendada a aplicação de transformações ($\sqrt{x + 0{,}5}$ ou $\arcsin(\sqrt{\%})$).

---

## 5. Como Reportar os Resultados em Artigos Científicos

Ao redigir os resultados para um periódico científico, siga estas boas práticas:
1. **Identifique o Delineamento**: Declare o arranjo experimental utilizado (ex: *"O ensaio foi conduzido em delineamento em blocos casualizados com quatro repetições"*).
2. **Indique o Teste de Médias**: Explicite o teste pós-hoc e o nível de significância (ex: *"As médias foram comparadas pelo teste de Tukey a 5% de probabilidade"*).
3. **Apresente Médias e Medidas de Dispersão**: Nunca apresente médias isoladas. Inclua sempre o erro padrão da média ($SE$) ou o desvio padrão ($s$).
4. **Descreva as Letras nas Tabelas e Gráficos**: Adicione uma nota de rodapé clara (ex: *"Médias seguidas pela mesma letra na coluna não diferem significativamente entre si pelo teste de Scott-Knott ao nível de 5% de probabilidade"*).
