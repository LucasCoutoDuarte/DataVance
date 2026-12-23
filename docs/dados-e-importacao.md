# Manual de Dados, Importação e Motor Rio

O **DataVance** integra uma implementação de alto desempenho do motor de importação baseado no conceito do consagrado pacote **`rio`** (versão 1.3.0), unificando a leitura, diagnóstico, conversão e exportação de dados em uma interface consistente e intuitiva.

Este capítulo explica detalhadamente como carregar conjuntos de dados, os formatos aceitos, o tratamento de dados faltantes, as transformações matemáticas e a sincronização com os módulos analíticos.

---

## 1. Conceito e Escopo: Conjunto de Dados vs. SGBD

> [!IMPORTANT]
> **Esclarecimento Fundamental:** O DataVance é um software de análise estatística voltado ao processamento de matrizes de dados experimentais tabulares (*data frames*). O botão e os menus denominados **"Banco de dados"** referem-se a arquivos estruturados de dados (como planilhas Excel, tabelas CSV ou bancos de dados locais em formato dBASE `.dbf`), e **não** a um cliente de conexão de rede para Sistemas Gerenciadores de Bancos de Dados relacionais cliente-servidor (como MySQL, PostgreSQL, Oracle ou Microsoft SQL Server).

---

## 2. Formatos de Arquivo Suportados

O motor Rio detecta automaticamente a estrutura interna, o delimitador e a codificação do arquivo com base na extensão e no cabeçalho:

| Categoria | Extensões | Mecanismo | Suporte |
| :--- | :--- | :--- | :---: |
| **Planilhas Delimitadas** | `.csv`, `.tsv`, `.tab`, `.psv`, `.txt`, `.dat` | Nativo C++ de alta performance | Leitura e Escrita |
| **Bancos dBASE / XBase** | `.dbf` | Leitor binário nativo (cabeçalho, campos e registros) | Leitura |
| **Ciência de Dados (Weka)**| `.arff` | Leitor nativo (`@relation`, `@attribute`, `@data`) | Leitura e Escrita |
| **Dados Estruturados** | `.json`, `.xml`, `.yaml`, `.yml` | Parsers nativos de tabelas e matrizes | Leitura e Escrita |
| **Tabelas Web e Relatórios**| `.html`, `.htm` | Extrator nativo de tags `<table>`, `<tr>`, `<td>` | Leitura e Escrita |
| **Formato de Intercâmbio**| `.dif` | Leitor nativo Data Interchange Format | Leitura |
| **Planilhas Microsoft Excel**| `.xlsx`, `.xls` | Integração automatizada com motor Rio | Leitura |
| **Planilhas OpenDocument**| `.ods`, `.fods` | Integração automatizada com motor Rio | Leitura |
| **Estatística: SPSS** | `.sav`, `.por` | Integração automatizada com motor Rio | Leitura |
| **Estatística: Stata** | `.dta` | Integração automatizada com motor Rio | Leitura |
| **Estatística: SAS** | `.sas7bdat`, `.xpt` | Integração automatizada com motor Rio | Leitura |
| **Objetos R Serializados** | `.rds`, `.rdata`, `.rda` | Integração automatizada com motor Rio | Leitura |

---

## 3. Fluxo de Importação pelo Botão "Adicionar banco de dados"

O botão destacado em azul `[Adicionar banco de dados]` (localizado na aba **Banco de Dados (Rio)**) é a porta de entrada principal para carregar dados locais.

### Procedimento Passo a Passo:
1. Clique no botão `[Adicionar banco de dados]`.
2. A janela padrão do Windows Explorer será aberta, já configurada com o filtro inteligente `Todos os Formatos Suportados pelo Rio`.
3. Navegue até a pasta desejada e selecione o arquivo.
4. **Seleção Múltipla de Arquivos**: A caixa de diálogo suporta seleção de múltiplos arquivos simultaneamente (pressionando `Ctrl` ou `Shift`).
   - Ao selecionar vários arquivos do mesmo tipo (por exemplo, `ensaio_rep1.csv`, `ensaio_rep2.csv`), o motor executa a função equivalente a `rio::import_list(..., rbind = TRUE)`, unificando todas as linhas em uma única tabela e adicionando a coluna identificadora `Arquivo_Origem`.
5. Clique em **Abrir**.

### Verificação de Integridade e Carregamento Seguro
Antes de transferir os dados para o ambiente de cálculo, o DataVance realiza verificações automáticas:
- **Verificação de Permissões**: Garante que o arquivo não está bloqueado com acesso exclusivo por outro software (como o Microsoft Excel).
- **Preservação de Estado**: Se o arquivo estiver corrompido ou inacessível, o sistema exibe uma mensagem clara de erro e **preserva integralmente a base de dados anterior**, impedindo perda de dados ativos.
- **Relatório de Diagnóstico**: Ao concluir com sucesso, exibe uma mensagem informativa contendo o nome do arquivo, total de linhas, total de colunas, formato identificado e data/hora da importação.

---

## 4. Importação da Área de Transferência (Clipboard)

Ideal para transferir dados copiados de planilhas abertas no Excel, Calc ou de tabelas na internet:

1. No Excel ou em seu navegador, selecione as células com os dados e pressione `Ctrl + C`.
2. No DataVance, acesse a aba **Banco de Dados (Rio)**.
3. Clique no botão `[Colar Clipboard]`.
4. O software interpreta instantaneamente as quebras de tabulação (`\t`) e de linha (`\r\n`), preenchendo a tabela de dados e sincronizando as dimensões para a análise.

---

## 5. Importação Direta da Web e Google Sheets

O DataVance permite importar dados hospedados online sem necessidade de salvá-los previamente no computador:

1. Clique no botão `[Importar URL...]`.
2. Na janela que se abre, digite ou cole o link do arquivo:
   - **Arquivos na Web**: Links diretos com protocolo HTTP ou HTTPS apontando para arquivos `.csv`, `.tsv`, `.json` ou `.txt`.
   - **Planilhas Google Sheets**: Cole diretamente o endereço de compartilhamento da planilha (por exemplo: `https://docs.google.com/spreadsheets/d/ID_DA_PLANILHA/edit...`). O DataVance converte automaticamente o endereço para o canal de exportação CSV (`/export?format=csv`) e baixa os dados em tempo real utilizando a API Windows WinINet.
3. Clique em `[Importar Base de Dados]`.

---

## 6. Diagnóstico de Metadados (`rio::get_info`)

Para auditar as propriedades técnicas de qualquer arquivo suportado sem necessariamente importá-lo:
1. Clique no botão `[Info do Arquivo]`.
2. O sistema exibe um relatório contendo:
   - Extensão identificada.
   - Código interno do formato e nome descritivo.
   - Tipo de suporte (leitura nativa ou via ponte estatística).
   - Função do Rio responsável pela importação e exportação.
   - Tamanho formatado do arquivo em disco (bytes, KB ou MB).
   - Status da importação e dimensões da matriz ativa.

---

## 7. Conversão de Formatos em 1 Clique (`rio::convert`)

O DataVance permite converter arquivos entre qualquer formato suportado sem depender de ferramentas externas:
1. Clique no botão `[Converter (Rio)...]`.
2. Selecione o **arquivo de origem** (por exemplo, uma tabela binária dBASE `.dbf` ou um arquivo Weka `.arff`).
3. Selecione o **formato de destino** desejado (por exemplo, `.csv`, `.json`, `.html`, `.xml` ou `.txt`) e o nome do novo arquivo.
4. O motor realiza a conversão com preservação de colunas e tipagem.
5. Ao final, o software pergunta se você deseja carregar imediatamente a base convertida para análise no Dashboard.

---

## 8. Tratamento de Valores Ausentes e Tipos de Dados

O motor estatístico lida com valores ausentes (*missing data*) aplicando regras rigorosas de integridade:
- **Identificadores Reconhecidos como Ausentes**:
  - Células vazias (`""`).
  - Representações canônicas: `"NA"`, `"na"`, `"NaN"`, `"nan"`, `"null"`, `"."`.
- **Estatísticas de Diagnóstico**: O sumário gerado pelo Rio indica a contagem exata de registros válidos e de dados faltantes para cada variável.
- **Tipagem Automática**:
  - **Colunas Numéricas**: Avaliadas automaticamente caso a maioria dos valores seja conversível para ponto flutuante de precisão dupla (`double`). Vírgulas decimais (`12,5`) são automaticamente convertidas para ponto (`12.5`).
  - **Colunas Textuais / Categóricas**: Preservadas para identificação de tratamentos, blocos ou fatores.

---

## 9. Transformações Matemáticas de Variáveis

Muitos procedimentos estatísticos (como a ANOVA e testes paramétricos) exigem que os dados atendam aos pressupostos de normalidade e homocedasticidade. Quando dados de contagem ou porcentagens violam esses pressupostos, o usuário pode aplicar transformações no DataVance:

1. No seletor **Transformação**, escolha a função apropriada:
   - `Raiz Quadrada: sqrt(x)`: Indicada para dados de contagem com distribuição de Poisson (ex: número de insetos, ácaros ou lesões por folha).
   - `Raiz c/ Constante: sqrt(x + 0.5)`: Recomendada quando os dados de contagem apresentam valores nulos ou próximos de zero.
   - `Logaritmo: log10(x)`: Adequada quando as variâncias são proporcionais às médias ou em distribuições assimétricas com cauda longa.
   - `Log c/ Constante: log10(x + 1)`: Utilizada quando existem valores iguais a zero nos dados originais.
   - `Arco Seno da Raiz de % (arcsin)`: Fórmula $\arcsin(\sqrt{x/100})$ em radianos, padrão na literatura agronômica para dados de porcentagem ou proporções (ex: porcentagem de germinação, incidência de doenças).
   - `Inversa: 1 / x`: Útil para dados de tempo até ocorrência de evento ou taxas de velocidade.
2. Clique no botão `[Aplicar]`.
3. Os dados na caixa de entrada são transformados instantaneamente e ficam prontos para nova análise.

---

## 10. Sincronização Automática com os Módulos Analíticos

Ao carregar ou colar um conjunto de dados na aba **Banco de Dados (Rio)**, o DataVance realiza a parametrização inteligente do ambiente:
1. **Delineamentos e ANOVA**: O software detecta a quantidade de colunas e linhas, sugerindo automaticamente o número de tratamentos e repetições correspondentes.
2. **Regressão**: Se houver duas colunas numéricas, a coluna 1 é vinculada ao eixo $X$ (variável independente) e a coluna 2 ao eixo $Y$ (variável dependente). Caso haja apenas uma coluna de dados, os índices ordinais ($1, 2, 3, \dots, N$) são atribuídos a $X$.
3. **Análise Multivariada (PCA)**: Todas as colunas numéricas identificadas são disponibilizadas para composição da matriz de dados multivariada.
