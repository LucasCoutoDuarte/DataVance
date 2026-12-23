# Instalação, Compilação e Requisitos do Sistema

Este guia detalha os requisitos operacionais, o procedimento para execução direta dos binários, o uso dos scripts de instalação e desinstalação, a compilação do código-fonte e a execução dos testes automatizados de validação matemática do **DataVance**.

---

## 1. Requisitos do Sistema

O DataVance foi projetado como uma aplicação nativa compilada diretamente para código de máquina x86_64, sem depender de máquinas virtuais, navegadores embarcados (Electron), runtimes .NET ou dependências de bibliotecas de terceiros para seu funcionamento principal.

### Requisitos Mínimos para Execução

| Componente | Requisito Mínimo | Observações |
| :--- | :--- | :--- |
| **Sistema Operacional** | Windows 10 (versão 2004+) ou Windows 11 | Compatibilidade com API DWM Dark Mode e Per-Monitor V2 High-DPI |
| **Arquitetura** | Processador de 64 bits (x86_64 / AMD64) | O binário é compilado nativamente em 64 bits |
| **Memória RAM** | 128 MB de memória disponível | O consumo típico em execução é inferior a 25 MB |
| **Armazenamento** | 50 MB de espaço livre em disco | Tamanho total do executável e recursos |
| **Placa de Vídeo / Monitor** | Resolução mínima de $1280 \times 720$ | Renderização gráfica vetorial acelerada via GDI+ |
| **Rede** | Conexão com a Internet (opcional) | Apenas necessária para a funcionalidade de importação de dados via URL e planilhas Google Sheets |

### Dependências Adicionais (Opcionais)

- **Importação Básica e Formatos Nativos**: Não requer nenhum componente externo. Formatos como CSV, TSV, PSV, TXT, DBF (dBASE), JSON, XML, HTML, ARFF, DIF e YAML são processados nativamente pelo motor em C++.
- **Importação de Formatos Proprietários Estatísticos (`.xlsx`, `.sav`, `.dta`, `.sas7bdat`, `.rds`)**: O motor Rio utiliza o interpretador `Rscript.exe` (R versão 4.0 ou superior) em segundo plano, caso disponível no sistema, para ler arquivos binários de pacotes estatísticos legados.

---

## 2. Como Obter e Executar o Programa

O DataVance pode ser executado diretamente em modo portátil (*standalone*) ou configurado com atalhos de sistema.

### Execução Portátil (Sem Instalação)

1. Localize o executável compilado no diretório `bin/`:
   ```text
   datavance/
   └── bin/
       └── DataVance.exe
   ```
2. Dê um duplo clique em `DataVance.exe` ou execute-o via terminal:
   ```cmd
   bin\DataVance.exe
   ```
3. O software será aberto instantaneamente, carregando o conjunto demonstrativo padrão **DEMODIC** na memória.

---

## 3. Instalação e Desinstalação no Windows

O projeto acompanha scripts em lote (*batch scripts*) no diretório `installer/` para padronizar a implantação em computadores de laboratório e estações de trabalho:

### Instalação Automatizada (`install.bat`)

O arquivo [installer/install.bat](file:///c:/Users/Lucas%20Couto%20Duarte/Downloads/assistat/installer/install.bat) realiza as seguintes operações:
1. Cria o diretório de destino `C:\DataVance`.
2. Copia o binário `DataVance.exe` para `C:\DataVance\DataVance.exe`.
3. Cria automaticamente um atalho no **Menu Iniciar** do usuário atual (`Programas\DataVance\DataVance.lnk`).
4. Cria um atalho direto na **Área de Trabalho** (`Desktop\DataVance.lnk`).

Para instalar:
1. Abra o Prompt de Comando ou PowerShell na raiz do projeto.
2. Execute o script:
   ```cmd
   installer\install.bat
   ```
3. Confirme a mensagem de sucesso exibida na tela.

### Desinstalação (`uninstall.bat`)

O arquivo [installer/uninstall.bat](file:///c:/Users/Lucas%20Couto%20Duarte/Downloads/assistat/installer/uninstall.bat) remove os atalhos criados na Área de Trabalho e no Menu Iniciar sem corromper arquivos pessoais:

```cmd
installer\uninstall.bat
```

> [!NOTE]
> Para remover totalmente o programa, basta excluir o diretório `C:\DataVance` após rodar o script de desinstalação.

---

## 4. Compilação a partir do Código-Fonte

Desenvolvedores e pesquisadores que desejam auditar ou recompilar o código-fonte podem fazê-lo utilizando o script oficial `build.bat`.

### Ferramentas de Compilação Necessárias

- **Compilador C++**: MinGW-w64 GCC (versão 11.0 ou superior, testado com GCC 14.1.0).
- **Utilitário de Recursos**: `windres` (incluso no GNU Binutils).
- **Shell**: Prompt de Comando (CMD) ou PowerShell do Windows.

O compilador não vai no repositório (são cerca de 320 MB). Baixe o [w64devkit 1.23.0](https://github.com/skeeto/w64devkit/releases/tag/v1.23.0), uma distribuição portátil do MinGW-w64 com GCC 14.1, e extraia-o na raiz do projeto de modo que exista `build_tools\w64devkit\bin\g++.exe`. O `build.bat` procura o compilador nesse caminho.

### Passo a Passo de Compilação

Na raiz do repositório, execute:

```cmd
build.bat
```

O script executará as quatro etapas do pipeline de compilação:

1. **Compilação de Recursos (`windres`)**:
   - Converte `src\resources\resource.rc` (ícones multirresolução, manifesto High-DPI Per-Monitor V2) em `resource.o`.
2. **Compilação dos Módulos C++**:
   - Módulos matemáticos: `distributions.cpp`, `anova.cpp`, `mean_tests.cpp`, `regression.cpp`, `nonparametric.cpp`, `normality.cpp`, `descriptive.cpp`, `multivariate.cpp`.
   - Módulos de dados e I/O: `file_io.cpp`, `rio.cpp`.
   - Módulos de interface gráfica e gráficos: `chart_renderer.cpp`, `main_window.cpp`, `main_shell.cpp`, `main.cpp`.
3. **Vinculação do Executável Principal**:
   - Vinculação estática (`-static -static-libgcc -static-libstdc++`) com flags de subsistema Windows (`-mwindows`).
   - Bibliotecas Win32 vinculadas: `gdiplus`, `gdi32`, `comctl32`, `comdlg32`, `wininet`, `user32`, `kernel32`.
   - Gera o arquivo `bin\DataVance.exe`.
4. **Compilação da Suíte de Testes**:
   - Compila `src\test_runner.cpp` vinculando os motores estatísticos para gerar `bin\test_runner.exe`.

---

## 5. Execução dos Testes Automatizados

O DataVance inclui uma suíte rigorosa de validação matemática e testes de estresse de I/O em `src/test_runner.cpp`.

Para executar a validação completa:

```cmd
bin\test_runner.exe
```

### Conjunto de Verificações Executadas

O test runner valida:
1. **Distribuições de Probabilidade**: Precisão de quantis e probabilidades acumuladas de $F$, $t$ de Student, $\chi^2$ e amplitude estudentizada ($q$).
2. **ANOVA em DIC**: Exatidão de Graus de Liberdade, Soma de Quadrados, Quadrado Médio, estatística $F$ e $CV\%$.
3. **Teste de Tukey (HSD)**: Diferença Mínima Significativa e atribuição de letras estatísticas.
4. **Teste de Scott-Knott**: Agrupamento ótimo por razão de verossimilhança sem sobreposições.
5. **ANOVA em DBC**: Efeitos de tratamentos e de blocos.
6. **Regressão Polinomial**: Ajuste linear e quadrático com cálculo de coeficientes e $R^2$.
7. **Shapiro-Wilk**: Estatística $W$ e normalização $Z$ via Algoritmo Royston AS 181.
8. **Análise de Componentes Principais (PCA)**: Decomposição espectral de Jacobi, autovalores e percentual de variância explicada.
9. **Exportação Gráfica**: Geração e integridade de arquivos PNG (300 DPI), SVG e PDF vetoriais.
10. **Bateria de Testes do Motor Rio**:
    - Leitura de planilhas Excel `.xlsx`.
    - Preservação de caracteres acentuados em UTF-8 e ANSI.
    - Tratamento de valores ausentes (`NA`, `NaN`, células em branco).
    - Carga de matrizes com mais de 50.000 células.
    - Preservação do banco de dados ativo em caso de tentativa de leitura de arquivo corrompido.

Quando a suíte termina com sucesso, todos os testes são reportados como `[PASS]` e o código de saída retornado ao sistema operacional é `0`.

---

## 6. Solução de Problemas de Inicialização

Caso o programa não abra ao clicar no executável, verifique os seguintes pontos:

1. **Bloqueio do Windows SmartScreen**:
   - Por ser um executável recém-compilado ou transferido sem assinatura digital comercial, o Windows pode exibir uma tela azul avisando "O Windows protegeu o computador".
   - Clique em **Mais informações** e em seguida em **Executar assim mesmo**.
2. **Executável Ausente em `bin\`**:
   - Caso o diretório `bin/` esteja vazio, execute `build.bat` para gerar os binários a partir do código-fonte.
3. **Falta de Privilégios para Criar Diretório em `C:\`**:
   - Se executar `installer\install.bat` sem privilégios suficientes para escrever em `C:\DataVance`, execute o Prompt de Comando como Administrador ou use o programa diretamente na pasta `bin/`.
