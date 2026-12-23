# Manual da Interface Gráfica e Navegação

O **DataVance** adota os princípios de ergonomia visual do **Windows 11 Fluent Design**, substituindo o padrão clássico de caixas de diálogo modais e abas numeradas por uma interface contínua, responsiva e integrada ao Desktop Window Manager (DWM) do sistema operacional.

Este manual descreve detalhadamente cada área, controle, botão e comportamento da interface do usuário.

---

## 1. Arquitetura Visual e Filosofia de Design

A janela principal do DataVance é dividida em três regiões funcionais:

```text
+-----------------------------------------------------------------------------------+
|  DataVance - Statistical Analysis & Intelligence (Windows 11 Edition)         [-] [X]  |
+-------------------+---------------------------------------------------------------+
|  [LOGO] DataVance |  Título da Seção Ativa                                       |
|  Estatística Exp. |  Descrição do módulo e escopo analítico                       |
|  ---------------- |  +---------------------------------------------------------+  |
|  [A] Delineamentos|  | CARTÃO DE PARÂMETROS (Superior)                         |  |
|  [M] Testes Médias|  | [Seletores, Campos Numéricos, Botão de Ação Primária]   |  |
|  [R] Regressão    |  +---------------------------------------------------------+  |
|  [N] Não-Paramétr.|                                                               |
|  [D] Descritiva   |  Relatório da Análise       [Copiar] [Salvar] [HTML] [Limpar] |
|  [P] Multivariada |  +---------------------------------------------------------+  |
|  [T] Banco Dados  |  | ÁREA DE SAÍDA (Inferior)                                |  |
|  [G] Gráficos     |  | Visualizador de Relatório (Consolas)                    |  |
|  [S] Sobre        |  | OU Painel de Renderização Gráfica (GDI+)                |  |
|                   |  +---------------------------------------------------------+  |
+-------------------+---------------------------------------------------------------+
| Pronto | Modo de Alta Precisão 64-bit | Base: DEMODIC (4T x 5R)                   |
+-----------------------------------------------------------------------------------+
```

### Características Técnicas da Interface
- **Tema Claro / Escuro Automático**: Detecta dinamicamente a chave de registro do Windows `AppsUseLightTheme` e ajusta cores de fundo, texto, cartões e a barra de título (`DWMWA_USE_IMMERSIVE_DARK_MODE`).
- **Escala High-DPI Per-Monitor V2**: Todos os elementos (ícones, bordas, fontes, margens) são redimensionados proporcionalmente ao valor de DPI do monitor através da fórmula $\text{Pixels} = \text{MulDiv}(\text{Unidades}, \text{DPI}, 96)$.
- **Duplo Buffer (*Double-Buffering*)**: Elimina oscilações visuais (*flicker*) durante o redimensionamento da janela ou repintura do gráfico.

---

## 2. Barra Lateral de Navegação (Navigation Rail)

Localizada à esquerda da janela com largura fixa escalável de 240 pixels. Contém:
1. **Cabeçalho**: Logotipo circular oficial com o símbolo grego Alfa ($\alpha$), o título **DataVance** e o subtítulo institucional.
2. **Indicador de Seleção Ativa**: Pílula vertical azul-marinho de 3px adjacente ao item em uso.
3. **9 Módulos Principais**:

| Ícone | Nome da Seção | Finalidade Principal |
| :---: | :--- | :--- |
| `[A]` | **Delineamentos e ANOVA** | Análise de variância para DIC, DBC, DQL, Fatoriais e Parcelas Subdivididas. |
| `[M]` | **Testes de Médias** | Comparações múltiplas pós-ANOVA (Tukey, Scott-Knott, Duncan, Dunnett, SNK, t). |
| `[R]` | **Regressão e Curvas** | Modelos polinomiais de 1º a 4º grau, ANOVA da regressão, ponto crítico e correlação de Pearson. |
| `[N]` | **Não-Paramétricos** | Kruskal-Wallis, Mann-Whitney, Friedman, Bartlett e Cochran Q. |
| `[D]` | **Descritiva e Normalidade** | Medidas resumo, assimetria, curtose, Shapiro-Wilk (AS 181) e Kolmogorov-Smirnov. |
| `[P]` | **Análise Multivariada** | Componentes Principais (ACP/PCA via autovalores de Jacobi) e Método AHP de Saaty. |
| `[T]` | **Banco de Dados (Rio)** | Importação automática de mais de 20 formatos, links da web, conversão e transformações. |
| `[G]` | **Gráficos Visuais** | Visualização e exportação gráfica em PNG (300 DPI), SVG, PDF e JPEG. |
| `[S]` | **Sobre o DataVance** | Informações de arquitetura, identidade visual, atalhos e documentação. |

---

## 3. Cartões de Parâmetros (Área Superior)

Cada aba selecionada exibe seu cartão específico com controles nativos de entrada:

### Aba 0: Delineamentos e ANOVA
- **Delineamento (Combo)**: Seleciona o arranjo experimental:
  - `DIC - Inteiramente Casualizado`
  - `DBC - Blocos ao Acaso`
  - `DQL - Quadrado Latino`
  - `Fatorial A x B (DIC)`
  - `Fatorial A x B (Blocos)`
  - `Parcelas Subdivididas (Split-Plot)`
- **Comparação de Médias (Combo)**: Define o teste pós-hoc a ser calculado imediatamente após a ANOVA.
- **Tratamentos (Edit)**: Quantidade de níveis do fator principal ou de tratamentos.
- **Repetições (Edit)**: Número de repetições por tratamento (ou repetições no fatorial).
- **Blocos (Edit)**: Quantidade de blocos (utilizado em DBC, DQL, Fatorial em Blocos e Parcelas).
- **Significância (Combo)**: Nível $\alpha$ do teste F e do teste de médias ($5\%$ ou $1\%$).
- **`[Executar ANOVA Completa]` (Botão Primário)**: Dispara o cálculo em memória e atualiza o relatório e o gráfico.
- **`[Carregar Exemplo (DIC)]` (Botão Secundário)**: Carrega os 20 valores do conjunto demonstrativo oficial.

### Aba 1: Testes de Médias
- **Método de Comparação (Combo)**: Permite recalcular ou alternar entre Tukey HSD, Scott-Knott, Duncan, Dunnett, SNK ou Teste t sem reexecutar a ANOVA.
- **Nível Alpha (Combo)**: Alterna entre $\alpha = 0{,}05$ ($5\%$) e $\alpha = 0{,}01$ ($1\%$).
- **Índice do Controle (Dunnett) (Edit)**: Define o tratamento de referência (padrão: `1`).
- **`[Executar Teste de Médias]` (Botão Primário)**: Recalcula as amplitudes críticas e as letras estatísticas.

### Aba 2: Regressão e Curvas
- **Grau do Modelo Polinomial (Combo)**: Alterna entre Linear (1º), Quadrático (2º), Cúbico (3º) e Quártico (4º).
- **`[Ajustar Regressão Polinomial]` (Botão Primário)**: Estima coeficientes, teste t, ANOVA da regressão e vértice.
- **`[Correlação de Pearson (r)]` (Botão Secundário)**: Calcula o coeficiente $r$, estatística $t$ e valores críticos a 5% e 1%.

### Aba 3: Não-Paramétricos
- **Teste Estatístico (Combo)**: Seleciona Kruskal-Wallis, Mann-Whitney U, Friedman, Bartlett ou Cochran Q.
- **`[Executar Teste Não-Paramétrico]` (Botão Primário)**: Processa as amostras e exibe estatística e p-valor.

### Aba 4: Descritiva e Normalidade
- **`[Estatística Descritiva Completa]` (Botão Primário)**: Computa $N$, média, mediana, moda, variância, desvio padrão, erro padrão, CV%, assimetria e curtose.
- **`[Shapiro-Wilk (Normalidade W)]` (Botão Primário)**: Executa o algoritmo Royston AS 181.
- **`[Kolmogorov-Smirnov (D)]` (Botão Secundário)**: Testa a aderência à distribuição Normal padrão.

### Aba 5: Análise Multivariada
- **Matriz Base (PCA) (Combo)**: Alterna entre Matriz de Correlação (padronizada) ou Matriz de Covariância.
- **`[Executar PCA (Componentes)]` (Botão Primário)**: Decomposição espectral via algoritmo de Jacobi.
- **`[Executar Exemplo AHP (Saaty)]` (Botão Secundário)**: Processa matriz de critérios $4 \times 4$ e calcula a Razão de Consistência ($CR$).

### Aba 6: Banco de Dados (Rio)
- **`[Adicionar banco de dados]` (Botão Primário)**: Abre a caixa de diálogo para seleção de arquivos individuais ou múltiplos.
- **`[Importar URL...]`**: Baixa dados de endereços web HTTP/HTTPS ou planilhas publicadas no Google Sheets.
- **`[Colar Clipboard]`**: Importa tabelas copiadas do Excel ou de páginas web.
- **`[Salvar / Exportar...]`**: Salva a base ativa em CSV, TSV, JSON, HTML, XML, ARFF, YAML ou TXT.
- **`[Converter (Rio)...]`**: Converte arquivos entre formatos sem alterar o banco ativo.
- **`[Info do Arquivo]`**: Diagnóstico completo de metadados via `rio::get_info`.
- **`[Transformação]` e `[Aplicar]`**: Aplica funções matemáticas ($\sqrt{x}$, $\log_{10}$, arcsen, etc.) nas variáveis.
- **`[Sincronizar Análises]`**: Transfere as colunas numéricas para o dashboard de análise.
- **Área de Edição Tabular**: Permite visualizar, digitar ou editar valores numéricos manualmente.

### Aba 7: Gráficos Visuais
- **Tipo de Gráfico (Combo)**:
  - `Barras de Médias com Letras Estatísticas`
  - `Curva de Regressão e Dispersão`
  - `Scree Plot de Autovalores (PCA)`
- **Controles de Exportação**: Botões dedicados para salvar em formatos científicos (`Salvar Como...`, `PNG 300 DPI`, `JPEG 95%`, `SVG`, `PDF`, `Copiar Imagem`).

---

## 4. Visualizador de Relatórios e Barra de Ações

Localizado na área inferior da tela nas abas analíticas:
- **Controle Nativo**: Caixa de texto com suporte a rolagem vertical e horizontal, leitura rápida e seleção de texto.
- **Tipografia**: Fonte monoespaçada `Consolas` com ClearType ativo, assegurando o alinhamento perfeito de colunas, tabelas e matrizes.
- **Normalização de Quebras de Linha**: Converte caracteres `\n` isolados para `\r\n` (padrão Windows), evitando linhas truncadas.

### Botões da Barra de Ferramentas Superior

| Botão | Ação Executada |
| :--- | :--- |
| `[Copiar Relatório]` | Copia o texto integral exibido para a Área de Transferência do Windows em formato Unicode (`CF_UNICODETEXT`). Pronto para colar no Word (`Ctrl + V`). |
| `[Salvar TXT...]` | Abre o diálogo para salvar o relatório completo em arquivo de texto plano (`.txt`) codificado em UTF-8. |
| `[Exportar HTML...]` | Gera uma página web formatada (`.html`) com folha de estilos limpa, cabeçalho e tipografia adequada para visualização em qualquer navegador. |
| `[Limpar]` | Esvazia o conteúdo do visualizador para novas análises. |

---

## 5. Painel de Renderização Gráfica

Na aba **Gráficos Visuais**, o visualizador de relatórios é substituído pelo painel de pintura vetorial `DataVanceChartPanel`:
- Renderizado com antialiasing completo via **GDI+**.
- Redimensionamento suave em tempo real conforme o tamanho da janela principal.
- **Menu de Contexto do Botão Direito**: Clicar com o botão direito do mouse diretamente sobre a área do gráfico abre um menu flutuante com as opções de exportação e cópia instantânea para a Área de Transferência.

---

## 6. Barra de Status (Rodapé)

Localizada na extremidade inferior da janela:
- Informa a prontidão do sistema e a precisão do motor matemático (64-bit).
- Exibe o nome e a contagem de observações do conjunto de dados em uso.
- Informa o progresso de downloads da web via Rio ou confirmações de gravação de arquivos exportados.
