# Limitações Conhecidas e Escopo Operacional

Em consonância com as regras de integridade e veracidade técnica deste manual, este capítulo documenta de forma transparente os limites de implementação, as restrições operacionais e os recursos que não fazem parte do escopo atual do **DataVance**.

---

## 1. Plataforma e Sistema Operacional

- **Arquitetura Exclusiva de 64 bits**: O software não é compatível com sistemas operacionais Windows de 32 bits legados.
- **Ecossistema Windows**: O programa foi desenvolvido sobre as APIs nativas Win32 e GDI+, não havendo suporte nativo ou binários compilados para Linux ou macOS.
- **Modo Escuro na Barra de Título**: A barra de título escura sincronizada depende da API `DWMWA_USE_IMMERSIVE_DARK_MODE`, suportada a partir do Windows 10 (build 2004) e no Windows 11. Em compilações anteriores do Windows, o interior da janela responderá ao tema, mas a moldura permanecerá na cor padrão do sistema.

---

## 2. Gerenciamento e Importação de Dados

- **Ausência de Conector de Rede SQL (SGBD)**: O DataVance não se conecta a bancos de dados relacionais cliente-servidor (como MySQL, PostgreSQL, Oracle ou SQL Server). O software é projetado para processar arquivos de dados estruturados em disco ou na Área de Transferência.
- **Dependência do Ambiente R para Formatos Proprietários**:
  - A leitura de planilhas Excel (`.xlsx`, `.xls`) e de formatos proprietários de softwares comerciais (SPSS `.sav`, Stata `.dta`, SAS `.sas7bdat` e RData `.rds`) requer que o interpretador `Rscript.exe` (R 4.0+) esteja instalado na máquina.
  - Para ambientes sem o R instalado, o usuário deve utilizar os formatos nativos de alta velocidade (CSV, TSV, PSV, DBF, ARFF, JSON, XML, HTML, DIF e YAML), que não possuem nenhuma dependência externa.
- **Importação via URL**: Requer conexão ativa com a internet e que o arquivo remoto esteja publicamente acessível sem autenticação com senhas complexas ou tokens proprietários de sessão.

---

## 3. Métodos Estatísticos e Delineamentos

- **Experimentos Fatoriais**: A interface gráfica atual suporta a configuração direta de experimentos fatoriais com dois fatores ($A \times B$), tanto em DIC quanto em Blocos ao Acaso. Arranjos com três ou mais fatores ($A \times B \times C$) não estão disponíveis nos controles de entrada da interface atual.
- **Diagnóstico Residual Automatizado**: O programa não inclui rotinas de diagnóstico avançado de pontos de alavanca (*leverage*), distância de Cook ou envelopes simulados para resíduos studentizados. A verificação dos pressupostos deve ser realizada através dos testes formais de normalidade (Shapiro-Wilk) e homogeneidade de variâncias (Bartlett) disponíveis no sistema.
- **Modelos Mistos Complexos (REML/BLUP)**: O DataVance utiliza o método dos mínimos quadrados ordinários (ANOVA clássica de Fisher) para a partição de variância e efeitos fixos. Não realiza estimação por máxima verossimilhança restrita (REML) para componentes de variância aleatória desbalanceados complexos.

---

## 4. Renderização e Exportação Gráfica

- **Tipos de Gráficos Disponíveis**: O módulo de renderização gráfica foca nas três visualizações experimentais mais demandadas em publicações:
  1. Gráficos de barras de médias com erro padrão e letras estatísticas.
  2. Gráficos de dispersão com curva polinomial ajustada e $R^2$.
  3. Gráficos de sedimentação (*Scree Plot*) da Análise de Componentes Principais.
- **Ausência de Biplot Bidimensional**: A Análise de Componentes Principais (ACP) gera o *Scree Plot* no visualizador gráfico e calcula os escores e cargas de todas as variáveis no relatório de texto, mas não desenha o gráfico de dispersão bidimensional tipo *biplot* (CP1 vs. CP2) na interface nesta versão.
- **Superfícies de Resposta em 3D**: O software ajusta equações de regressão polinomial univariadas ($Y = f(X)$) de 1º a 4º grau, não renderizando superfícies tridimensionais de resposta para múltiplos fatores independentes simultâneos ($Y = f(X_1, X_2)$).
