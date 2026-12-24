# <img src="src/resources/logo.png" width="44" height="44" alt="DataVance Logo" align="center" /> DataVance — Statistical Analysis & Intelligence

🌐 **Português (BR)** | [English](docs/README.en.md) | [Español](docs/README.es.md)

[![Plataforma](https://img.shields.io/badge/Plataforma-Windows%2011%20%7C%20Windows%2010%20(64--bit)-1F3864?logo=windows&logoColor=white)](docs/instalacao.md)
[![Linguagem](https://img.shields.io/badge/Linguagem-C%2B%2B%20Nativo%20(Win32%20%2F%20GDI%2B)-00599C?logo=c%2B%2B&logoColor=white)](docs/instalacao.md)
[![Compilador](https://img.shields.io/badge/Compilador-MinGW--w64%20GCC%2014.1-333333)](docs/instalacao.md)
[![Resolu%C3%A7%C3%A3o%20Gr%C3%A1fica](https://img.shields.io/badge/Gr%C3%A1ficos-PNG%20300%20DPI%20%7C%20SVG%20%7C%20PDF-0078D4)](docs/graficos.md)
[![Valida%C3%A7%C3%A3o%20Matem%C3%A1tica](https://img.shields.io/badge/Testes-100%25%20Aprovados-success)](src/test_runner.cpp)
[![Licen%C3%A7a](https://img.shields.io/badge/Licen%C3%A7a-MIT%20(uso%20livre)-green)](LICENSE)
[![Manual Oficial](https://img.shields.io/badge/Documenta%C3%A7%C3%A3o-Manual%20Completo%20(pt--BR)-informational)](docs/index.md)

O **DataVance — Statistical Analysis & Intelligence** é uma plataforma de computação e análise estatística desenvolvida nativamente em **C++ (64 bits)** para Windows 11 e Windows 10. Projetado com rigor matemático decimal e arquitetura ergonômica baseada no **Windows 11 Fluent Design**, o software atende pesquisadores, pós-graduandos, professores, agrônomos, biólogos, engenheiros e analistas de dados experimentais.

O programa opera como um aplicativo autônomo (*standalone*), livre de travas de expiração temporal, executando análises em memória em milissegundos e gerando quadros de ANOVA, agrupamentos por letras estatísticas e gráficos científicos prontos para publicação em periódicos internacionais.

A interface, os relatórios, os gráficos e o manual estão em **português (BR)**, **inglês** e **espanhol**. O idioma muda no seletor do canto superior direito, sem reiniciar o programa, e a escolha fica guardada para a próxima vez.

---

## 📑 Manual Oficial de Documentação Técnica

A documentação completa, didática e categorizada está disponível no diretório [`docs/`](docs/index.md):

| Categoria | Documento | Conteúdo Principal |
| :--- | :--- | :--- |
| **Manual** | [**Manual do DataVance**](docs/manual.md) | Quando usar cada análise, como montar a tabela, como ler o resultado e erros comuns. É o mesmo texto do programa (tecla F1). |
| **Começando** | [**Instalação e Compilação**](docs/instalacao.md) | Requisitos, instalação via script, compilação via `build.bat` e testes. |
| **Começando** | [**Guia de Primeiros Passos**](docs/primeiros-passos.md) | Tutorial rápido passo a passo para executar sua primeira ANOVA e gerar gráficos. |
| **Interface** | [**Manual da Interface Gráfica**](docs/interface.md) | Detalhamento da navegação lateral, 11 seções, relatórios, atalhos e Fluent Design. |
| **Dados** | [**Banco de Dados e Motor Rio**](docs/dados-e-importacao.md) | Importação de mais de 20 formatos, planilhas da web, conversão e transformações. |
| **Experimentação** | [**Delineamentos Experimentais**](docs/delineamentos-experimentais.md) | Fundamentos de repetibilidade, casualização, blocos e planejamento de ensaios. |
| **Experimentação** | [**Análise de Variância (ANOVA)**](docs/anova.md) | Equações, tabelas de ANOVA e exemplos para DIC, DBC, DQL, Fatoriais e Parcelas. |
| **Médias** | [**Testes de Comparação de Médias**](docs/testes-de-medias.md) | Tukey (HSD), Scott-Knott, Duncan, Dunnett, SNK e Teste t com letras estatísticas. |
| **Modelagem** | [**Regressão Polinomial e Correlação**](docs/regressao-e-correlacao.md) | Polinômios de 1º a 4º grau, ANOVA da regressão, pontos críticos e Pearson $r$. |
| **Estatística** | [**Estatística Descritiva**](docs/estatistica-descritiva.md) | Média, mediana, moda, separatrizes, dispersão, assimetria ($C_s$) e curtose ($K_k$). |
| **Estatística** | [**Testes de Normalidade**](docs/testes-de-normalidade.md) | Avaliação rigorosa por Shapiro-Wilk (Algoritmo Royston AS 181) e Kolmogorov-Smirnov. |
| **Não-Paramétricos**| [**Testes Não-Paramétricos**](docs/testes-nao-parametricos.md) | Mann-Whitney U, Kruskal-Wallis (com pós-teste de Dunn), Friedman, Cochran e Bartlett. |
| **Multivariada** | [**Análise Multivariada (PCA e AHP)**](docs/analise-multivariada.md) | Decomposição espectral de Jacobi, autovalores, autovetores, Scree Plot e AHP de Saaty. |
| **Comunicação** | [**Gráficos Científicos**](docs/graficos.md) | Renderização GDI+, barras de erro ($\pm SE$), letras nos topos e curvas ajustadas. |
| **Comunicação** | [**Exportação de Resultados**](docs/exportacao-de-resultados.md) | Arquivos em PNG (300 DPI), JPEG (95%), SVG vetorial, PDF nativo, TXT e HTML. |
| **Fundamentação** | [**Guia de Interpretação Estatística**](docs/interpretacao-estatistica.md) | p-valores, significância vs. relevância prática, multiplicidade e boas práticas. |
| **Suporte** | [**Solução de Problemas**](docs/solucao-de-problemas.md) | Diagnóstico e resolução de falhas de inicialização, arquivos bloqueados e compilação. |
| **Suporte** | [**Perguntas Frequentes (FAQ)**](docs/perguntas-frequentes.md) | Dúvidas comuns sobre licenciamento, citações acadêmicas e funcionamento offline. |
| **Transparência** | [**Limitações Conhecidas**](docs/limitacoes-conhecidas.md) | Escopo operacional do software, requisitos de formatos e limites matemáticos. |
| **Referência** | [**Glossário Estatístico**](docs/glossario.md) | Dicionário de termos técnicos, acrônimos e definições em português brasileiro. |

---

## 🔬 Matriz de Funcionalidades Implementadas e Verificadas

Todos os métodos listados abaixo foram inspecionados diretamente no código-fonte em C++ e aprovados na suíte de validação automatizada (`bin/test_runner.exe`):

| Módulo | Funcionalidade | Principais Entradas | Principais Saídas | Estado de Implementação |
| :--- | :--- | :--- | :--- | :---: |
| **ANOVA** | Delineamento Inteiramente Casualizado (DIC) | Tratamentos ($k$) e Repetições ($r$) | GL, SQ, QM, F calc, F tab (5% e 1%), p-valor, CV% | **Implementada e verificada** |
| **ANOVA** | Delineamento em Blocos ao Acaso (DBC) | Tratamentos ($k$) e Blocos ($b$) | Efeitos de tratamentos e de blocos, resíduo, CV% | **Implementada e verificada** |
| **ANOVA** | Delineamento em Quadrado Latino (DQL) | Matriz balanceada $t \times t$ | Efeitos de tratamentos, linhas, colunas e resíduo | **Implementada e verificada** |
| **ANOVA** | Experimento Fatorial $A \times B$ | Níveis de A, níveis de B, repetições | Efeitos principais (A, B), interação $A \times B$, blocos | **Implementada e verificada** |
| **ANOVA** | Parcelas Subdivididas (*Split-Plot*) | Níveis de A, níveis de B, blocos | Efeito de A (Erro A), B e $A \times B$ (Erro B), CV(A)% e CV(B)% | **Implementada e verificada** |
| **ANOVA** | Fatorial $A \times B \times C$ e fatorial + adicional | Fatores, repetições ou blocos | Interações duplas e tripla com desdobramento; fatorial vs. adicional e Dunnett | **Implementada e verificada** |
| **ANOVA** | Parcelas subdivididas no tempo (medidas repetidas) | Tratamento, tempo, bloco | Mauchly, Greenhouse-Geisser, Huynh-Feldt, testes multivariados, perfis no tempo | **Implementada e verificada** |
| **ANOVA** | Análise conjunta de locais ou anos | Local, tratamento, bloco | Análises individuais, homogeneidade dos resíduos, quadro conjunto | **Implementada e verificada** |
| **ANOVA** | Covariância (ANCOVA) em DIC e DBC | Tratamento, covariável, resposta | Paralelismo das retas, médias ajustadas com Tukey | **Implementada e verificada** |
| **ANOVA** | Parcelas perdidas em DBC, DQL e fatorial | Valor NA na tabela | Estimativa por mínimos quadrados, SQ tipo II | **Implementada e verificada** |
| **ANOVA** | Regressão nos tratamentos quantitativos | Níveis numéricos | Efeitos linear, quadrático, cúbico e desvios | **Implementada e verificada** |
| **ANOVA** | Diagnóstico, Box-Cox, tamanho de efeito e poder | Resíduos da ANOVA | Shapiro-Wilk, Bartlett, Levene, lambda com IC, eta², ômega², f de Cohen | **Implementada e verificada** |
| **Médias** | Teste de Tukey (HSD) | Nível $\alpha$ (5% ou 1%), resíduo ANOVA | DMS de Tukey, valor crítico $q$, agrupamento com letras (`a`, `b`) | **Implementada e verificada** |
| **Médias** | Teste de Scott-Knott | Nível $\alpha$, médias dos tratamentos | Partição ótima de máxima verossimilhança ($\lambda_0$), grupos disjuntos | **Implementada e verificada** |
| **Médias** | Teste de Duncan | Nível $\alpha$, amplitudes escalonadas | DMS por amplitude $p$, agrupamento com letras | **Implementada e verificada** |
| **Médias** | Teste de Dunnett | Nível $\alpha$, índice do tratamento controle | Valor crítico de Dunnett, contraste de tratamentos vs. controle | **Implementada e verificada** |
| **Médias** | Teste SNK (Student-Newman-Keuls) | Nível $\alpha$, resíduo ANOVA | Amplitudes críticas escalonadas, agrupamento com letras | **Implementada e verificada** |
| **Médias** | Teste t de Student (DMS de Fisher) | Nível $\alpha$, resíduo ANOVA | DMS calculada via quantil $t$, contrastes individuais | **Implementada e verificada** |
| **Médias** | Bonferroni, Scheffé, Games-Howell e Waller-Duncan | Resíduo da ANOVA ou variância de cada tratamento | Agrupamento com letras | **Implementada e verificada** |
| **Médias** | Contrastes e planejamento de repetições | Grupos ou coeficientes; diferença e poder | F, p, p de Scheffé, ortogonalidade; repetições necessárias | **Implementada e verificada** |
| **Regressão** | Mitscherlich, Logístico, Gompertz, Linear-platô e Quadrático-platô | Pares ordenados $(X, Y)$ | Parâmetros com erro padrão, $R^2$, AIC, BIC e comparação de modelos | **Implementada e verificada** |
| **Regressão** | Polinômios de 1º a 4º grau | Pares ordenados $(X, Y)$ | Equação ajustada, coeficientes com erro e teste t, ANOVA da regressão | **Implementada e verificada** |
| **Regressão** | Coeficientes de Determinação | Dados e valores ajustados | $R^2$ e $R^2$ ajustado ($R^2_{\text{adj}}$) | **Implementada e verificada** |
| **Regressão** | Ponto Crítico da Parábola | Modelo quadrático ajustado ($b_2 \ne 0$) | Coordenadas $(X_{\text{crítico}}, Y_{\text{crítico}})$, classificação em Máximo ou Mínimo | **Implementada e verificada** |
| **Regressão** | Correlação Linear de Pearson ($r$) | Pares ordenados $(X, Y)$ | Coeficiente $r$, teste t de significância, $r$ crítico a 5% e 1% | **Implementada e verificada** |
| **Descritiva**| Medidas Resumo Amostrais | Vetor de dados quantitativos | $N$, média, mediana, moda, mínimo, máximo, quartis, IQR, $s^2$, $s$, $SE$, $CV\%$ | **Implementada e verificada** |
| **Descritiva**| Momentos de Forma | Vetor de dados | Assimetria ($C_s$) e Curtose excessiva ($K_k$) padronizadas | **Implementada e verificada** |
| **Normalidade**| Teste de Shapiro-Wilk ($W$) | Amostras ($3 \le n \le 2000$) | Estatística $W$, normalização $Z$ (Algoritmo Royston AS 181), p-valor | **Implementada e verificada** |
| **Normalidade**| Teste de Kolmogorov-Smirnov ($D$) | Vetor de dados | Estatística $D$ de discrepância empírica e p-valor | **Implementada e verificada** |
| **Não-Param.**| Mann-Whitney (Teste U) | 2 amostras independentes | Estatística $U$, soma de postos, aproximação normal $Z$ com continuidade | **Implementada e verificada** |
| **Não-Param.**| Kruskal-Wallis ($H$) com Dunn | $k \ge 3$ amostras independentes | Estatística $H$ ajustada a empates + Pós-teste par a par de Dunn com Bonferroni | **Implementada e verificada** |
| **Não-Param.**| Teste de Friedman | $k$ tratamentos em $b$ blocos | Estatística $\chi_r^2$ baseada em postos dentro dos blocos e p-valor | **Implementada e verificada** |
| **Não-Param.**| Teste de Cochran ($Q$) | Matriz binária ($0$ e $1$) em blocos | Estatística $Q$ para proporções pareadas e p-valor | **Implementada e verificada** |
| **Não-Param.**| Teste de Bartlett | $k$ amostras independentes | Estatística de homogeneidade de variâncias (homocedasticidade) | **Implementada e verificada** |
| **Multivariada**| Componentes Principais (ACP / PCA) | Matriz de dados multivariada | Matriz de correlação/covariância, autovalores, autovetores, escores, Scree Plot | **Implementada e verificada** |
| **Multivariada**| Matriz de correlação (Pearson ou Spearman) | Uma variável por coluna | $r$, p ajustado (Holm, Bonferroni, FDR) e mapa de calor | **Implementada e verificada** |
| **Planejamento**| Croqui e sorteio | Tratamentos, repetições, semente | Desenho da área, caderno de campo e comando do R equivalente | **Implementada e verificada** |
| **Multivariada**| Método AHP de Thomas Saaty | Exemplo embutido ($4 \times 4$) | Vetor de prioridades normalizado, $\lambda_{\max}$, $CI$, $RI$ e Razão de Consistência ($CR$) | **Implementada e verificada** |
| **Dados** | Motor Rio (Leitura Multiformato) | Arquivos locais (.csv, .xlsx, .dbf, etc.) | Inspeção dinâmica de formato, importação em lote e sincronização | **Implementada e verificada** |
| **Dados** | Importação Web e Google Sheets | Endereço URL público ou planilha | Download via Windows WinINet e extração tabular | **Implementada e verificada** |
| **Dados** | Área de Transferência (Clipboard) | Células copiadas do Excel ou Calc | Interpretação de tabulações e carga instantânea | **Implementada e verificada** |
| **Gráficos** | Renderização Científica (GDI+) | Resultados de ANOVA, Regressão, PCA | Gráficos com barras de erro ($\pm SE$), letras de Tukey e linhas de grade | **Implementada e verificada** |
| **Exportação**| Exportação de Imagens Científicas | Painel gráfico ativo | **PNG em 300 DPI**, JPEG a 95%, **SVG vetorial**, **PDF 1.4 vetorial** | **Implementada e verificada** |
| **Exportação**| Exportação de Relatórios | Visualizador de texto ativo | Documento do Word (`.docx`) com tabelas, cópia do texto, arquivos TXT (UTF-8) e páginas HTML | **Implementada e verificada** |
| **Assistente IA** | Interpretação e redação opcionais com IA local ou na nuvem | Relatório aberto e servidor compatível com a API da OpenAI (LM Studio, Ollama, OpenAI, Gemini e outros) | Texto em português, inglês ou espanhol, com conferência dos números contra o relatório; a IA não faz cálculos | **Implementada e verificada** |

---

## 💻 Requisitos do Sistema

### Para Executar o Software
- **Sistema Operacional**: Windows 11 ou Windows 10 (versão 2004 ou superior recomendada).
- **Arquitetura**: Processador x86_64 (64 bits).
- **Memória RAM**: Mínimo de 128 MB (consumo típico em execução: ~20 MB).
- **Espaço em Disco**: 50 MB de espaço disponível.
- **Ambiente de Runtime**: **Nenhum runtime adicional é necessário** para executar o programa com formatos nativos (CSV, TSV, DBF, JSON, XML, HTML, ARFF, DIF, YAML).
- *(Opcional)*: R (versão 4.0+) instalado caso deseje importar formatos binários comerciais (`.xlsx`, `.sav`, `.dta`, `.sas7bdat`, `.rds`).

### Para Compilar a Partir do Código-Fonte
- **Compilador C++**: MinGW-w64 GCC 11.0 ou superior. O `build.bat` usa o [w64devkit 1.23.0](https://github.com/skeeto/w64devkit/releases/tag/v1.23.0) (GCC 14.1), baixado à parte e extraído em `build_tools\w64devkit` (o compilador não vai no repositório).
- **GNU Binutils**: `windres` para compilação de recursos e manifestos High-DPI.
- **Bibliotecas do Sistema**: Vinculadas estaticamente (`-lgdiplus -lgdi32 -lcomctl32 -lcomdlg32 -lwininet -luser32 -lkernel32`).

---

## ⚡ Instalação e Execução Rápida

### 1. Execução Direta (Portátil)
O repositório traz apenas o código-fonte: compile primeiro (passo 3). Depois, basta executar o binário gerado em `bin/`:
```cmd
bin\DataVance.exe
```

### 2. Instalação com Atalhos no Windows
Para criar automaticamente atalhos na Área de Trabalho e no Menu Iniciar e copiar o executável para `C:\DataVance`:
```cmd
installer\install.bat
```
*(Para remover os atalhos criados, execute `installer\uninstall.bat`)*.

### 3. Compilação a Partir do Código-Fonte
Baixe o [w64devkit 1.23.0](https://github.com/skeeto/w64devkit/releases/tag/v1.23.0) e extraia-o de modo que exista `build_tools\w64devkit\bin\g++.exe`. Depois, para compilar o executável e a suíte de testes em um único comando:
```cmd
build.bat
```

### 4. Execução da Suíte de Testes e Validação Matemática
Para auditar todos os algoritmos estatísticos e funções de importação do pacote Rio:
```cmd
bin\test_runner.exe
```

---

## 🏛️ Estrutura do Repositório

```text
datavance/
├── bin/                           # (gerado pelo build.bat) DataVance.exe e test_runner.exe
├── build_tools/                   # (baixar à parte) w64devkit com MinGW-w64 GCC 14.1
├── docs/                          # Manual Oficial de Documentação Técnica
│   ├── README.en.md               # Esta página em inglês
│   ├── README.es.md               # Esta página em espanhol
│   ├── index.md                   # Portal de navegação e índice do manual
│   ├── instalacao.md              # Requisitos, compilação e instalação
│   ├── primeiros-passos.md        # Tutorial prático de inicialização rápida
│   ├── interface.md               # Manual da interface gráfica e navegação
│   ├── dados-e-importacao.md      # Motor Rio, formatos aceitos e conversão
│   ├── delineamentos-experimentais.md # Princípios de experimentação agrícola
│   ├── anova.md                   # Modelos e tabelas de ANOVA (DIC, DBC, DQL, etc.)
│   ├── testes-de-medias.md        # Tukey, Scott-Knott, Duncan, Dunnett, SNK e t
│   ├── regressao-e-correlacao.md  # Modelos de 1º a 4º grau, vértice e Pearson r
│   ├── estatistica-descritiva.md  # Medidas resumo, dispersão, assimetria e curtose
│   ├── testes-de-normalidade.md   # Shapiro-Wilk (Royston AS 181) e Kolmogorov-Smirnov
│   ├── testes-nao-parametricos.md # Mann-Whitney, Kruskal-Wallis, Friedman, Bartlett
│   ├── analise-multivariada.md    # PCA (Jacobi, Scree Plot) e AHP de Saaty
│   ├── graficos.md                # Renderização GDI+, barras de erro e letras
│   ├── exportacao-de-resultados.md# PNG (300 DPI), SVG, PDF, TXT e HTML
│   ├── interpretacao-estatistica.md# Guia conceitual de interpretação de p-valores
│   ├── solucao-de-problemas.md    # Diagnóstico e resolução de falhas comuns
│   ├── perguntas-frequentes.md    # Perguntas mais frequentes (FAQ)
│   ├── limitacoes-conhecidas.md   # Escopo técnico e restrições conhecidas
│   └── glossario.md               # Glossário de termos estatísticos em pt-BR
├── installer/
│   ├── install.bat                # Script de instalação e criação de atalhos
│   └── uninstall.bat              # Script de remoção de atalhos
├── src/
│   ├── core/                      # Motores matemáticos e distribuições de probabilidade
│   ├── data/                      # Motor Rio, repositório de dados de exemplo e I/O
│   ├── resources/                 # Ícone multirresolução, manifesto High-DPI e recursos
│   ├── ui/                        # Shell Fluent Design, janela principal e GDI+
│   ├── main.cpp                   # Ponto de entrada WinMain
│   └── test_runner.cpp            # Suíte de testes automatizados
├── build.bat                      # Script oficial de compilação em lote
├── LICENSE                        # Licença MIT
└── README.md                      # Esta página de apresentação oficial
```

---

## 📜 Citação e Rigor Científico

O **DataVance** foi concebido sob o compromisso de assegurar que qualquer pesquisador possa rastrear e verificar a exatidão dos algoritmos utilizados. Ao publicar artigos científicos que utilizem resultados gerados pelo software, utilize a citação:

> *DataVance — Statistical Analysis & Intelligence (Windows 11 Edition, 64-bit). Disponível em: https://github.com/LucasCoutoDuarte/DataVance.*

---

## ⚖️ Licença

Copyright © 2026 **Lucas Couto Duarte**, autor do DataVance.

Distribuído sob a **[Licença MIT](LICENSE)**: o uso é livre, inclusive para fins comerciais, e qualquer pessoa pode usar, copiar, modificar e redistribuir o programa, desde que mantenha o aviso de copyright e o texto da licença. O software é fornecido "no estado em que se encontra", sem garantias.
