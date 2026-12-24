# Manual Oficial do DataVance — Statistical Analysis & Intelligence

Bem-vindo ao **Manual Oficial de Uso e Documentação Técnica do DataVance**.

O **DataVance** é uma plataforma avançada de análise estatística, nativa em **C++** (64 bits) para **Windows 11**, desenvolvida para atender pesquisadores, pós-graduandos, professores e profissionais das ciências agrárias, biológicas, engenharias, ciências ambientais e análise de dados aplicados.

---

## Comece por aqui

[**Manual do DataVance**](manual.md): quando usar cada análise, como montar a tabela, como rodar, como ler o resultado e os erros mais comuns. É o mesmo texto da seção **Manual e ajuda** do programa (tecla F1). As páginas abaixo aprofundam a teoria e os cálculos.

---

## Estrutura do Manual

A documentação está organizada de forma modular, didática e progressiva. Utilize os links abaixo para acessar cada seção:

### 1. Fundamentos e Primeiros Passos
- [**Instalação e Compilação**](instalacao.md): Requisitos do sistema, execução direta de binários, scripts de instalação (`install.bat`), compilação pelo código-fonte (`build.bat`) e testes de validação matemática (`test_runner.exe`).
- [**Guia de Primeiros Passos**](primeiros-passos.md): Tutorial passo a passo para o primeiro uso, carregamento de conjuntos de teste embutidos, execução de ANOVA e exportação do primeiro gráfico.
- [**Manual da Interface Gráfica**](interface.md): Navegação pelas 11 seções, barra lateral, cartões de parâmetros, visualizador de relatórios, atalhos e tema escuro/claro.

### 2. Dados e Preparação
- [**Banco de Dados e Importação (Motor Rio)**](dados-e-importacao.md): Leitura de mais de 20 formatos de dados (`.csv`, `.xlsx`, `.dbf`, `.sav`, `.dta`, `.json`, `.arff`, `.html`, etc.), importação da Área de Transferência, download de URLs / Google Sheets, conversão de formatos e transformações matemáticas de variáveis.

### 3. Métodos Estatísticos Univariados e Experimentação
- [**Delineamentos Experimentais**](delineamentos-experimentais.md): Fundamentos, princípios da experimentação (casualização, repetição, controle local) e modelos matemáticos.
- [**Análise de Variância (ANOVA)**](anova.md): Delineamento Inteiramente Casualizado (DIC), Blocos ao Acaso (DBC), Quadrado Latino (DQL), Fatoriais $A \times B$ e Parcelas Subdivididas (*Split-Plot*). Fatorial triplo, adicional, parcelas no tempo, análise conjunta e ANCOVA estão no [manual](manual.md).
- [**Testes de Comparação de Médias**](testes-de-medias.md): Tukey (HSD), Scott-Knott, Duncan, Dunnett (com testemunha), SNK e Teste t em detalhe, com agrupamento por letras (`a`, `b`, `ab`). O programa traz também Bonferroni, Scheffé, Games-Howell e Waller-Duncan.
- [**Regressão e Correlação**](regressao-e-correlacao.md): Modelos polinomiais de 1º a 4º grau, ANOVA da regressão, pontos críticos e correlação de Pearson ($r$). Modelos não lineares, platôs e mapa de calor estão no [manual](manual.md).
- [**Estatística Descritiva**](estatistica-descritiva.md): Medidas de posição, dispersão, separatrizes, coeficiente de variação ($CV\%$), assimetria ($C_s$) e curtose ($K_k$).
- [**Testes de Normalidade**](testes-de-normalidade.md): Avaliação de aderência à distribuição Normal pelos testes de Shapiro-Wilk (Algoritmo Royston AS 181) e Kolmogorov-Smirnov.
- [**Testes Não-Paramétricos**](testes-nao-parametricos.md): Kruskal-Wallis (com pós-teste de Dunn), Mann-Whitney (Teste U), Friedman para blocos, Cochran Q para variáveis binárias e Bartlett para homogeneidade de variâncias.

### 4. Análise Multivariada
- [**Análise Multivariada (PCA e AHP)**](analise-multivariada.md): Análise de Componentes Principais (ACP/PCA por matriz de correlação ou covariância via autovalores de Jacobi e *Scree Plot*) e Processo Analítico Hierárquico (AHP de Saaty com Razão de Consistência).

### 5. Gráficos e Exportação
- [**Gráficos Científicos**](graficos.md): Renderização nativa GDI+, gráficos de barras com barras de erro ($\pm SE$) e letras de significância, curvas de regressão ajustadas e gráficos de sedimentação (*Scree Plot*).
- [**Exportação de Resultados e Gráficos**](exportacao-de-resultados.md): Exportação gráfica de alta resolução em PNG (300 DPI), JPEG (95%), vetoriais puros em SVG (XML) e PDF (PDF 1.4 nativo), cópia para Área de Transferência e relatórios em TXT e HTML.

### 6. Apoio Teórico, Suporte e Referências
- [**Guia de Interpretação Estatística**](interpretacao-estatistica.md): Como interpretar p-valores, significância estatística vs. relevância agronômica/prática, pressupostos e cuidados metodológicos.
- [**Solução de Problemas**](solucao-de-problemas.md): Diagnóstico e resolução de falhas de importação, execução e compilação.
- [**Perguntas Frequentes (FAQ)**](perguntas-frequentes.md): Respostas diretas para as dúvidas mais comuns de usuários e pesquisadores.
- [**Limitações Conhecidas**](limitacoes-conhecidas.md): Escopo do software, limites matemáticos atuais e funcionalidades não suportadas.
- [**Glossário Estatístico**](glossario.md): Dicionário de termos técnicos, acrônimos e definições em português brasileiro.

---

## Notação e Convenções Utilizadas

Ao longo deste manual, adotam-se as seguintes convenções:

| Elemento | Significado |
| :--- | :--- |
| `[Texto]` | Botão ou controle acionável na interface gráfica. |
| `**Negrito**` | Módulo, aba, cabeçalho de tabela ou termo estatístico central. |
| `*Itálico*` | Variável, notação matemática ou termo em língua estrangeira. |
| `> [!NOTE]` | Informação contextual, detalhes de implementação ou boas práticas. |
| `> [!WARNING]` | Alerta de pressuposto estatístico ou restrição operacional. |
| `> [!IMPORTANT]` | Requisito indispensável para correta execução do procedimento. |

---

## Como Contribuir ou Reportar Inconsistências

O DataVance é mantido com base no rigor científico e na verificação contínua de código. Caso encontre discrepâncias entre o comportamento do software e os resultados documentados, abra uma *Issue* no repositório GitHub detalhando o conjunto de dados utilizado, os parâmetros selecionados e os resultados esperados.
