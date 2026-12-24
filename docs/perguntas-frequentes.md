# Perguntas Frequentes (FAQ)

Reunimos aqui as dúvidas mais frequentes de pesquisadores, estudantes e professores sobre o funcionamento, licenciamento, citações e capacidades do **DataVance**.

---

### 1. O DataVance possui prazo de validade ou expiração?
**Não.** O DataVance foi compilado em C++ autônomo e nativo para Windows 11, livre de travas de expiração temporal, contadores de dias ou mecanismos de expiração forçada. Ele pode ser executado indefinidamente em sua versão estável.

---

### 2. O programa necessita de conexão com a Internet para funcionar?
**Não.** O DataVance opera **100% offline**. Todas as análises de variância, testes de comparação de médias, regressões, testes não paramétricos, estatística descritiva, multivariada e renderização gráfica são calculadas localmente na memória do seu computador. A conexão à internet só é utilizada caso você opte explicitamente por importar planilhas do Google Sheets ou baixar arquivos de endereços web através do botão `[Importar URL...]` ou se configurar, no **Assistente IA** (opcional), um provedor na nuvem.

---

### 2.1. O Assistente IA envia meus dados para a internet?
**Só se você escolher um provedor na nuvem e autorizar.** O assistente é opcional e vem desligado. Com uma IA local (LM Studio, Ollama, llama.cpp), nada sai do computador. Com uma IA na nuvem, são enviados o texto do relatório, o contexto e a pergunta; a tabela de dados não é enviada. O **Modo Estritamente Local** faz o assistente recusar qualquer servidor externo. A IA não calcula nada: todos os números vêm do DataVance, e os que aparecem no texto sem constar no relatório são listados para conferência.

---

### 3. Como devo citar o DataVance em teses, dissertações e artigos científicos?
Recomendamos a citação no capítulo de Material e Métodos indicando a versão do software e o repositório oficial:

> *"As análises estatísticas de variância (ANOVA) e as comparações múltiplas de médias foram processadas no software DataVance — Statistical Analysis & Intelligence (Versão para Windows 11, C++ 64-bit; https://github.com/LucasCoutoDuarte/DataVance)."*

---

### 4. Por que os resultados de ANOVA do DataVance coincidem exatamente com os do R, SAS e Sisvar?
Porque o DataVance implementa rigorosamente as equações clássicas de partição de somas de quadrados e cálculo de esperanças matemáticas consolidadas na literatura científica (Fisher, 1925; Gomes, 2009; Banzatto & Kronka, 2013). Para as distribuições de probabilidade ($F$, $t$, Qui-quadrado, amplitude estudentizada), são utilizados algoritmos numéricos de alta precisão com ponto flutuante de 64 bits.

---

### 5. O DataVance funciona em computadores com Linux ou macOS?
O DataVance foi desenvolvido nativamente para a API Win32 e subsistema gráfico GDI+ do **Windows 11 e Windows 10 (64 bits)**. Usuários de Linux podem executá-lo através da camada de compatibilidade **Wine** ou **Proton**, embora o suporte técnico prioritário seja voltado ao ambiente Windows nativo. Não há versão nativa para macOS.

---

### 6. Qual a diferença fundamental entre o Teste de Tukey e o Teste de Scott-Knott?
- O **Teste de Tukey** compara todos os pares possíveis de médias baseando-se na amplitude estudentizada. Quando existem muitas médias com valores próximos, é frequente que um tratamento pertença a mais de um grupo estatístico simultaneamente, recebendo letras sobrepostas (como `ab`, `bc`).
- O **Teste de Scott-Knott** utiliza análise de agrupamento hierárquico por máxima verossimilhança. Ele separa os tratamentos em **grupos homogêneos disjuntos**, garantindo que cada tratamento receba **apenas uma letra** (`a`, `b`, `c`), eliminando qualquer ambiguidade de interpretação.

---

### 7. Como garanto que as imagens exportadas atendam às exigências de 300 DPI dos periódicos científicos?
Basta clicar no botão `[PNG 300 DPI]` na aba **Gráficos Visuais** ou utilizar a exportação vetorial em `[SVG (Vetor)]` ou `[PDF]`. O motor gráfico grava a densidade física de 300 DPI diretamente no cabeçalho do arquivo PNG. Ao inserir o arquivo no Word ou enviá-lo ao sistema de submissão do periódico (Elsevier, Springer, SciELO, Embrapa), ele será reconhecido com resolução de publicação.

---

### 8. O DataVance se conecta diretamente a servidores de banco de dados SQL (como MySQL ou PostgreSQL)?
**Não.** O DataVance é um ambiente de processamento de matrizes de dados experimentais em arquivos tabulares (planilhas Excel, CSV, DBF, JSON, etc.). Ele não atua como cliente de rede de SGBD relacionais. Caso seus dados estejam armazenados em um banco SQL, faça a exportação da consulta para CSV ou Excel e importe o arquivo resultante no DataVance.

---

### 9. Qual é o limite de tratamentos ou repetições que o programa suporta?
Não há limitação artificial de linhas ou colunas. A memória é alocada dinamicamente em C++ (64 bits). Ensaios com dezenas de tratamentos e milhares de observações são processados em milissegundos.
