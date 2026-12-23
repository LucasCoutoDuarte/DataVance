#pragma once
// Manual do DataVance (header-only): fonte unica do texto da secao Ajuda e de docs/manual.md.
//
// Marcacao do corpo (subconjunto de Markdown), uma linha por paragrafo:
//   ## subtitulo     - item     1. passo     > nota     **negrito**     linhas com 4 espacos = tabela de dados
// Para atualizar docs/manual.md depois de mudar o texto:  bin\test_runner.exe --manual docs\manual.md

#include <cstdlib>
#include <string>
#include <vector>

namespace datavance {
namespace manual {

// O que faz o botao do topico
enum class Action {
    None,
    Design,      // carrega o exemplo do delineamento `option` e abre a ANOVA
    Data,        // carrega `example` e abre a secao `tab` com a opcao `option` do combo principal
    AfterAnova,  // carrega o exemplo do DBC, roda a ANOVA e abre a secao `tab`
    Go           // so abre a secao `tab`
};

struct Topic {
    const char* id;
    const char* group;
    const char* title;
    const char* keywords;   // sinonimos para a busca
    Action action;
    int tab;                // secao do menu a que o topico pertence (-1 = nenhuma)
    int option;             // delineamento ou item do combo principal (-1 = nenhum)
    const char* example;    // tabela de exemplo (Action::Data)
    const char* body;
};

inline const std::vector<Topic>& topics() {
    static const std::vector<Topic> T = {

// ===================================================================================== Comecar
{ "inicio", "Começar", "Primeiros passos", "tutorial começo início usar programa f5", Action::Design, -1, 0, "", R"M(O DataVance analisa experimentos em três passos: **dados**, **análise** e **resultado**. O exemplo deste tópico é um DIC com 4 tratamentos e 5 repetições; abra-o para acompanhar.

## Passo a passo
1. Em **Dados**, cole a tabela do seu experimento (Ctrl+C no Excel, Ctrl+V aqui) ou abra um arquivo. A primeira linha deve ter os nomes das colunas.
2. Em **Delineamentos e ANOVA**, escolha o delineamento do ensaio e o teste de médias.
3. Clique em **Executar ANOVA** ou tecle **F5**.
4. Leia o relatório de cima para baixo: leitura dos dados, quadro da ANOVA, pressupostos e comparação de médias.
5. Em **Gráficos Visuais**, veja o gráfico de barras com as letras do teste.
6. Exporte o relatório para o Word e o gráfico em PNG, SVG ou PDF.

## Confira sempre a leitura dos dados
O relatório começa com "LEITURA DOS DADOS". Veja ali quais colunas foram usadas como tratamento, bloco e resposta, e quantos níveis cada fator tem. Se algo estiver diferente do seu ensaio, corrija a tabela antes de usar o resultado.

> A tecla F1 abre o tópico do manual que trata da tela em que você está.
)M" },

{ "dados", "Começar", "Como montar a tabela de dados", "planilha colunas formato longo largo nomes cabeçalho vírgula decimal na vazio excel colar", Action::Go, 6, -1, "", R"M(## Formato longo (recomendado)
Uma linha por parcela, uma coluna para cada fator e uma coluna com a resposta:

    Trat    Bloco   Produtividade
    T1      1       52,3
    T1      2       49,8
    T2      1       61,0
    T2      2       58,7

## Nomes de coluna reconhecidos
- **Tratamento:** Trat, Tratamento, Dose, Dosagem, Nível.
- **Bloco e repetição:** Bloco, Rep, Repetição.
- **Quadrado latino:** Linha, Coluna.
- **Fatorial:** A, B e C, ou nomes próprios com texto (Cultivar, Adubo), lidos da esquerda para a direita.
- **Parcela subdividida:** Parcela, Subparcela.
- **Tempo:** Tempo, Dias, Época, Avaliação, Semana, Mês, DAS, DAP, DAE, DAT.
- **Local da análise conjunta:** Local, Ano, Safra, Ambiente, Experimento, Município, Fazenda.

Maiúsculas e acentos não fazem diferença. A resposta pode ter qualquer nome (Produtividade, Altura, Valor).

## Formato largo
Uma coluna por tratamento. No DIC, cada linha é uma repetição; no DBC, cada linha é um bloco.

## Regras
- Vírgula ou ponto decimal: 12,5 e 12.5 são aceitos.
- Parcela sem valor: escreva NA ou deixe vazio.
- Linhas que começam com # são comentários.
- Com várias colunas de resposta, a ANOVA analisa a primeira depois dos fatores e avisa no relatório. Para analisar outra, deixe-a logo depois dos fatores.

## Erro comum
**Fator com números e nome desconhecido.** Uma coluna "Espaçamento" com 20, 40 e 60 parece uma resposta, porque só tem números. Chame-a de Dose, Trat, A ou B. Se quiser tratar números como categorias, escreva-os com texto: E20, E40, E60.
)M" },

{ "importar", "Começar", "Abrir, colar e salvar dados", "importar csv xlsx excel google sheets url arquivo dbf json rio converter exportar", Action::Go, 6, -1, "", R"M(## Formas de entrada (seção Dados)
- **Colar da planilha:** copie as células no Excel ou LibreOffice e clique no botão, ou use Ctrl+V no editor. É o caminho mais simples e não depende de mais nada.
- **Adicionar banco de dados:** abre CSV, TSV, TXT, DBF, JSON, XML, HTML, ARFF, DIF e YAML diretamente. Você pode selecionar vários arquivos de uma vez.
- **Importar URL:** baixa um arquivo da internet ou uma planilha pública do Google Sheets.

## Excel, SPSS, Stata e SAS
A leitura direta de .xlsx, .xls, .ods, .sav, .dta, .sas7bdat e .rds usa o **R** instalado no computador. Sem o R, copie e cole as células ou salve a planilha como CSV.

## Conferir e salvar
- **Verificar dados** relê o editor e mostra um resumo das colunas.
- **Salvar / Exportar** grava o que está no editor em CSV, TSV, JSON, HTML, XML, ARFF, YAML ou TXT.
- **Converter** muda o formato de um arquivo sem abri-lo na análise.
- **Info do Arquivo** mostra formato, tamanho e dimensões.

> O editor não é salvo sozinho ao fechar o programa. Se digitou os dados aqui, use Salvar / Exportar.
)M" },

{ "transformar", "Começar", "Transformar os dados", "transformação raiz log logaritmo arco seno box-cox inversa quadrado percentagem contagem", Action::Go, 6, -1, "", R"M(Transforme quando os resíduos não são normais ou as variâncias são desiguais, e a ANOVA não atende aos pressupostos.

## Qual transformação usar
- **Raiz quadrada:** contagens (insetos, plantas daninhas). Com zeros, use raiz de x + 0,5.
- **Logaritmo:** quando a variação cresce junto com a média. Com zeros, use log de x + 1.
- **Arco seno da raiz de %:** porcentagens vindas de proporção (germinação), sobretudo perto de 0 ou de 100.
- **Inversa, quadrado e inversa da raiz:** quando a seção de Box-Cox as sugerir.

## Deixe o Box-Cox escolher
O relatório da ANOVA traz a seção "TRANSFORMAÇÃO DE BOX-COX", com o lambda e o intervalo de confiança. Se o intervalo contém 1, não é preciso transformar. Ela exige todos os valores maiores que zero e não sai nas parcelas subdivididas.

## Como aplicar
1. Em **Dados**, escolha a transformação e clique em **Aplicar**.
2. Rode a ANOVA de novo.

**Atenção:** a transformação substitui os valores no editor, em **todas** as colunas de resposta. Guarde uma cópia da tabela original.

No artigo, apresente as médias na escala original e diga que o teste foi feito com os dados transformados.
)M" },

// ===================================================================================== Delineamentos
{ "escolher", "Delineamentos e ANOVA", "Qual delineamento escolher", "delineamento escolha dic dbc dql fatorial qual usar", Action::Go, 0, -1, "", R"M(O delineamento da análise tem de ser o que você usou para instalar o ensaio. Ele não se escolhe depois, pelo resultado.

## Pelo modo como as parcelas foram sorteadas
- **Área ou ambiente uniforme, sorteio livre** (casa de vegetação, laboratório): DIC.
- **Um gradiente** (declive, fertilidade, bancada), parcelas agrupadas em blocos: DBC.
- **Dois gradientes cruzados,** número de tratamentos igual ao de linhas e de colunas: DQL.

## Pela estrutura dos tratamentos
- **Um fator** (cultivares, doses): DIC, DBC ou DQL.
- **Dois ou três fatores combinados:** fatorial A x B ou A x B x C.
- **Fatorial mais uma testemunha fora dele:** fatorial + adicional.
- **Um fator em parcelas grandes e outro dentro delas** (irrigação e cultivar): parcelas subdivididas.
- **A mesma parcela medida várias vezes:** parcelas subdivididas no tempo.
- **O mesmo ensaio em vários locais ou anos:** análise conjunta.
- **Uma medida inicial que afeta a resposta** (estande, peso inicial): ANCOVA.

## Erro comum
**Repetição de verdade x amostra.** Dez plantas medidas na mesma parcela não são dez repetições. Use a média da parcela; do contrário o erro fica pequeno demais e aparecem diferenças falsas.
)M" },

{ "dic", "Delineamentos e ANOVA", "DIC - Inteiramente casualizado", "inteiramente casualizado um fator repetições desiguais", Action::Design, 0, 0, "", R"M(## Quando usar
Condições uniformes e tratamentos sorteados livremente entre todas as parcelas.

## Tabela
    Trat    Valor
    T1      35
    T1      19
    T2      40
    T2      35

Também aceita uma coluna por tratamento. O número de repetições pode ser diferente entre tratamentos.

## Como rodar
1. Escolha **DIC - Inteiramente Casualizado**.
2. Escolha o teste de médias e a significância.
3. Tecle F5.

## Como ler
- **Tratamentos com p < 0,05:** pelo menos uma média difere das outras. Veja quais nas letras do teste.
- **ns:** o ensaio não mostrou diferença. Isso não prova que os tratamentos são iguais; confira a menor diferença detectável na seção "TAMANHO DE EFEITO E PODER".

Se os tratamentos forem doses (0, 50, 100), sai também a regressão. Nesse caso prefira a curva ao teste de médias.
)M" },

{ "dbc", "Delineamentos e ANOVA", "DBC - Blocos ao acaso", "blocos casualizados acaso dbc bloco", Action::Design, 0, 1, "", R"M(## Quando usar
Há um gradiente na área e cada bloco, uniforme por dentro, recebe todos os tratamentos uma vez.

## Tabela
    Trat    Bloco   Valor
    T1      1       9,2
    T1      2       13,4
    T2      1       21,1
    T2      2       27,0

Ou uma coluna por tratamento e uma linha por bloco.

## Como rodar
1. Escolha **DBC - Blocos ao Acaso**.
2. Escolha o teste de médias e tecle F5.

## Como ler
- **Tratamentos:** é o efeito que interessa.
- **Blocos significativos:** o controle local funcionou, porque tirou variação do erro.
- **Blocos não significativos:** mantenha-os na análise mesmo assim. O modelo tem de seguir o sorteio que você fez.

## Parcela perdida
Escreva NA no valor. O DataVance estima a parcela e corrige os graus de liberdade (veja "Parcelas perdidas").
)M" },

{ "dql", "Delineamentos e ANOVA", "DQL - Quadrado latino", "quadrado latino linha coluna dql", Action::Design, 0, 2, "", R"M(## Quando usar
Há dois gradientes ao mesmo tempo (por exemplo, declive e direção do vento). O número de linhas, de colunas e de tratamentos é igual, e cada tratamento aparece uma vez em cada linha e em cada coluna.

## Tabela
    Linha   Coluna  Trat    Valor
    1       1       T1      432
    1       2       T2      518
    2       1       T2      724

## Como rodar
1. Escolha **DQL - Quadrado Latino**.
2. Tecle F5.

## Erro comum
**Faltar a coluna Trat.** Sem ela, o DataVance supõe o quadrado cíclico padrão (sem sorteio) e avisa no relatório. Informe sempre o tratamento que estava em cada posição.

Com 3 ou 4 tratamentos sobram poucos graus de liberdade no resíduo. O usual é usar de 5 a 8.
)M" },

{ "fatorial", "Delineamentos e ANOVA", "Fatorial A x B", "fatorial dois fatores interação desdobramento duplo", Action::Design, 0, 3, "", R"M(## Quando usar
Dois fatores estudados juntos, com todas as combinações presentes. Escolha a versão **DIC** ou **Blocos** conforme o sorteio.

## Tabela
    Cultivar  Adubo   Rep     Valor
    C1        Sem     1       44
    C1        Com     1       56
    C2        Sem     1       25
    C2        Com     1       37

Na versão em blocos, use a coluna Bloco no lugar de Rep.

## Como ler: comece pela interação
- **A x B significativa:** o efeito de um fator depende do nível do outro. Ignore as médias gerais e use o **desdobramento** que o relatório traz: A dentro de cada nível de B e B dentro de cada nível de A.
- **A x B não significativa:** os fatores agem de forma independente. Use as médias gerais de A e de B.

Fator com níveis numéricos (doses) recebe regressão, dentro de cada nível do outro fator quando há interação.

## Dados incompletos
O fatorial em DIC aceita repetições desiguais; o fatorial em blocos aceita parcela perdida (NA).
)M" },

{ "triplo", "Delineamentos e ANOVA", "Fatorial A x B x C", "fatorial triplo três fatores interação tripla", Action::Design, 0, 7, "", R"M(## Quando usar
Três fatores com todas as combinações, em DIC ou em blocos.

## Tabela
    Adubo   Dose    Cultivar  Bloco   Valor
    Sem     0       C1        1       20,9
    Sem     0       C2        1       23,0
    Com     0       C1        1       24,3

Os fatores são lidos da esquerda para a direita como A, B e C.

## Como ler
Vá da interação mais alta para a mais baixa:
1. **A x B x C significativa:** compare cada fator dentro de cada combinação dos outros dois.
2. **Só interações duplas significativas:** use o desdobramento de cada dupla.
3. **Nenhuma interação:** use as médias gerais de cada fator.

O relatório já faz os desdobramentos certos para o seu resultado.

> O fatorial triplo exige dados completos; não aceita parcela perdida.
)M" },

{ "adicional", "Delineamentos e ANOVA", "Fatorial com tratamento adicional", "testemunha adicional controle fatorial dunnett", Action::Design, 0, 9, "", R"M(## Quando usar
Um fatorial A x B mais uma testemunha que não faz parte dele. Exemplo: 2 fontes x 3 doses de N, mais uma testemunha sem adubo.

## Tabela
Nas linhas da testemunha, escreva **Testemunha** (ou Adicional, ou Controle) na coluna do primeiro fator:

    Fonte        Dose    Bloco   Valor
    Ureia        50      1       36,7
    Ureia        100     1       42,8
    Testemunha   0       1       25,6

O valor do outro fator nessas linhas é ignorado.

## Como ler
- **Fatorial vs Adicional:** compara a média de todo o fatorial com a da testemunha.
- **Dunnett:** compara cada combinação com a testemunha.
- **A, B e A x B:** lidos como em qualquer fatorial, sem a testemunha.

> A testemunha não entra como dose zero na regressão. São necessárias repetições iguais e nenhuma parcela perdida.
)M" },

{ "subdividida", "Delineamentos e ANOVA", "Parcelas subdivididas", "split-plot subparcela parcela erro a erro b", Action::Design, 0, 5, "", R"M(## Quando usar
Um fator é difícil de aplicar em área pequena (irrigação, preparo do solo) e vai na parcela inteira. O outro é sorteado nas subparcelas, dentro de cada parcela.

## Tabela
    Parcela   Subparcela  Bloco   Valor
    Irrigado  C1          1       86,8
    Irrigado  C2          1       44,0
    Sequeiro  C1          1       83,8

## Como ler
Há dois erros, porque houve dois sorteios:
- **Erro A:** testa o fator da parcela. Tem menos graus de liberdade, então esse fator é avaliado com menos precisão.
- **Erro B:** testa o fator da subparcela e a interação.
- **CV(a) e CV(b):** um para cada erro.

Com interação significativa, a comparação entre parcelas dentro de cada subparcela usa um erro combinado, que o programa calcula.

## Erro comum
**Analisar como fatorial.** Usar um erro só faz o fator da parcela parecer mais preciso do que é.

> Não aceita parcela perdida.
)M" },

{ "tempo", "Delineamentos e ANOVA", "Parcelas no tempo e medidas repetidas", "medidas repetidas tempo dias mauchly esfericidade greenhouse geisser huynh feldt pillai wilks épocas avaliações", Action::Design, 0, 11, "", R"M(## Quando usar
A mesma parcela (planta, vaso, animal) foi medida várias vezes: 0, 15, 30, 45 dias.

## Tabela
    Adubacao  Dias    Bloco   Altura
    Mineral   0       1       8,7
    Mineral   15      1       15,7
    Organico  0       1       9,1

Todas as parcelas precisam ter sido medidas em todos os tempos.

## Como ler
1. **Teste de Mauchly (esfericidade).** Se p >= 0,05, use os p-valores do quadro.
2. **Se o Mauchly rejeitar,** use o p corrigido: Greenhouse-Geisser, ou Huynh-Feldt quando o épsilon passa de 0,75.
3. **Testes multivariados** (Pillai, Wilks) não dependem da esfericidade e servem de confirmação.
4. **Interação Tratamento x Tempo significativa:** os tratamentos evoluem de forma diferente. Veja o desdobramento.
5. **Contrastes no tempo:** linear indica tendência; quadrático indica curva.

Com tempos numéricos sai também a regressão no tempo.

## Gráfico
Em Gráficos Visuais, **Perfis no tempo** mostra uma linha por tratamento com o erro padrão.
)M" },

{ "conjunta", "Delineamentos e ANOVA", "Análise conjunta de locais ou anos", "locais anos safras ambientes conjunta grupos de experimentos genótipo ambiente", Action::Design, 0, 13, "", R"M(## Quando usar
O mesmo ensaio, com os mesmos tratamentos e o mesmo número de blocos, foi repetido em vários locais, anos ou safras.

## Tabela
    Local      Cultivar  Bloco   Produtividade
    Rio Verde  BRS 7280  1       54,5
    Jatai      BRS 7280  1       59,1

## Como ler
1. **Análises individuais:** o resultado de cada local.
2. **Homogeneidade dos resíduos:** a razão entre o maior e o menor QM do resíduo deve ser de até 7. Acima disso, analise os locais separados ou em grupos parecidos.
3. **Locais x Tratamentos significativa:** a melhor cultivar muda com o local. Recomende por local, usando o desdobramento.
4. **Não significativa:** a recomendação pode ser geral.

O quadro considera os locais fixos. Logo abaixo sai o F com **locais aleatórios**, indicado quando eles são uma amostra de uma região maior e a conclusão vale para ela.

> Não aceita parcelas perdidas.
)M" },

{ "ancova", "Delineamentos e ANOVA", "ANCOVA - Análise de covariância", "covariável covariância estande peso inicial médias ajustadas", Action::Design, 0, 15, "", R"M(## Quando usar
Uma medida que não depende do tratamento ajuda a explicar a resposta: estande inicial, peso inicial do animal, fertilidade da parcela. A ANCOVA desconta esse efeito e compara os tratamentos em condição igual.

## Tabela
    Hibrido  Bloco   Estande  Produtividade
    AG 8088  1       46       7778
    AG 8088  2       54       9117
    DKB 390  1       44       8564

A covariável é a primeira coluna numérica depois dos fatores, ou a que tiver nome como Cov, Estande ou Inicial.

## Como ler
1. **Covariável:** significativa indica que valeu a pena usá-la. A eficiência relativa mostra o ganho sobre a análise comum.
2. **Paralelismo das retas:** precisa ser **não** significativo. Se for significativo, o efeito da covariável muda com o tratamento e as médias ajustadas não servem.
3. **Covariável x tratamentos:** se o tratamento afetou a covariável, ajustar por ela pode esconder o próprio efeito dele.
4. **Médias ajustadas:** são as que você compara e publica. As letras são do teste de Tukey.

## Erro comum
**Covariável medida depois do efeito do tratamento.** O estande final pode ter mudado por causa do tratamento; use o inicial.
)M" },

{ "perdidas", "Delineamentos e ANOVA", "Parcelas perdidas", "na faltante perdida desbalanceado vazio parcela morta", Action::None, 0, -1, "", R"M(## Como informar
Mantenha a linha na tabela e escreva **NA** (ou deixe vazio) no valor.

    Trat    Bloco   Valor
    T1      1       9,2
    T1      2       NA

Nunca escreva zero em parcela perdida. Zero é uma medida: diz que a produção foi nula.

## O que o DataVance faz
- **DIC:** ignora a parcela; o tratamento fica com menos repetições.
- **DBC, DQL e fatorial em blocos:** estima o valor por mínimos quadrados, tira 1 grau de liberdade do resíduo por parcela e testa cada efeito com SQ ajustada. As médias também são ajustadas.
- **Fatorial em DIC:** aceita repetições desiguais.
- **ANCOVA:** usa só as parcelas completas.

## Onde não é aceita
Fatorial triplo, fatorial + adicional, parcelas subdivididas (inclusive no tempo) e análise conjunta. O programa avisa. Friedman e Cochran também exigem os blocos completos.

> Com SQ ajustada, a soma das linhas do quadro não fecha com o total. É o esperado.
)M" },

{ "doses", "Delineamentos e ANOVA", "Regressão nos tratamentos (doses)", "dose doses níveis quantitativos linear quadrático desvios regressão anova", Action::Data, 0, 1, R"M(# EXEMPLO doses de N em blocos (dados ficticios)
Dose	Bloco	Produtividade
0	1	3,1
0	2	3,6
0	3	2,7
0	4	3,3
50	1	4,4
50	2	5,1
50	3	4,6
50	4	4,5
100	1	5,9
100	2	5,6
100	3	5,3
100	4	6,1
150	1	5,7
150	2	6,5
150	3	5,9
150	4	6,2
200	1	6,0
200	2	5,9
200	3	5,3
200	4	5,8
)M", R"M(## Quando usar
Os tratamentos são quantidades: doses de adubo, lâminas de água, épocas. O que interessa é a curva de resposta, e não qual dose difere de qual.

## Como fazer
1. Escreva os níveis como **números** na coluna Dose ou Trat (0, 50, 100), sem unidade.
2. Deixe "Regressão" em **Automática** e rode a ANOVA.

## Como ler
A SQ de tratamentos é dividida em efeito linear, quadrático, cúbico e desvios da regressão.
- O modelo indicado é o de **menor grau significativo com desvios não significativos**.
- **Desvios significativos:** a curva ainda não descreve bem os dados.
- **Quadrático:** o relatório traz a dose de máximo (ou de mínimo).

A curva aparece em Gráficos Visuais, tipo **Curva de Regressão**.

## Erros comuns
- **Unidade junto do número.** "50 kg" é lido como texto e a regressão não sai.
- **Extrapolar.** A equação só vale entre a menor e a maior dose testadas.
)M" },

// ===================================================================================== Comparar medias
{ "medias", "Comparar médias", "Testes de médias: qual usar", "tukey scott-knott duncan dunnett snk bonferroni scheffé games-howell waller teste t lsd letras comparação", Action::AfterAnova, 1, 0, "", R"M(O teste sai junto com a ANOVA. Na seção Testes de Médias você troca o teste sem refazer a ANOVA.

## Qual escolher
- **Tukey:** comparar todas as médias entre si. É a escolha mais segura para a maioria dos ensaios.
- **Scott-Knott:** muitos tratamentos (cultivares, progênies). Forma grupos sem letras repetidas.
- **Dunnett:** comparar cada tratamento só com a testemunha. Informe o número dela em "Controle".
- **SNK e Duncan:** acham mais diferenças que o Tukey, com mais risco de diferença falsa.
- **Teste t (LSD):** o mais liberal. Reserve para poucas comparações planejadas, depois de um F significativo.
- **Bonferroni:** poucas comparações planejadas, com controle rígido.
- **Scheffé:** protege qualquer contraste; é o mais conservador.
- **Games-Howell:** DIC com variâncias desiguais.
- **Waller-Duncan:** alternativa bayesiana, que considera o F de tratamentos.

## Como ler as letras
Médias com **pelo menos uma letra igual não diferem** entre si.

    T2   45,2   a
    T3   41,8   ab
    T1   36,4   b

T2 e T1 diferem. T3 não difere de nenhuma das duas.

## Erros comuns
- **Rodar vários testes e ficar com o "melhor".** Escolha o teste antes de ver os dados e cite-o no artigo.
- **Comparar doses com letras.** Para tratamentos quantitativos, use a regressão.
)M" },

{ "contrastes", "Comparar médias", "Contrastes entre grupos de médias", "contraste ortogonal grupos coeficientes scheffé vs", Action::AfterAnova, 1, -1, "", R"M(## Quando usar
Quando a pergunta é sobre grupos: testemunha contra adubados, orgânicos contra minerais.

## Como fazer
1. Rode a ANOVA.
2. Em **Testes de Médias**, escreva um contraste por linha.
3. Clique em **Testar contrastes**.

    Testemunha vs adubados: T1 vs T2 T3 T4
    T2 vs T3 T4
    Linear: -3 -1 1 3

- Antes dos dois pontos vai um nome, que é opcional.
- Os grupos usam nomes ou números dos tratamentos. Se os nomes tiverem espaço, separe por vírgula: BRS 1, BRS 2 vs Local.
- Também pode dar os coeficientes, um por tratamento, com soma zero.

## Como ler
- **Estimativa:** média do primeiro grupo menos média do segundo.
- **p:** para contrastes planejados antes do ensaio.
- **p de Scheffé:** para contrastes que você pensou depois de ver as médias.
- **Ortogonalidade:** com t - 1 contrastes ortogonais, a soma das SQ é igual à SQ de Tratamentos.

> Não se aplica a parcelas subdivididas (há dois resíduos) nem à ANCOVA.
)M" },

{ "planejar", "Comparar médias", "Quantas repetições usar", "poder planejamento tamanho amostra repetições necessárias diferença detectar", Action::AfterAnova, 1, -1, "", R"M(## Quando usar
Antes de instalar um ensaio, para saber quantas repetições detectam a diferença que importa na prática.

## Como fazer
1. Rode a ANOVA de um ensaio parecido, em DIC, DBC ou fatorial. É dele que sai o erro esperado.
2. Em **Testes de Médias**, informe a diferença a detectar, em % da média.
3. Escolha o poder. O usual é 80%.
4. Clique em **Planejar repetições**.

## Como ler
A tabela vai de 2 a 20 repetições e marca o mínimo necessário. **Poder de 80%** quer dizer que, se a diferença existir, 8 em cada 10 ensaios iguais a esse a detectam.

## Dica
Se o número der alto demais, reduza o erro (parcelas mais uniformes, blocos bem feitos) ou aceite detectar só diferenças maiores. Dobrar a precisão exige cerca de quatro vezes mais repetições.
)M" },

// ===================================================================================== Outras analises
{ "regressao", "Outras análises", "Regressão polinomial", "regressão linear quadrática cúbica equação r2 ponto máximo curva", Action::Data, 2, 1, R"M(# EXEMPLO resposta a doses (dados ficticios)
Dose	Produtividade
0	3,1
0	3,4
50	4,6
50	4,9
100	5,7
100	5,9
150	5,9
150	6,3
200	5,8
200	6,0
)M", R"M(## Quando usar
Para descrever Y em função de X: produção pela dose, altura pela idade.

## Tabela
    Dose    Produtividade
    0       3,1
    50      4,6
    100     5,7

A primeira coluna numérica é X e a segunda é Y. Coloque as repetições em linhas separadas.

## Como rodar
1. Em **Regressão e Curvas**, escolha o grau (1º a 4º).
2. Tecle F5.

## Como ler
- **p da regressão:** mostra se a curva explica parte da variação.
- **t de cada coeficiente:** se o do maior grau não for significativo, tente um grau menor.
- **R²:** fração da variação explicada. Sempre sobe com o grau, por isso não serve sozinho para escolher; compare o R² ajustado.
- **Ponto crítico (2º grau):** o X de máximo ou de mínimo.

## Erro comum
**Grau alto demais.** Um polinômio de 4º grau com 5 doses passa por todas as médias e não descreve nada. Fique no menor grau que faz sentido.

> Se o ensaio tem delineamento, prefira a regressão dentro da ANOVA, que usa o erro do experimento.
)M" },

{ "naolinear", "Outras análises", "Regressão não linear e platô", "mitscherlich logístico gompertz platô crescimento aic não linear", Action::Data, 2, 9, R"M(# EXEMPLO crescimento de plantas (dados ficticios)
Dias	Altura
0	4
0	5
10	9
10	11
20	22
20	25
30	46
30	50
40	70
40	73
50	84
50	88
60	91
60	94
70	94
70	96
)M", R"M(## Qual modelo usar
- **Mitscherlich:** resposta a doses que cresce cada vez menos até um teto.
- **Logístico:** crescimento em S simétrico (altura, massa, área foliar).
- **Gompertz:** crescimento em S que acelera cedo e desacelera devagar.
- **Linear-platô e quadrático-platô:** a resposta sobe e depois para. O início do platô é a dose que basta.
- **Comparar todos os modelos (AIC):** ajusta sete modelos e ordena do melhor para o pior.

## Como rodar
1. Monte a tabela com X e Y, como na regressão polinomial.
2. Escolha o modelo e tecle F5. Os valores iniciais são achados pelo programa.

## Como ler
- **Parâmetros:** com erro padrão e p. A interpretação vem escrita no relatório (teto, dose para 95% do máximo, ponto de inflexão, início do platô).
- **AIC:** menor é melhor. Diferença menor que 2 é empate; fique com o modelo mais simples ou com o que faz sentido biológico.

## Se o modelo não ajustar
Os dados podem não ter a forma dele. Um platô, por exemplo, só é aceito se começar dentro das doses testadas.
)M" },

{ "correlacao", "Outras análises", "Correlação e mapa de calor", "correlação pearson spearman matriz mapa de calor heatmap holm fdr", Action::Data, 5, -2, R"M(# EXEMPLO milho: 5 variaveis em 12 parcelas (dados ficticios)
Altura	Diametro	Espigas	Produtividade	Acamamento
171	17,1	10	59,0	2
180	17,8	9	56,7	4
160	15,7	9	53,2	5
198	18,6	10	63,0	5
166	15,3	9	56,9	3
189	19,7	10	58,9	5
165	15,5	8	53,0	4
180	16,0	12	64,8	3
193	20,4	8	62,4	4
170	18,1	10	59,9	1
185	19,4	10	64,4	2
157	15,6	8	52,8	5
)M", R"M(## Duas variáveis
Em **Regressão e Curvas**, o botão **Correlação de Pearson** usa as duas primeiras colunas numéricas.

## Várias variáveis
1. Monte a tabela com uma variável por coluna e uma observação por linha.
2. Em **Análise Multivariada**, escolha o tipo e o ajuste do p.
3. Clique em **Matriz de correlação**. O mapa de calor aparece em Gráficos Visuais.

- **Pearson:** relação em linha reta.
- **Spearman:** relação que só sobe ou só desce, mesmo curva. Resiste melhor a valores extremos e serve para notas.
- **Ajuste de Holm:** use com muitas variáveis. Com 10 variáveis são 45 pares, e uns 2 dariam significativos por acaso.

## Como ler
- **r** vai de -1 a 1. O sinal é a direção e o tamanho é a força.
- **p** pequeno diz que a correlação não é zero; não diz que ela é forte. Olhe o r e o intervalo de confiança.

## Erros comuns
- **Concluir causa.** Duas variáveis podem subir juntas por causa de uma terceira.
- **Misturar tratamentos muito diferentes.** A correlação pode refletir só a diferença entre eles.
)M" },

{ "naoparam", "Outras análises", "Testes não paramétricos", "kruskal-wallis mann-whitney friedman cochran bartlett dunn postos notas", Action::Data, 3, 0, R"M(# EXEMPLO notas de severidade de doenca, 1 a 9 (dados ficticios)
Trat	Nota
Testemunha	8
Testemunha	9
Testemunha	7
Testemunha	8
Testemunha	9
Fungicida A	3
Fungicida A	4
Fungicida A	2
Fungicida A	3
Fungicida A	5
Fungicida B	5
Fungicida B	6
Fungicida B	4
Fungicida B	6
Fungicida B	7
)M", R"M(## Quando usar
A resposta é uma nota ou escala, ou os resíduos não são normais nem depois de transformar.

## Qual teste
- **Mann-Whitney:** 2 grupos independentes.
- **Kruskal-Wallis:** 3 ou mais grupos independentes (equivale ao DIC). Traz as comparações de Dunn.
- **Friedman:** tratamentos em blocos (equivale ao DBC). Exige blocos completos.
- **Cochran Q:** resposta sim ou não (1 ou 0) em blocos.
- **Bartlett:** não compara médias; testa se as variâncias são iguais.

## Tabela
    Trat          Nota
    Testemunha    8
    Fungicida A   3

Para Friedman e Cochran inclua a coluna Bloco.

## Como ler
- **p < 0,05:** pelo menos um grupo difere. Nas comparações de Dunn, use o **p ajustado** para saber qual.
- Estes testes comparam **postos**. No texto, apresente medianas ou postos médios.

## Erro comum
**Trocar de teste até dar significativo.** Decida antes, pelo tipo de dado.
)M" },

{ "descritiva", "Outras análises", "Estatística descritiva e normalidade", "média mediana desvio padrão cv assimetria curtose shapiro-wilk lilliefors kolmogorov normalidade", Action::Data, 4, -1, R"M(# EXEMPLO massa de frutos, em g (dados ficticios)
Massa
152
148
160
155
149
171
158
162
150
157
165
154
)M", R"M(## O que cada botão faz
- **Estatística descritiva:** média, mediana, quartis, variância, desvio padrão, erro padrão, CV, assimetria e curtose de cada coluna.
- **Shapiro-Wilk:** teste de normalidade recomendado. Aceita de 3 a 2000 valores.
- **Lilliefors:** alternativa ao Shapiro-Wilk. Tem menos poder.

## Desvio padrão ou erro padrão?
- **Desvio padrão:** quanto as observações variam entre si.
- **Erro padrão:** quão precisa é a média. É sempre menor.

Diga sempre qual dos dois está no texto e nas barras do gráfico.

## Como ler a normalidade
**p >= 0,05:** não há evidência contra a normalidade. **p < 0,05:** os dados se afastam da normal.

## Erro comum
**Testar os dados brutos de um experimento.** A ANOVA pede normalidade dos **resíduos**. Dados de tratamentos com médias diferentes podem parecer não normais sem que haja problema algum. Use o teste que já vem no relatório da ANOVA.
)M" },

{ "pca", "Outras análises", "Componentes principais (PCA)", "pca acp autovalores scree componentes multivariada cargas escores", Action::Data, 5, 0, R"M(# EXEMPLO milho: 4 variaveis em 12 parcelas (dados ficticios)
Altura	Diametro	Espigas	Produtividade
171	17,1	10	59,0
180	17,8	9	56,7
160	15,7	9	53,2
198	18,6	10	63,0
166	15,3	9	56,9
189	19,7	10	58,9
165	15,5	8	53,0
180	16,0	12	64,8
193	20,4	8	62,4
170	18,1	10	59,9
185	19,4	10	64,4
157	15,6	8	52,8
)M", R"M(## Quando usar
Há muitas variáveis correlacionadas e você quer resumi-las em poucos eixos.

## Como rodar
1. Monte a tabela com uma variável por coluna e uma observação por linha. Linhas com valor ausente ficam de fora.
2. Escolha a matriz:
- **Correlação:** variáveis em unidades diferentes (cm, g, %). É o caso mais comum.
- **Covariância:** todas na mesma unidade e com variação parecida.
3. Tecle F5.

## Como ler
- **Variância explicada:** quanto cada componente resume. Costuma-se ficar com os que somam 70 a 80%, ou com autovalor maior que 1 na matriz de correlação.
- **Cargas:** a ligação de cada variável com o componente. Cargas altas mostram o que o eixo representa.
- **Escores:** a posição de cada observação nos eixos.
- **Scree plot:** em Gráficos Visuais; procure o "cotovelo" da curva.

> A PCA descreve os dados. Ela não testa se tratamentos diferem.
)M" },

{ "ahp", "Outras análises", "AHP (decisão por critérios)", "ahp saaty decisão critérios consistência pesos", Action::Go, 5, -1, "", R"M(O AHP, de Saaty, transforma comparações entre critérios, feitas aos pares, em pesos. Serve para decisões, como escolher uma área ou um fornecedor.

## O que está disponível
O botão **Exemplo de AHP (Saaty)** calcula uma matriz pronta com quatro critérios: Qualidade, Preço, Prazo e Garantia. Nesta versão **ainda não é possível digitar a sua própria matriz**; o botão serve para estudar o método.

## Como ler
- **Vetor de prioridades:** o peso de cada critério. A soma é 1.
- **Razão de consistência (CR):** até 0,10 as comparações são coerentes. Acima disso, deveriam ser revistas.
)M" },

// ===================================================================================== Interpretar
{ "leranova", "Interpretar resultados", "Como ler o quadro da ANOVA", "quadro anova gl sq qm f cv coeficiente de variação resíduo significativo asterisco", Action::Design, -1, 1, "", R"M(## As colunas
- **GL:** graus de liberdade. Para tratamentos, é o número deles menos 1.
- **SQ:** soma de quadrados, a variação atribuída a cada fonte.
- **QM:** SQ dividida pelo GL.
- **F:** QM da fonte dividido pelo QM do resíduo. Perto de 1, não há sinal de efeito.
- **p-valor:** veja o tópico "O que o p-valor diz".

## Os símbolos
- ** : p < 0,01
- * : p entre 0,01 e 0,05
- ns: não significativo, p >= 0,05

## Resíduo e CV
O QM do resíduo é o erro experimental. O **CV%** é esse erro em relação à média, e só faz sentido comparado com ensaios da mesma cultura e da mesma variável. Como ordem de grandeza em campo: até 10% é baixo, de 10 a 20% é médio, de 20 a 30% é alto e acima de 30% é muito alto. Contagens de insetos e plantas daninhas costumam passar disso.

## Depois do quadro
1. Confira os pressupostos.
2. Em fatorial, olhe primeiro a interação.
3. Veja o tamanho das diferenças entre as médias, e não só as letras.
)M" },

{ "pvalor", "Interpretar resultados", "O que o p-valor diz (e o que não diz)", "p-valor significância alfa hipótese erro tipo i não significativo", Action::None, -1, -1, "", R"M(O p-valor é a chance de aparecer uma diferença igual ou maior que a observada **se os tratamentos fossem iguais**. Quanto menor, menos os dados combinam com a ideia de igualdade.

## O que ele não diz
- **Não é** a chance de os tratamentos serem iguais.
- **Não mede** o tamanho do efeito. Com muitas repetições, uma diferença sem importância pode ter p pequeno.
- **p alto não prova igualdade.** Pode ter faltado repetição.
- **0,049 e 0,051 são praticamente a mesma evidência.** O limite de 5% é uma convenção.

## Exemplo
Duas cultivares diferem em 15 kg/ha, em 3850, com p = 0,03. A diferença é significativa, mas representa 0,4% da produção e dificilmente paga a troca de semente.

## O que escrever no artigo
Informe a média, a medida de erro, o teste, o nível de significância e o p. Exemplo: "As médias diferiram pelo teste de Tukey a 5% (F = 5,57; p = 0,008)".

Evite "tendência à significância" e escreva "não foi detectada diferença" em vez de "os tratamentos são iguais".
)M" },

{ "pressupostos", "Interpretar resultados", "Pressupostos da ANOVA", "normalidade homogeneidade bartlett levene resíduos discrepante outlier qq-plot independência", Action::Design, -1, 1, "", R"M(O relatório verifica os pressupostos logo depois do quadro.

## O que é testado
- **Normalidade dos resíduos (Shapiro-Wilk):** p >= 0,05 é o desejado.
- **Variâncias iguais (Bartlett e Levene):** p >= 0,05 é o desejado. O Bartlett é sensível à falta de normalidade; se os dois discordarem, confie no Levene.
- **Valores discrepantes:** resíduo padronizado fora de -3 a +3.

## Os gráficos valem tanto quanto os testes
- **Resíduos x Ajustados:** os pontos devem formar uma faixa sem padrão. Um funil indica variância que cresce com a média.
- **QQ-plot:** os pontos devem seguir a reta.

## Se falhar
1. Procure erro de digitação nos valores discrepantes. Só retire um valor se houver motivo técnico, e informe isso no trabalho.
2. Veja a sugestão de Box-Cox, transforme e rode de novo.
3. Se só as variâncias forem desiguais no DIC, compare as médias com o Games-Howell.
4. Se nada resolver, use um teste não paramétrico.

**A independência nenhum teste garante.** Ela vem do sorteio das parcelas.
)M" },

{ "efeito", "Interpretar resultados", "Tamanho de efeito e poder", "eta ômega cohen poder tamanho efeito diferença detectável", Action::Design, -1, 1, "", R"M(A seção "TAMANHO DE EFEITO E PODER" sai em toda ANOVA e responde quanto o tratamento importa.

- **Eta²:** fração da variação total que o efeito explica.
- **Eta² parcial:** a mesma ideia, contra o erro que testa o efeito. É o que o SPSS informa.
- **Ômega² parcial:** corrige o exagero do eta² em ensaios pequenos. É o melhor para publicar.
- **f de Cohen:** 0,10 é pequeno, 0,25 é médio e 0,40 é grande. Esses limites vieram das ciências do comportamento; em ensaios agrícolas, valores altos são comuns.
- **Poder observado:** só repete o p-valor em outra escala. Não o use para justificar um resultado não significativo.

## A frase mais útil
No fim da seção sai a **menor diferença detectável** com 80% de poder, em valor e em % da média. Se ela for de 25% e você esperava 10%, o ensaio não tinha como mostrar o efeito. Para o próximo, veja "Quantas repetições usar".
)M" },

// ===================================================================================== Graficos e exportacao
{ "graficos", "Gráficos e exportação", "Gráficos", "gráfico barras erro padrão cores png svg pdf dpi título eixo", Action::AfterAnova, 7, 0, "", R"M(O gráfico usa a última análise feita. Rode a análise e abra **Gráficos Visuais**.

## Tipos
- **Barras de médias:** com as letras do teste (depois da ANOVA).
- **Curva de regressão:** depois da regressão ou de uma ANOVA com doses.
- **Scree plot:** depois da PCA.
- **Resíduos x Ajustados e QQ-plot:** pressupostos da ANOVA.
- **Perfis no tempo:** depois das parcelas subdivididas no tempo.
- **Mapa de calor:** depois da matriz de correlação.

## Opções do gráfico de barras
- **Barra de erro:** erro padrão, desvio padrão, intervalo de 95% ou nenhuma. Diga na legenda qual usou.
- **Ordem, cores e rótulos:** escala de cinza ou branco e preto para revistas impressas.
- **Título:** apague-o se a revista pedir a legenda fora da figura.

## Formato para publicar
- **SVG ou PDF:** vetoriais, não perdem qualidade. São a melhor escolha quando a revista aceita.
- **PNG 300 DPI:** para Word e para a maioria das submissões.
- **JPEG:** só se for exigido.
- **Copiar Imagem:** cola direto no Word ou no PowerPoint.
)M" },

{ "exportar", "Gráficos e exportação", "Levar o relatório para o Word", "word docx html txt copiar exportar relatório tabela", Action::AfterAnova, 0, -2, "", R"M(Os botões ficam acima do relatório.

- **Exportar Word:** cria um .docx com os quadros já em tabelas do Word, vírgula decimal e margens da ABNT. O programa pergunta se você quer incluir o gráfico escolhido em Gráficos Visuais.
- **Copiar Relatório:** copia o texto. Ao colar no Word, use a fonte **Consolas**; em outra fonte as colunas desalinham.
- **Salvar TXT** e **Exportar HTML:** para guardar ou abrir no navegador.
- **Limpar:** apaga o relatório da tela.

> Uma nova ANOVA substitui o relatório na tela. Exporte antes de rodar a próxima variável.

## Como citar o DataVance
"As análises foram feitas no programa DataVance (DUARTE, 2026), disponível em https://github.com/LucasCoutoDuarte/DataVance."

Na lista de referências:

DUARTE, L. C. **DataVance**: software de estatística experimental para Windows. 2026. Disponível em: https://github.com/LucasCoutoDuarte/DataVance.
)M" },

// ===================================================================================== Planejar o ensaio
{ "croqui", "Planejar o ensaio", "Croqui e sorteio", "croqui sorteio aleatorização casualização caderno de campo semente parcelas", Action::Go, 8, -1, "", R"M(## Para que serve
Sorteia os tratamentos nas parcelas **antes** da instalação e monta o desenho da área e o caderno de campo.

## Como fazer
1. Escolha o delineamento.
2. Escreva os tratamentos separados por ponto e vírgula. O nome do fator vem antes dos dois pontos:

    Cultivar: BRS 1; BRS 2; IAC 3; Local

Se escrever só um número (5), saem T1 a T5.
3. Informe as repetições ou os blocos e clique em **Sortear croqui**.

## O que sai
- O desenho da área, com o número e o tratamento de cada parcela.
- O caderno de campo, com a coluna de valores em branco.
- O comando do R que repete o mesmo sorteio.

**Enviar caderno para Dados** leva a planilha para o editor, já com o delineamento escolhido na ANOVA. Depois da colheita, basta digitar os valores e teclar F5.

> Anote a **semente** no seu protocolo: a mesma semente gera sempre o mesmo croqui.
)M" },

// ===================================================================================== Apoio
{ "problemas", "Apoio", "Problemas comuns", "erro não funciona falta coluna mensagem problema ajuda", Action::None, -1, -1, "", R"M(## "Falta a coluna ..."
O programa não achou o fator. Confira se a primeira linha tem os nomes e se eles estão na lista de "Como montar a tabela de dados".

## "Nenhuma coluna numérica de resposta foi encontrada"
Algum valor da resposta foi lido como texto. Procure unidades ("12 kg"), letras, espaços ou dois separadores no mesmo número. Para parcela sem valor, use NA.

## O número de tratamentos está errado
O mesmo tratamento foi escrito de formas diferentes: "T1" e "t1", ou "Mineral" e "Minerais". Veja os níveis em LEITURA DOS DADOS.

## A ANOVA analisou a coluna errada
Ela usa a primeira coluna numérica depois dos fatores. Mude a ordem das colunas.

## A regressão não saiu na ANOVA
Os níveis precisam ser só números e a opção "Regressão" deve estar em Automática.

## O gráfico está vazio ou é de outra análise
Rode a análise correspondente e escolha o tipo certo em Gráficos Visuais.

## O arquivo do Excel não abre
A leitura direta de .xlsx precisa do R. Copie e cole as células ou salve como CSV. Feche o arquivo no Excel se aparecer "bloqueado".

## Os resultados são diferentes dos de outro programa
Compare antes o delineamento, a transformação e as parcelas perdidas. Em dados desbalanceados, o tipo de soma de quadrados também muda o resultado: o DataVance usa o tipo II.

## O Windows avisou que o programa é desconhecido
O executável não tem assinatura digital paga. Se você o baixou do repositório oficial ou o compilou, clique em "Mais informações" e em "Executar assim mesmo".
)M" },

{ "limites", "Apoio", "O que o DataVance não faz", "limitações limites não faz reml blup ammi gge biplot", Action::None, -1, -1, "", R"M(Nesta versão não há:
- Modelos mistos (REML/BLUP) e componentes de variância.
- Parâmetros genéticos, divergência, análise de trilha e estabilidade (AMMI, GGE).
- Látice e blocos aumentados.
- Parcelas subdivididas com parcela perdida.
- ANCOVA em fatorial ou em parcelas subdivididas.
- Biplot da PCA e agrupamento (dendrograma).
- Superfície de resposta e regressão múltipla.
- Modelos para contagem ou proporção (GLM: Poisson, binomial).

Para esses casos, use o R ou outro programa.

O DataVance roda em Windows 10 e 11 de 64 bits. Ele funciona sem internet, exceto para importar dados de um endereço da web.
)M" },

{ "atalhos", "Apoio", "Atalhos do teclado", "atalho tecla f1 f5 ctrl", Action::None, -1, -1, "", R"M(- **F5:** executa a análise da seção aberta.
- **F1:** abre o manual no tópico da tela atual.
- **Esc:** limpa a busca do manual.
- **Ctrl+A:** seleciona toda a tabela no editor ou todo o relatório.
- **Ctrl+C e Ctrl+V:** copiam e colam, inclusive de e para o Excel.
- **Botão direito no gráfico:** menu para copiar ou salvar a imagem.
- **Setas para cima e para baixo:** mudam de tópico quando o índice do manual está selecionado.
)M" },

{ "glossario", "Apoio", "Glossário", "termos definição significado conceitos", Action::None, -1, -1, "", R"M(- **Alfa:** risco aceito de apontar uma diferença que não existe. O usual é 5%.
- **Bloco:** grupo de parcelas parecidas que recebe todos os tratamentos.
- **Casualização:** sorteio dos tratamentos nas parcelas.
- **Contraste:** comparação entre médias ou grupos de médias, com coeficientes de soma zero.
- **Covariável:** medida auxiliar usada para corrigir a resposta.
- **CV%:** desvio padrão do resíduo em % da média.
- **Desdobramento:** estudo de um fator dentro de cada nível de outro.
- **DMS:** diferença mínima significativa; a menor diferença que o teste aponta.
- **Erro padrão:** medida da precisão de uma média.
- **Erro tipo I:** apontar uma diferença que não existe.
- **Erro tipo II:** não detectar uma diferença que existe.
- **Esfericidade:** condição sobre as medidas repetidas no tempo, testada por Mauchly.
- **Fator:** o que se varia de propósito (cultivar, dose). Os valores dele são os níveis.
- **GL:** graus de liberdade.
- **Interação:** quando o efeito de um fator depende do nível do outro.
- **IC 95%:** intervalo de confiança; a faixa de valores compatíveis com os dados.
- **Parcela:** unidade que recebe um tratamento.
- **Poder:** chance de detectar uma diferença que existe.
- **Repetição:** parcelas diferentes com o mesmo tratamento.
- **Resíduo:** o que o modelo não explica; observado menos ajustado.
- **Testemunha:** tratamento de referência.
)M" },

{ "sobre", "Apoio", "Sobre o DataVance", "versão licença autor mit créditos validação", Action::None, -1, -1, "", R"M(**DataVance** é um programa de estatística experimental para Windows, com interface e relatórios em português.

- **Autor:** Lucas Couto Duarte
- **Licença:** MIT. O uso é livre, inclusive comercial, desde que o aviso de autoria seja mantido.
- **Código-fonte:** https://github.com/LucasCoutoDuarte/DataVance

## Validação
Os cálculos foram conferidos com o R 4.6.2: ANOVAs, testes de médias, regressões, ANCOVA, medidas repetidas, correlações e testes não paramétricos. Uma suíte de testes automáticos repete a conferência a cada nova versão.

## Garantia
O programa é fornecido sem garantias, como diz a licença. Quem assina o trabalho é você: confira a leitura dos dados e avalie se o resultado faz sentido.

## Encontrou um erro?
Abra uma *issue* no GitHub com os dados, o que você fez e o que esperava ver.
)M" },

    };
    return T;
}

inline int find_topic(const std::string& id) {
    const auto& T = topics();
    for (size_t i = 0; i < T.size(); ++i) if (id == T[i].id) return (int)i;
    return -1;
}

// Topico para a tecla F1: secao do menu + item do combo principal
inline int topic_for_screen(int tab, int option) {
    static const char* design[16] = { "dic", "dbc", "dql", "fatorial", "fatorial", "subdividida", "triplo", "triplo", "adicional", "adicional",
                                      "tempo", "tempo", "conjunta", "conjunta", "ancova", "ancova" };
    switch (tab) {
        case 0: return find_topic(option >= 0 && option < 16 ? design[option] : "escolher");
        case 1: return find_topic("medias");
        case 2: return find_topic(option >= 4 ? "naolinear" : "regressao");
        case 3: return find_topic("naoparam");
        case 4: return find_topic("descritiva");
        case 5: return find_topic(option == 6 ? "correlacao" : "pca");
        case 6: return find_topic("dados");
        case 7: return find_topic("graficos");
        case 8: return find_topic("croqui");
        default: return find_topic("inicio");
    }
}

// Minuscula sem acento, um caractere para um caractere (a posicao no texto nao muda)
inline wchar_t fold(wchar_t c) {
    if (c >= L'A' && c <= L'Z') return (wchar_t)(c + 32);
    if (c >= 0xC0 && c <= 0xDE && c != 0xD7) c = (wchar_t)(c + 32);
    if (c >= 0xE0 && c <= 0xE5) return L'a';
    if (c == 0xE7) return L'c';
    if (c >= 0xE8 && c <= 0xEB) return L'e';
    if (c >= 0xEC && c <= 0xEF) return L'i';
    if (c == 0xF1) return L'n';
    if (c >= 0xF2 && c <= 0xF6) return L'o';
    if (c >= 0xF9 && c <= 0xFC) return L'u';
    return c;
}
inline std::wstring fold(std::wstring s) { for (auto& c : s) c = fold(c); return s; }

inline std::wstring widen(const std::string& s) {      // UTF-8 (BMP)
    std::wstring o;
    for (size_t i = 0; i < s.size();) {
        unsigned char c = (unsigned char)s[i];
        if (c < 0x80) { o += (wchar_t)c; i += 1; }
        else if (c < 0xE0 && i + 1 < s.size()) { o += (wchar_t)(((c & 0x1F) << 6) | (s[i + 1] & 0x3F)); i += 2; }
        else if (i + 2 < s.size()) { o += (wchar_t)(((c & 0x0F) << 12) | ((s[i + 1] & 0x3F) << 6) | (s[i + 2] & 0x3F)); i += 3; }
        else ++i;
    }
    return o;
}

inline std::vector<std::wstring> search_words(const std::wstring& query) {
    std::vector<std::wstring> w;
    std::wstring cur;
    for (wchar_t c : fold(query)) {
        if (c == L' ' || c == L'\t') { if (!cur.empty()) w.push_back(cur); cur.clear(); }
        else cur += c;
    }
    if (!cur.empty()) w.push_back(cur);
    return w;
}

// Topicos que contem todas as palavras. `best` recebe o melhor (palavra no titulo > nas palavras-chave > no texto)
inline std::vector<int> search(const std::wstring& query, int* best = nullptr) {
    std::vector<int> out;
    auto words = search_words(query);
    int best_score = -1;
    if (best) *best = -1;
    const auto& T = topics();
    for (size_t i = 0; i < T.size(); ++i) {
        std::wstring title = fold(widen(T[i].title)), keys = fold(widen(T[i].keywords)), body = fold(widen(T[i].body));
        int score = 0;
        bool all = true;
        for (const auto& w : words) {
            if (title.find(w) != std::wstring::npos) score += 100;
            else if (keys.find(w) != std::wstring::npos) score += 10;
            else if (body.find(w) != std::wstring::npos) score += 1;
            else { all = false; break; }
        }
        if (!all) continue;
        out.push_back((int)i);
        if (score > best_score) { best_score = score; if (best) *best = (int)i; }
    }
    return out;
}

inline std::vector<std::string> lines(const std::string& s) {
    std::vector<std::string> v;
    size_t a = 0;
    while (a <= s.size()) {
        size_t b = s.find('\n', a);
        if (b == std::string::npos) b = s.size();
        std::string l = s.substr(a, b - a);
        if (!l.empty() && l.back() == '\r') l.pop_back();
        v.push_back(l);
        a = b + 1;
    }
    while (!v.empty() && v.back().empty()) v.pop_back();
    return v;
}

struct RtfColors { int text[3], muted[3], accent[3]; };

// Texto do topico em RTF para o controle RichEdit
inline std::string to_rtf(const Topic& t, const RtfColors& c) {
    auto esc = [](const std::string& s) {
        std::string o;
        for (wchar_t ch : widen(s)) {
            if (ch == L'\\' || ch == L'{' || ch == L'}') { o += '\\'; o += (char)ch; }
            else if (ch < 0x80) o += (char)ch;
            else o += "\\u" + std::to_string((int)(short)ch) + "?";
        }
        return o;
    };
    // **negrito** e *italico*; asteriscos soltos (simbolos de significancia) ficam como estao
    auto inl = [&](const std::string& s) {
        std::string o;
        for (size_t i = 0; i < s.size();) {
            bool two = s.compare(i, 2, "**") == 0;
            if (s[i] == '*') {
                std::string mark = two ? "**" : "*";
                size_t a = i + mark.size(), e = s.find(mark, a);
                if (a < s.size() && s[a] != ' ' && e != std::string::npos && e > a && s[e - 1] != ' ') {
                    o += (two ? "{\\b " : "{\\i ") + esc(s.substr(a, e - a)) + "}";
                    i = e + mark.size();
                    continue;
                }
                o += mark;
                i += mark.size();
                continue;
            }
            size_t n = s.find('*', i);
            if (n == std::string::npos) n = s.size();
            o += esc(s.substr(i, n - i));
            i = n;
        }
        return o;
    };
    auto col = [](const int* v) { return "\\red" + std::to_string(v[0]) + "\\green" + std::to_string(v[1]) + "\\blue" + std::to_string(v[2]) + ";"; };
    std::string r = "{\\rtf1\\ansi\\ansicpg1252\\deff0{\\fonttbl{\\f0\\fnil Segoe UI;}{\\f1\\fmodern Consolas;}}{\\colortbl ;" +
                    col(c.text) + col(c.muted) + col(c.accent) + "}\n";
    r += "\\pard\\sb80\\sa40\\f0\\fs18\\cf2 " + esc(t.group) + "\\par\n";
    r += "\\pard\\sa160\\b\\fs34\\cf3 " + esc(t.title) + "\\b0\\par\n";
    auto L = lines(t.body);
    for (size_t i = 0; i < L.size(); ++i) {
        const std::string& s = L[i];
        if (s.empty()) continue;
        if (s.rfind("## ", 0) == 0) {
            r += "\\pard\\keepn\\sb200\\sa80\\b\\fs24\\cf3 " + esc(s.substr(3)) + "\\b0\\par\n";
        } else if (s.rfind("    ", 0) == 0) {
            bool last = i + 1 >= L.size() || L[i + 1].rfind("    ", 0) != 0;
            r += std::string("\\pard\\li240\\ri240\\sa") + (last ? "140" : "0") + "\\f1\\fs19\\cf1 " + esc(s.substr(4)) + "\\f0\\par\n";
        } else if (s.rfind("- ", 0) == 0) {
            r += "\\pard\\fi-220\\li440\\ri120\\sa70\\tx440\\fs21\\cf1 \\u8226?\\tab " + inl(s.substr(2)) + "\\par\n";
        } else if (s.size() > 2 && s[0] >= '1' && s[0] <= '9' && s[1] == '.') {
            r += "\\pard\\fi-300\\li520\\ri120\\sa70\\tx520\\fs21\\cf1 " + s.substr(0, 2) + "\\tab " + inl(s.substr(3)) + "\\par\n";
        } else if (s.rfind("> ", 0) == 0) {
            r += "\\pard\\li240\\ri120\\sb100\\sa120\\fs21\\cf3 " + inl(s.substr(2)) + "\\par\n";
        } else {
            r += "\\pard\\ri120\\sa110\\fs21\\cf1 " + inl(s) + "\\par\n";
        }
    }
    return r + "}";
}

// Manual inteiro em Markdown (docs/manual.md)
inline std::string to_markdown() {
    const auto& T = topics();
    std::string o = "# Manual do DataVance\n\n"
                    "Este é o mesmo texto da seção **Manual e ajuda** do programa (tecla F1), que tem também busca e exemplos prontos para abrir.\n\n"
                    "<!-- Gerado de src/data/manual.h por: bin\\test_runner.exe --manual docs\\manual.md. Não edite aqui. -->\n\n## Índice\n";
    std::string g;
    for (const auto& t : T) {
        if (g != t.group) { g = t.group; o += "\n**" + g + "**\n\n"; }
        o += std::string("- [") + t.title + "](#" + t.id + ")\n";
    }
    g.clear();
    for (const auto& t : T) {
        if (g != t.group) { g = t.group; o += "\n---\n\n## " + g + "\n"; }
        o += std::string("\n<a id=\"") + t.id + "\"></a>\n\n### " + t.title + "\n\n";
        auto L = lines(t.body);
        bool code = false;
        for (size_t i = 0; i < L.size(); ++i) {
            std::string s = L[i];
            bool is_code = s.rfind("    ", 0) == 0;
            if (is_code != code) {                                    // bloco cercado: nao depende da indentacao da lista
                if (is_code && !o.empty() && o.substr(o.size() - 2) != "\n\n") o += "\n";
                o += "```\n";
                code = is_code;
                if (!is_code && !s.empty()) o += "\n";
            }
            if (is_code) { o += s.substr(4) + "\n"; continue; }
            if (s.rfind("## ", 0) == 0) { o += "#### " + s.substr(3) + "\n\n"; continue; }
            if (s == "- ** : p < 0,01") s = "- `**`: p < 0,01";
            if (s == "- * : p entre 0,01 e 0,05") s = "- `*`: p entre 0,01 e 0,05";
            o += s + "\n";
        }
        if (code) o += "```\n";
    }
    return o;
}

} // namespace manual
} // namespace datavance
