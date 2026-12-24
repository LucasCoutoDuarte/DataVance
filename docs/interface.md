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
|  [D] Descritiva   |  Relatório  [IA] [Copiar] [TXT] [Word] [HTML] [Limpar]        |
|  [P] Multivariada |  +---------------------------------------------------------+  |
|  [T] Dados        |  | ÁREA DE SAÍDA (Inferior)                                |  |
|  [G] Gráficos     |  | Visualizador de Relatório (Consolas)                    |  |
|  [C] Croqui       |  | OU Painel de Renderização Gráfica (GDI+)                |  |
|  [I] Assistente IA|  +---------------------------------------------------------+  |
|  [?] Manual       |                                                               |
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
3. **11 Seções**:

| Ícone | Nome da Seção | Finalidade Principal |
| :---: | :--- | :--- |
| `[A]` | **Delineamentos e ANOVA** | DIC, DBC, DQL, fatoriais duplos e triplos, fatorial + adicional, parcelas subdivididas (também no tempo), análise conjunta e ANCOVA. |
| `[M]` | **Testes de Médias** | Dez testes de comparação, contrastes e planejamento do número de repetições. |
| `[R]` | **Regressão e Curvas** | Polinômios de 1º a 4º grau, modelos não lineares, platôs e correlação de Pearson. |
| `[N]` | **Não-Paramétricos** | Kruskal-Wallis, Mann-Whitney, Friedman, Bartlett e Cochran Q. |
| `[D]` | **Descritiva e Normalidade** | Medidas resumo, Shapiro-Wilk e Lilliefors (Kolmogorov-Smirnov). |
| `[P]` | **Análise Multivariada** | PCA, matriz de correlação (Pearson ou Spearman) e exemplo de AHP. |
| `[T]` | **Dados** | Digitar, colar, importar, transformar, converter e salvar a tabela. |
| `[G]` | **Gráficos Visuais** | Sete tipos de gráfico, com exportação em PNG (300 DPI), JPEG, SVG e PDF. |
| `[C]` | **Croqui e Sorteio** | Sorteio dos tratamentos, desenho da área e caderno de campo. |
| `[I]` | **Assistente IA** | Opcional: interpreta ou redige os resultados do relatório com IA local ou na nuvem. |
| `[?]` | **Manual e ajuda** | Manual completo, com índice, busca e exemplos. A tecla **F1** abre o tópico da tela atual. |

---

## 3. Cartões de Parâmetros (Área Superior)

A tecla **F5** executa a análise da seção aberta. O uso de cada análise está no [Manual do DataVance](manual.md); aqui ficam só os controles.

### Delineamentos e ANOVA
- **Delineamento**: 16 opções (DIC, DBC, DQL e, em DIC ou em blocos, fatorial A x B, fatorial A x B x C, fatorial + adicional, parcelas no tempo, análise conjunta e ANCOVA; parcelas subdivididas em blocos).
- **Comparação de Médias**: teste calculado junto com a ANOVA.
- **Tratamentos, Repetições e Blocos**: usados apenas quando os dados estão em uma coluna única. Com colunas nomeadas, o programa lê os níveis da própria tabela.
- **Significância**: 5% ou 1%.
- **Regressão**: automática para níveis numéricos, ou desligada.
- **`[Executar ANOVA (F5)]`** e **`[Carregar exemplo deste delineamento]`**.

### Testes de Médias
- **Método de Comparação**: Tukey, Scott-Knott, Duncan, Dunnett, SNK, t, Bonferroni, Scheffé, Games-Howell ou Waller-Duncan.
- **Nível Alpha** e **Controle** (número da testemunha, só para o Dunnett).
- **Contrastes (um por linha)** e **`[Testar contrastes]`**.
- **Planejamento** (diferença a detectar e poder) e **`[Planejar repetições]`**.
- Tudo nesta seção usa a última ANOVA executada.

### Regressão e Curvas
- **Modelo de regressão**: 1º a 4º grau, Mitscherlich, Logístico, Gompertz, Linear-platô, Quadrático-platô ou comparação de todos pelo AIC.
- **`[Ajustar regressão (F5)]`** e **`[Correlação de Pearson (r)]`**.

### Não-Paramétricos
- **Teste Estatístico**, **Nº de grupos** (só para coluna única) e **`[Executar teste (F5)]`**.

### Descritiva e Normalidade
- **`[Estatística descritiva (F5)]`**, **`[Shapiro-Wilk (normalidade)]`** e **`[Lilliefors (Kolmogorov-Smirnov)]`**.

### Análise Multivariada
- **Matriz Base (PCA)** e **`[Executar PCA (F5)]`**.
- **Correlação**, **Ajuste dos p-valores** e **`[Matriz de correlação]`**.
- **`[Exemplo de AHP (Saaty)]`**: calcula uma matriz pronta de 4 critérios.

### Dados
- **`[Adicionar banco de dados]`**, **`[Importar URL...]`** e **`[Colar da planilha]`**: trazem a tabela para o editor.
- **`[Salvar / Exportar...]`**, **`[Converter (Rio)...]`** e **`[Info do Arquivo]`**.
- **Transformação** e **`[Aplicar]`**: transformam as colunas de resposta.
- **`[Verificar dados]`**: relê o editor e mostra o resumo das colunas.

### Gráficos Visuais
- **Tipo de Gráfico**: barras de médias, curva de regressão, scree plot, resíduos x ajustados, QQ-plot, perfis no tempo e mapa de calor.
- **Opções do gráfico de barras**: barra de erro, ordem, cores, rótulos, eixo Y e título.
- **Exportação**: `Salvar Como...`, `PNG 300 DPI`, `JPEG 95%`, `SVG (Vetor)`, `PDF` e `Copiar Imagem`.

### Croqui e Sorteio
- **Delineamento**, **Tratamentos** (ou fatores A e B), **Repetições/Blocos**, **Semente** e **Colunas do croqui**.
- **`[Sortear croqui (F5)]`**, **`[Novo sorteio]`** e **`[Enviar caderno para Dados]`**.

### Assistente IA
- **Ação**: interpretar resultados, redigir para artigo científico, diagnóstico de pressupostos ou pergunta livre.
- **Contexto** (opcional) e **Pergunta** (só em Pergunta livre).
- **`[Analisar com IA (F5)]`**, **`[Cancelar (Esc)]`**, **`[Copiar resposta]`** e **`[Exportar...]`** (`.txt` ou `.md`).
- **`[Configurar IA]`**: provedor, URL base, chave de API, modelo, temperatura, máximo de tokens, tempo limite, limite do relatório, streaming e Modo Estritamente Local.
- O indicador no alto mostra se a IA é local (verde) ou externa (âmbar).

### Manual e ajuda
- **Busca**: filtra os tópicos, sem diferenciar acentos ou maiúsculas, e marca as palavras no texto. **Esc** limpa.
- **`[Abrir este exemplo]`**: carrega os dados do tópico e abre a análise já configurada. Se o editor tiver dados seus, o programa pergunta antes.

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
| `[Exportar Word...]` | Gera um documento `.docx` com os quadros em tabelas do Word e, se você quiser, o gráfico escolhido. |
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
