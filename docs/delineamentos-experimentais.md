# Delineamentos Experimentais: Fundamentos e Planejamento

A experimentação científica busca comparar tratamentos e mensurar o efeito de fatores controlados sobre variáveis de interesse, minimizando a influência de fontes não controladas de variação (o erro experimental).

O **DataVance** foi desenvolvido com foco prioritário na pesquisa agronômica, florestal, biológica e tecnológica, disponibilizando os delineamentos clássicos consolidados na literatura estatística (Gomes, 2009; Banzatto & Kronka, 2013; Cochran & Cox, 1957).

---

## 1. Princípios Básicos da Experimentação

Para que um ensaio experimental produza estimativas não tendenciosas e permita inferências válidas, três princípios fundamentais devem ser observados no planejamento:

### 1.1. Repetição
Consiste na aplicação do mesmo tratamento a mais de uma unidade experimental (parcela).
- **Funções essenciais**:
  1. Permitir a estimativa da variância do erro experimental ($QM_{\text{Resíduo}}$).
  2. Aumentar a precisão das estimativas das médias dos tratamentos, uma vez que a variância da média é inversamente proporcional ao número de repetições:
     $$V(\bar{Y}_i) = \frac{\sigma^2}{r}$$
  3. Aumentar o número de graus de liberdade do resíduo, ampliando o poder dos testes estatísticos.

### 1.2. Casualização (Aleatorização)
Consiste na distribuição aleatória dos tratamentos entre as unidades experimentais disponíveis.
- **Função**: Assegurar que cada unidade experimental tenha a mesma probabilidade de receber qualquer um dos tratamentos, evitando tendenciosidades do pesquisador e garantindo a independência dos erros amostrais.

### 1.3. Controle Local
Técnica que divide unidades experimentais heterogêneas em subgrupos homogêneos denominados **blocos**.
- **Função**: Isolar a variação sistemática previsível do ambiente (por exemplo, gradiente de fertilidade do solo, inclinação do terreno, umidade, lotes de sementes), reduzindo o resíduo e aumentando a sensibilidade do ensaio.

---

## 2. Visão Geral dos Delineamentos Disponíveis no DataVance

O DataVance implementa algoritmos de cálculo exato para cinco classes de arranjos experimentais:

| Sigla | Nome do Delineamento | Princípios Utilizados | Condição Recomendada de Uso |
| :---: | :--- | :--- | :--- |
| **DIC** | Delineamento Inteiramente Casualizado | Repetição + Casualização | Condições rigorosamente homogêneas (laboratórios, casas de vegetação, ensaios in vitro). |
| **DBC** | Delineamento em Blocos ao Acaso | Repetição + Casualização + Controle Local (1 direção) | Condições de campo ou ensaios com heterogeneidade conhecida em um gradiente (solo, declive, bancadas). |
| **DQL** | Delineamento em Quadrado Latino | Repetição + Casualização + Controle Local duplo (linhas e colunas) | Condições com dois gradientes perpendiculares de heterogeneidade (ex: fertilidade em x e umidade em y). |
| **FAT** | Experimentos Fatoriais ($A \times B$) | Combinação de todos os níveis dos fatores (em DIC ou DBC) | Investigação simultânea de dois fatores e do efeito de sua interação. |
| **SPLIT**| Parcelas Subdivididas (*Split-Plot*) | Casualização em dois níveis com duas estruturas de erro | Quando um fator exige parcelas grandes (mecanização, irrigação) e o outro parcelas menores (cultivares, adubos). |

---

## 3. Critérios para Escolha do Delineamento

Ao planejar seu ensaio, avalie os seguintes critérios antes de carregar os dados no DataVance:

```text
As unidades experimentais são completamente homogêneas?
├── SIM ──> Utilize o DIC (Delineamento Inteiramente Casualizado)
└── NÃO
    ├── Existe UM gradiente de variação ambiental conhecido?
    │   └── SIM ──> Utilize o DBC (Blocos ao Acaso)
    ├── Existem DOIS gradientes perpendiculares de variação?
    │   └── SIM ──> Utilize o DQL (Quadrado Latino, t x t)
    └── Há interesse no estudo conjunto de dois fatores?
        ├── Os fatores podem ser combinados na mesma dimensão de parcela?
        │   └── SIM ──> Utilize Fatorial A x B (em DIC ou em Blocos)
        └── Um dos fatores exige parcelas grandes e o outro subparcelas?
            └── SIM ──> Utilize Parcelas Subdivididas (Split-Plot)
```

---

## 4. Próximos Passos

Para consultar os modelos matemáticos, equações de somas de quadrados, parâmetros de interface e interpretação do quadro de análise de variância de cada arranjo, consulte o [**Manual de Análise de Variância (ANOVA)**](anova.md).
