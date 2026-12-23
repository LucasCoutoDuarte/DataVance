# Manual de Gráficos Científicos

A comunicação visual de resultados experimentais é parte essencial de dissertações, teses, relatórios técnicos e artigos científicos submetidos a periódicos nacionais e internacionais. Gráficos de baixa resolução, com fontes ilegíveis ou sem indicação de erro experimental e significância estatística são frequentemente rejeitados por revisores.

O **DataVance** possui um motor gráfico próprio desenvolvido em **GDI+ nativo**, projetado para gerar gráficos de qualidade editorial prontos para publicação, com barras de erro padronizadas e anotação automática das letras de testes de médias.

---

## 1. Tipos de Gráficos Disponíveis

Na aba **Gráficos Visuais** (8º item da barra lateral), o usuário pode alternar entre três modalidades no seletor **Tipo de Gráfico**:

### 1.1. Gráfico de Barras de Médias com Letras Estatísticas
- **Objetivo**: Representar o desempenho médio dos tratamentos comparados na ANOVA.
- **Elementos Representados**:
  - **Barras Verticais**: Altura correspondente à média de cada tratamento.
  - **Barras de Erro ($\pm SE$)**: Indicadores verticais no topo de cada barra representando o **erro padrão da média** ($SE = \sqrt{QM_{\text{Res}} / r}$). Diferenciam a variabilidade real entre parcelas do erro amostral da média.
  - **Letras Estatísticas**: Letras minúsculas (`a`, `b`, `ab`, `c`...) desenhadas automaticamente logo acima das barras de erro, derivadas do teste de médias executado (Tukey, Scott-Knott, Duncan, Dunnett, SNK ou t).
  - **Rótulos dos Tratamentos**: Alinhados no eixo horizontal inferior com quebra e dimensionamento inteligente.

### 1.2. Curva de Regressão e Gráfico de Dispersão
- **Objetivo**: Visualizar a relação funcional contínua entre a variável independente $X$ e a resposta $Y$.
- **Elementos Representados**:
  - **Pontos de Dispersão**: Círculos representando cada par de observações reais $(X_i, Y_i)$.
  - **Curva Suave Ajustada**: Linha contínua calculada pontualmente ao longo do domínio de $X$ com base nos coeficientes estimados do polinômio ($1º$ ao $4º$ grau).
  - **Legenda Científica**: Caixa com a equação matemática ajustada e o valor do coeficiente de determinação ($R^2$).

### 1.3. Gráfico de Sedimentação (*Scree Plot* da ACP)
- **Objetivo**: Avaliar a taxa de decaimento dos autovalores associados a cada Componente Principal.
- **Elementos Representados**:
  - **Eixo X**: Índices ordinais dos Componentes Principais (CP1, CP2, CP3, etc.).
  - **Eixo Y**: Magnitude do autovalor correspondente ($\lambda_i$).
  - **Linha de Tendência e Marcadores**: Curva de decaimento com marcadores pontuais em cada autovalor, facilitando a identificação visual do ponto de estabilização (*cotovelo*).

---

## 2. Qualidade Gráfica e Ergonomia de Renderização

O módulo `ChartRenderer` implementa padrões estéticos rigorosos:
- **Anti-Aliasing Completo**: Suavização de linhas, curvas e bordas diagonais através de interpolação bicúbica de alta qualidade.
- **Renderização ClearType de Textos**: Tipografia vetorial nítida utilizando a família `Segoe UI` e fontes do sistema.
- **Eixos e Linhas de Grade Sutis**: Linhas de grade em cinza suave (`#E2E8F0`) que orientam a leitura sem poluir o gráfico.
- **Redimensionamento Fluido**: O painel gráfico adapta-se dinamicamente às dimensões da janela do DataVance sem perda de nitidez ou distorção de fontes.

---

## 3. Menu de Contexto e Atalhos Rápidos

Além dos botões na barra de ferramentas superior, você pode clicar com o **botão direito do mouse em qualquer área sobre o gráfico** para abrir o menu de contexto:

```text
+-------------------------------------------------------------+
|  Salvar Gráfico Como... (PNG, JPEG, SVG, PDF)               |
|  ---------------------------------------------------------  |
|  Exportar como PNG (300 DPI)...                             |
|  Exportar como JPEG (95%)...                                |
|  Exportar como SVG (Vetorial)...                            |
|  Exportar como PDF (Documento)...                           |
|  ---------------------------------------------------------  |
|  Copiar Gráfico para Área de Transferência (Word/PowerPoint)|
+-------------------------------------------------------------+
```

---

## 4. Diferenças entre Medidas de Incerteza nas Barras de Erro

> [!IMPORTANT]
> Em relatórios e artigos científicos, é obrigatório explicitar qual medida de incerteza está sendo representada na barra de erro:
> - **Erro Padrão da Média ($SE$)**: Utilizado pelo DataVance por padrão nas barras de médias ($\pm \sqrt{QM_{\text{Res}} / r}$). Expressa a precisão da estimativa da média.
> - **Desvio Padrão Amostral ($s$)**: Expressa a dispersão dos dados individuais em torno da média, sendo consideravelmente mais amplo que o erro padrão.
> - **Diferença Mínima Significativa ($DMS$)**: Mede o valor crítico necessário para que duas médias difiram estatisticamente, e não a dispersão em torno da média individual.
