# Guia de Primeiros Passos no DataVance

Este tutorial foi elaborado para orientar novos usuários no primeiro contato com o **DataVance**, demonstrando como executar uma análise de variância completa, interpretar o relatório científico, visualizar o gráfico com letras estatísticas e exportar os resultados em menos de 5 minutos.

---

## 1. Visão Geral da Primeira Inicialização

Ao abrir o executável `bin\DataVance.exe`, a aplicação inicializa com o conjunto de dados padrão **DEMODIC** já carregado na memória:

1. **Barra Lateral de Navegação (à esquerda)**: Lista os 9 módulos analíticos do programa.
2. **Cartão de Parâmetros (topo da tela)**: Contém as configurações específicas do módulo selecionado (delineamento, fatores, repetições, nível de significância).
3. **Visualizador de Relatórios (área inferior)**: Apresenta as tabelas estatísticas em formato texto com alinhamento tabular e fonte monoespaçada (`Consolas`).
4. **Barra de Ferramentas de Ação (acima do relatório)**: Fornece acesso rápido aos comandos `[Copiar Relatório]`, `[Salvar TXT...]`, `[Exportar HTML...]` e `[Limpar]`.
5. **Barra de Status (rodapé)**: Indica o estado do sistema, a precisão matemática ativa (64-bit) e os arquivos manipulados.

---

## 2. Tutorial Rápido: Sua Primeira ANOVA em 5 Etapas

### Etapa 1: Carregar o Conjunto Demonstrativo (DIC)

Por padrão, o DataVance inicializa na aba **"Delineamentos e ANOVA"**. Caso deseje recarregar o conjunto de teste a qualquer momento:
1. Certifique-se de estar na aba **Delineamentos e ANOVA** (primeiro item da barra lateral).
2. Clique no botão `[Carregar exemplo deste delineamento]`.
3. Observe que o campo **Tratamentos** é preenchido com `4` e o campo **Repetições** com `5` (totalizando 20 observações).
4. A barra de status confirmará: `Exemplo carregado: DEMO DIC (Inteiramente Casualizado) (20 valores)`.

### Etapa 2: Configurar os Parâmetros da Análise

No cartão superior de parâmetros:
- **Delineamento**: Selecione `DIC - Inteiramente Casualizado` na lista suspensa.
- **Comparação de Médias**: Selecione `Teste de Tukey (HSD)`.
- **Significância**: Mantenha `5% de probabilidade (alpha = 0.05)`.
- **Tratamentos**: `4`.
- **Repetições**: `5`.

### Etapa 3: Executar a Análise de Variância

Clique no botão destacado em azul-marinho: `[Executar ANOVA (F5)]`.

Em milissegundos, o motor matemático calcula a análise e imprime o relatório completo no visualizador inferior:

```text
=========================================================================================
               QUADRO DA ANALISE DE VARIANCIA (ANOVA) - DIC
=========================================================================================
FV                   GL            SQ            QM         F calc    p-valor  Sig
-----------------------------------------------------------------------------------------
Tratamentos           3      630.0000      210.0000         3.1064    0.05607   ns
Residuo              16     1081.6000       67.6000
-----------------------------------------------------------------------------------------
Total                19     1711.6000
=========================================================================================
Media Geral: 30.7000
Desvio Padrao Residual: 8.2219
Coeficiente de Variacao (C.V. %): 26.78 %
F critico (5%): 3.2389 | F critico (1%): 5.2922
=========================================================================================
```

Logo abaixo, o relatório apresenta os resultados do **Teste de Tukey**:

```text
=========================================================================================
          TESTE DE COMPARACAO MULTIPLA DE MEDIAS: TUKEY (HSD)
=========================================================================================
Nivel de Significancia (alpha): 0.05
Valor critico q (amplitude estudentizada): 4.0460
Diferenca Minima Significativa (D.M.S.): 14.8809
-----------------------------------------------------------------------------------------
Tratamento                 Media          Repeticoes   Grupo Estatistico
-----------------------------------------------------------------------------------------
Tratamento 2             39.0000                   5   a
Tratamento 3             30.2000                   5   a
Tratamento 1             26.0000                   5   a
Tratamento 4             22.0000                   5   a
-----------------------------------------------------------------------------------------
* Medias seguidas pela mesma letra nao diferem significativamente entre si pelo teste
  de Tukey ao nivel de 5% de probabilidade.
=========================================================================================
```

### Etapa 4: Visualizar o Gráfico Científico

Com a ANOVA executada:
1. Clique no módulo **"Gráficos Visuais"** na barra lateral (8º item com ícone `[G]`).
2. O seletor **Tipo de Gráfico** exibirá: `Barras de Médias com Letras Estatísticas`.
3. O painel gráfico renderizará as barras de cada tratamento com:
   - Altura proporcional à média.
   - **Barras de erro** indicando o erro-padrão da média ($\pm SE$).
   - **Letras estatísticas** minúsculas desenhadas acima de cada barra (`a`, `b`, etc.).
   - Rótulos dos tratamentos e linha de grade sutil.

### Etapa 5: Exportar os Resultados para Artigos ou Relatórios

O DataVance oferece múltiplos canais para integração imediata com seu processador de texto:

#### Copiar Texto da Análise:
- Clique no botão `[Copiar Relatório]` na barra de ferramentas superior.
- Abra o Microsoft Word, LibreOffice Writer ou bloco de notas e pressione `Ctrl + V`.
- O relatório mantém todo o alinhamento com fonte monoespaçada.

#### Exportar Gráfico em Alta Resolução (300 DPI):
- Na aba **Gráficos Visuais**, clique em `[PNG 300 DPI]` ou `[SVG (Vetor)]`.
- Escolha o nome e a pasta de destino.
- Ou clique em `[Copiar Imagem]` e cole diretamente no Word ou PowerPoint com `Ctrl + V`.

---

## 3. Próximos Passos Recomendados

Agora que você realizou sua primeira análise com sucesso:
- Consulte o [**Manual da Interface Gráfica**](interface.md) para conhecer todos os botões e recursos da janela principal.
- Leia o [**Manual de Importação e Dados**](dados-e-importacao.md) para aprender a carregar suas próprias planilhas do Excel, arquivos CSV ou colar dados da Área de Transferência.
- Explore o [**Manual de Delineamentos Experimentais e ANOVA**](anova.md) para trabalhar com blocos (DBC), quadrados latinos (DQL), fatoriais e parcelas subdivididas.
