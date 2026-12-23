# Manual de Estatística Descritiva

A **Estatística Descritiva** sintetiza e descreve numericamente o comportamento das variáveis sob estudo, fornecendo a base para a compreensão inicial da estrutura, da dispersão e da forma da distribuição antes de inferências mais complexas.

No **DataVance**, o módulo **Descritiva e Normalidade** calcula instantaneamente um conjunto completo de medidas resumo amostrais através de algoritmos padronizados convergentes com a literatura e softwares estatísticos internacionais (SAS, STATISTICA, R).

---

## 1. Medidas de Tendência Central

As medidas de tendência central identificam o ponto médio ou típico em torno do qual os dados se concentram:

### 1.1. Média Aritmética Amostral ($\bar{X}$)
É o centro de gravidade dos dados, sensível a valores discrepantes (*outliers*):
$$\bar{X} = \frac{\sum_{i=1}^n X_i}{n}$$

### 1.2. Mediana ($Md$)
É o valor central que divide a série ordenada de dados em duas metades com igual número de observações (50% abaixo e 50% acima). Diferente da média, a mediana é **robusta a valores atípicos**:
- Se $n$ for ímpar: $Md = X_{(\frac{n+1}{2})}$
- Se $n$ for par: $Md = \frac{X_{(n/2)} + X_{(n/2 + 1)}}{2}$

### 1.3. Moda ($Mo$)
É o valor numérico que ocorre com maior frequência na amostra. Quando nenhum valor se repete, o DataVance identifica a amostra como amodal.

---

## 2. Medidas de Dispersão e Variabilidade

Quantificam o grau de espalhamento das observações em torno do ponto central:

### 2.1. Amplitude Total ($R$)
Diferença entre o maior e o menor valor observado:
$$R = X_{\max} - X_{\min}$$

### 2.2. Variância Amostral ($s^2$)
Média da soma dos desvios quadráticos em relação à média, corrigida pelos graus de liberdade ($n - 1$, correção de Bessel):
$$s^2 = \frac{\sum_{i=1}^n (X_i - \bar{X})^2}{n - 1}$$

### 2.3. Desvio Padrão Amostral ($s$)
Expressa a variabilidade na mesma unidade de medida da variável original:
$$s = \sqrt{s^2}$$

### 2.4. Erro Padrão da Média ($SE$)
Mede a incerteza associada à estimativa da média populacional com base na amostra de tamanho $n$:
$$SE = \frac{s}{\sqrt{n}}$$

### 2.5. Coeficiente de Variação Amostral ($CV\%$)
Medida adimensional de dispersão relativa expressa em porcentagem, ideal para comparar a variabilidade de variáveis com diferentes unidades ou ordens de grandeza:
$$CV\% = \left( \frac{s}{\bar{X}} \right) \times 100$$

---

## 3. Separatrizes e Intervalo Interquartil

- **Primeiro Quartil ($Q_1$)**: Valor abaixo do qual se encontram 25% das observações (Percentil 25).
- **Terceiro Quartil ($Q_3$)**: Valor abaixo do qual se encontram 75% das observações (Percentil 75).
- **Intervalo Interquartil ($IQR$)**: Diferença entre o terceiro e o primeiro quartil:
  $$IQR = Q_3 - Q_1$$
  O $IQR$ engloba os 50% centrais dos dados e serve de base para a detecção de *outliers*.

---

## 4. Medidas de Forma da Distribuição: Assimetria e Curtose

Permitem comparar a forma da amostra com a distribuição Normal teórica gaussiana:

### 4.1. Coeficiente de Assimetria de Fisher-Pearson ($C_s$)
Avalia o grau de inclinação ou assimetria da curva de distribuição:
$$C_s = \frac{n}{(n - 1)(n - 2)} \sum_{i=1}^n \left( \frac{X_i - \bar{X}}{s} \right)^3$$

- **$C_s \approx 0$**: Distribuição simétrica (semelhante à curva de Gauss).
- **$C_s > 0$ (Assimetria Positiva / À Direita)**: Cauda mais longa à direita da média. Típico de dados de produtividade com poucos produtores muito acima da média ou contagens biológicas.
- **$C_s < 0$ (Assimetria Negativa / À Esquerda)**: Cauda mais longa à esquerda da média.

### 4.2. Coeficiente de Curtose Excessiva ($K_k$)
Avalia o grau de achatamento ou afunilamento da distribuição em relação à Normal (onde a curtose excessiva teórica é igual a zero):
$$K_k = \left[ \frac{n(n + 1)}{(n - 1)(n - 2)(n - 3)} \sum_{i=1}^n \left( \frac{X_i - \bar{X}}{s} \right)^4 \right] - \frac{3(n - 1)^2}{(n - 2)(n - 3)}$$

- **$K_k \approx 0$ (Mesocúrtica)**: Achatamento idêntico à distribuição Normal.
- **$K_k > 0$ (Leptocúrtica)**: Distribuição mais afunilada no centro e com caudas mais pesadas.
- **$K_k < 0$ (Platicúrtica)**: Distribuição mais achatada e dispersa no centro.

---

## 5. Como Executar no DataVance

1. Na aba **Descritiva e Normalidade**, verifique se os dados estão digitados ou importados.
2. Clique no botão `[Estatística Descritiva Completa]`.
3. O relatório estruturado é impresso no painel inferior, pronto para ser copiado ou exportado.
