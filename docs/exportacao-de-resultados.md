# Manual de Exportação de Resultados e Gráficos

O **DataVance** foi planejado sob a diretriz de que uma análise só está verdadeiramente concluída quando pode ser incorporada de forma direta, íntegra e com qualidade profissional em trabalhos acadêmicos, teses e publicações científicas.

Este manual descreve todas as opções de exportação de dados, relatórios e imagens disponíveis no software.

---

## 1. Formatos Gráficos Suportados e Recomendações

O DataVance exporta gráficos em quatro formatos de arquivo distintos, além da cópia direta para a memória do sistema:

| Formato | Tipo de Imagem | Resolução / Qualidade | Principal Utilização |
| :--- | :--- | :--- | :--- |
| **PNG** | Rasterizado (Bitmap) | **300 DPI** nativo | Artigos científicos, periódicos indexados (SciELO, Embrapa, Springer), relatórios impressos. |
| **JPEG** | Rasterizado (Comprimido) | **95% de qualidade** (300 DPI) | Apresentações de slides (PowerPoint), documentos leves, compartilhamento por e-mail. |
| **SVG** | **Vetorial Puro (XML)** | Infinitamente escalável | Editoração gráfica profissional (Inkscape, Illustrator, CorelDRAW); periódicos internacionais de alto impacto. |
| **PDF** | **Vetorial Nativo (PDF 1.4)** | Independente de resolução | Documentos prontos para impressão, arquivamento técnico, relatórios acadêmicos. |
| **Clipboard** | Bitmap Windows (`CF_BITMAP`) | Alta fidelidade em tela | Colar instantâneo no Word, PowerPoint ou LibreOffice (`Ctrl + V`). |

---

## 2. Detalhes Técnicos dos Formatos de Exportação

### 2.1. Imagens Rasterizadas em Alta Resolução (PNG a 300 DPI)
Diferente de capturas manuais de tela (que operam na resolução padrão do monitor de 72 a 96 DPI e produzem imagens borradas quando impressas), o exportador do DataVance:
- Renderiza a imagem em um bitmap de alta densidade ($1600 \times 1000$ pixels).
- Grava explicitamente nos metadados do cabeçalho da imagem a resolução física de **300,0 pontos por polegada (DPI)** através da função `bmp.SetResolution(300.0f, 300.0f)`.
- Isso garante que editores de texto e diagramadores reconheçam automaticamente o tamanho correto para impressão sem distorções.

### 2.2. Gráficos Vetoriais Puros (SVG)
O formato **Scalable Vector Graphics (SVG)** exportado pelo DataVance é gerado diretamente em código XML padronizado (W3C):
- As barras, linhas, barras de erro e círculos de dispersão são gravados como elementos vetoriais geométricos (`<rect>`, `<line>`, `<circle>`, `<polyline>`).
- Os textos (títulos, eixos, letras de Tukey) são gravados com tags semânticas `<text>`.
- Permite ampliação infinita sem serrilhamento e possibilita que revisores ou diagramadores alterem cores, espessuras ou fontes individualmente em softwares vetoriais como o Inkscape ou Adobe Illustrator.

### 2.3. Documentos PDF Vetoriais Nativos (PDF 1.4)
O DataVance gera arquivos PDF de forma autônoma:
- Não utiliza drivers virtuais de impressora nem spooler do Windows.
- Constrói internamente os objetos de página, dicionários de fontes Helvetica Type 1, sequências de operadores vetoriais e a tabela de referências cruzadas (*xref table*) do padrão PDF 1.4.
- O resultado é um arquivo PDF ultraleve (geralmente menor que 10 KB), nítido e universalmente compatível.

---

## 3. Procedimento de Exportação Gráfica

Na aba **Gráficos Visuais**:
1. Certifique-se de que a análise foi executada e o gráfico desejado está sendo exibido no painel.
2. Utilize um dos botões da barra de ações:
   - `[Salvar Como...]`: Abre o diálogo para escolher qualquer um dos 4 formatos com nome personalizado.
   - `[PNG 300 DPI]`: Exporta diretamente como PNG em 300 DPI.
   - `[JPEG 95%]`: Exporta diretamente como JPEG comprimido com alta qualidade.
   - `[SVG (Vetor)]`: Exporta o código vetorial em SVG.
   - `[PDF]`: Exporta o documento vetorial em PDF.
   - `[Copiar Imagem]`: Copia o gráfico para a Área de Transferência.
3. Confirme o salvamento e verifique a mensagem de sucesso na barra de status.

---

## 4. Exportação de Relatórios Estatísticos

Nas abas analíticas, a barra de ferramentas superior oferece três opções para exportar os resultados textuais:

### 4.1. Copiar Relatório para Área de Transferência
- Clique no botão `[Copiar Relatório]`.
- Abra o Microsoft Word ou LibreOffice.
- Pressione `Ctrl + V`.
- **Dica de Formatação**: Para manter o alinhamento perfeito das colunas da tabela de ANOVA, selecione o texto colado no Word e aplique uma fonte monoespaçada (como `Consolas`, `Courier New` ou `Cascadia Mono`).

### 4.2. Salvar em Arquivo TXT
- Clique em `[Salvar TXT...]`.
- Escolha a pasta e o nome do arquivo.
- O arquivo gerado é codificado em **UTF-8**, preservando caracteres acentuados da língua portuguesa e quebras de linha padrão do Windows (`\r\n`).

### 4.3. Exportar Relatório Formatado em HTML
- Clique em `[Exportar HTML...]`.
- O software cria uma página web estilizada com folha de estilos CSS moderna, bordas arredondadas e cabeçalho institucional, que pode ser aberta em qualquer navegador ou convertida para PDF via função Imprimir do navegador.
