# Guia de Solução de Problemas (Troubleshooting)

Este guia fornece orientações práticas e diagnósticos objetivos para solucionar as ocorrências mais comuns na instalação, execução, importação de dados e cálculos no **DataVance**.

---

## 1. Problemas de Inicialização e Sistema Operacional

### Problema 1.1: O programa não abre ou fecha imediatamente ao clicar
- **Sintoma**: Ao dar duplo clique em `bin\DataVance.exe`, nada acontece ou a janela fecha instantaneamente.
- **Possíveis Causas**:
  1. Executável corrompido durante o download.
  2. Sistema operacional Windows de 32 bits (o DataVance é compilado exclusivamente para x86_64).
  3. Ausência das DLLs essenciais do subsistema Windows (`gdiplus.dll`, `user32.dll`).
- **Diagnóstico**:
  - Abra o Prompt de Comando (CMD) ou PowerShell na pasta raiz e execute diretamente:
    ```cmd
    bin\DataVance.exe
    ```
  - Observe se o terminal reporta algum código de erro de carregamento de imagem de 64 bits.
- **Solução**:
  - Certifique-se de estar utilizando o Windows 10 (versão 2004+) ou Windows 11 de 64 bits.
  - Caso tenha o código-fonte, execute `build.bat` para recompilar os binários.

---

### Problema 1.2: Aviso de proteção do Windows SmartScreen
- **Sintoma**: O Windows exibe uma janela azul com o título *"O Windows protegeu o seu computador"*.
- **Possíveis Causas**:
  - Mecanismo de segurança padrão do Windows Defender SmartScreen para executáveis compilados localmente ou baixados da internet sem assinatura digital comercial estendida (EV Code Signing).
- **Solução**:
  - Clique no link **"Mais informações"** exibido no texto do aviso.
  - Em seguida, clique no botão **"Executar assim mesmo"**.
  - O aplicativo iniciará normalmente e o aviso não será exibido em execuções subsequentes.

---

## 2. Problemas na Importação de Dados e Arquivos

### Problema 2.1: Mensagem "Acesso Negado / Arquivo Bloqueado" ao abrir planilha
- **Sintoma**: O DataVance exibe uma caixa de diálogo informando: *"Não foi possível acessar o arquivo... O arquivo pode estar bloqueado para leitura por outro aplicativo"*.
- **Causa**:
  - O arquivo selecionado está atualmente aberto no Microsoft Excel com bloqueio de compartilhamento exclusivo (*exclusive file lock*).
- **Diagnóstico**:
  - Verifique se a planilha está aberta em outra janela.
- **Solução**:
  - Feche o arquivo no Microsoft Excel (ou salve uma cópia) e repita a importação no DataVance.

---

### Problema 2.2: Falha na importação de arquivos proprietários (`.xlsx`, `.sav`, `.dta`, `.rds`)
- **Sintoma**: Ao tentar importar um arquivo `.xlsx` ou `.sav`, o DataVance informa que a leitura falhou.
- **Causa**:
  - A leitura de formatos proprietários de softwares comerciais depende da presença do ambiente R (`Rscript.exe`) e dos pacotes correspondentes (`readxl`, `haven`, `rio`).
- **Solução**:
  - **Opção A (Sem instalar nada)**: No software de origem (Excel, SPSS, Stata), salve ou exporte o arquivo como **CSV (delimitado por vírgula ou ponto e vírgula)** ou **TSV**. O DataVance lê arquivos CSV e TSV nativamente com altíssima velocidade.
  - **Opção B (Via Área de Transferência)**: Abra o arquivo no Excel, selecione as células, pressione `Ctrl + C` e clique no botão `[Colar Clipboard]` no DataVance.
  - **Opção C (Instalar R)**: Caso queira utilizar a leitura direta de `.xlsx`, certifique-se de ter o R instalado no computador em seu diretório padrão (`C:\Program Files\R\R-4.x.x`).

---

### Problema 2.3: Os dados colados aparecem com colunas misturadas
- **Sintoma**: Ao colar dados da Área de Transferência, todas as colunas aparecem coladas na mesma linha ou coluna.
- **Causa**:
  - O separador utilizado na cópia não é uma tabulação padrão ou há células com quebras de linha internas.
- **Solução**:
  - No Excel, certifique-se de copiar uma matriz retangular limpa (apenas números e cabeçalhos).
  - Ou clique no botão `[Sincronizar Análises]` na aba Banco de Dados para forçar a reinterpretação da tabela.

---

## 3. Problemas na Execução de Análises e Gráficos

### Problema 3.1: Mensagem "Não há dados para analisar" ao rodar a ANOVA
- **Sintoma**: Ao clicar em `[Executar ANOVA Completa]`, o programa exibe aviso de falta de dados.
- **Causa**:
  - A caixa de edição de dados na aba **Banco de Dados (Rio)** está vazia ou os valores não foram sincronizados.
- **Solução**:
  - Acesse a aba **Delineamentos e ANOVA** e clique em `[Carregar Exemplo (DIC)]` para testar o funcionamento básico.
  - Se for utilizar dados próprios, acesse a aba **Banco de Dados (Rio)**, cole ou importe a planilha e clique no botão `[Sincronizar Análises]`.

---

### Problema 3.2: O painel gráfico exibe "Nenhum teste de médias calculado ainda"
- **Sintoma**: Ao acessar a aba **Gráficos Visuais**, o gráfico de barras não aparece.
- **Causa**:
  - O gráfico de médias depende dos cálculos prévios de Quadrado Médio e Médias dos tratamentos gerados pela ANOVA.
- **Solução**:
  - Vá até a aba **Delineamentos e ANOVA**, configure os parâmetros e clique em `[Executar ANOVA Completa]`.
  - Retorne à aba **Gráficos Visuais**; o gráfico de barras com as letras estatísticas estará renderizado.

---

## 4. Problemas de Compilação pelo Código-Fonte

### Problema 4.1: O script `build.bat` informa "ERRO NA COMPILACAO!"
- **Diagnóstico**:
  - Verifique o terminal para identificar em qual etapa ocorreu a falha:
    - Se falhar na etapa `[1/4]`: Verifique se o compilador `windres` está presente e acessível em `build_tools\w64devkit\bin`.
    - Se falhar na etapa `[2/4]`: Indica erro de sintaxe ou biblioteca ausente.
    - Se falhar na etapa `[3/4]`: O executável anterior `bin\DataVance.exe` pode estar em execução em segundo plano, impedindo que o compilador sobrescreva o arquivo em disco.
- **Solução**:
  - Feche todas as instâncias abertas do DataVance (verifique no Gerenciador de Tarefas do Windows pressionando `Ctrl + Shift + Esc`).
  - Execute novamente `build.bat`.

---

## 5. Como Relatar um Erro (Bug Report)

Caso encontre um comportamento anômalo ou discrepância de cálculo matemático não coberta por este manual, abra uma **Issue** no repositório GitHub fornecendo:
1. **Versão do Windows**: (ex: Windows 11 Pro 64-bit versão 23H2).
2. **Procedimento para reproduzir o problema**: Passo a passo detalhado do que foi clicado ou executado.
3. **Conjunto de Dados**: Pequena amostra dos dados utilizados (em formato de texto ou CSV).
4. **Mensagem de Erro Exibida**: Captura de tela ou texto da mensagem apresentada pelo DataVance.
5. **Resultado Esperado vs. Resultado Obtido**.
