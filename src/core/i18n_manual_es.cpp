// Manual of DataVance in Spanish. Same topics, ids and order as i18n_manual_pt.cpp (checked by the tests).
#include "../data/manual.h"

namespace datavance {
namespace manual {

const std::vector<Topic>& topics_es() {
    static const std::vector<Topic> T = {

{ "inicio", "Comenzar", "Primeros pasos", "tutorial comienzo inicio usar programa f5", Action::Design, -1, 0, "", R"M(DataVance analiza experimentos en tres pasos: **datos**, **análisis** y **resultado**. El ejemplo de este tema es un DCA con 4 tratamientos y 5 repeticiones; ábralo para seguir la explicación.

## Paso a paso
1. En **Datos**, pegue la tabla de su experimento (Ctrl+C en Excel, Ctrl+V aquí) o abra un archivo. La primera fila debe tener los nombres de las columnas.
2. En **Diseños y ANOVA**, elija el diseño del ensayo y la prueba de medias.
3. Haga clic en **Ejecutar ANOVA** o pulse **F5**.
4. Lea el informe de arriba hacia abajo: lectura de los datos, cuadro del ANOVA, supuestos y comparación de medias.
5. En **Gráficos**, vea el gráfico de barras con las letras de la prueba.
6. Exporte el informe a Word y el gráfico en PNG, SVG o PDF.

## Verifique siempre la lectura de los datos
El informe comienza con "LECTURA DE LOS DATOS". Vea allí qué columnas se usaron como tratamiento, bloque y respuesta, y cuántos niveles tiene cada factor. Si algo es diferente de su ensayo, corrija la tabla antes de usar el resultado.

> La tecla F1 abre el tema del manual que trata de la pantalla en la que está.

> El idioma del programa (portugués, inglés o español) se cambia en el selector de la esquina superior derecha, sin reiniciar.
)M" },

{ "dados", "Comenzar", "Cómo armar la tabla de datos", "planilla hoja columnas formato largo ancho nombres encabezado coma decimal na vacío excel pegar", Action::Go, 6, -1, "", R"M(## Formato largo (recomendado)
Una fila por parcela, una columna para cada factor y una columna con la respuesta:

    Trat    Bloque  Rendimiento
    T1      1       52,3
    T1      2       49,8
    T2      1       61,0
    T2      2       58,7

## Nombres de columna reconocidos
- **Tratamiento:** Trat, Tratamiento, Dosis, Nivel.
- **Bloque y repetición:** Bloque, Rep, Repetición.
- **Cuadrado latino:** Fila, Columna.
- **Factorial:** A, B y C, o nombres propios cuando la columna tiene texto (Cultivar, Abono), leídos de izquierda a derecha.
- **Parcela dividida:** Parcela, Subparcela.
- **Tiempo:** Tiempo, Día, Días, Época, Evaluación, Semana, Mes.
- **Localidad del análisis conjunto:** Localidad, Sitio, Año, Campaña, Zafra, Ambiente, Experimento, Municipio.

Los nombres en portugués y en inglés (Bloco, Block, Treat, Dose y otros) también funcionan, en cualquier idioma de la interfaz. Las mayúsculas y los acentos no hacen diferencia. La respuesta puede tener cualquier nombre (Rendimiento, Altura, Valor).

## Formato ancho
Una columna por tratamiento. En el DCA, cada fila es una repetición; en el DBCA, cada fila es un bloque.

## Reglas
- Coma o punto decimal: se aceptan 12,5 y 12.5.
- Parcela sin valor: escriba NA o déjela vacía.
- Las líneas que comienzan con # son comentarios.
- Con varias columnas de respuesta, el ANOVA analiza la primera después de los factores y lo avisa en el informe. Para analizar otra, colóquela justo después de los factores.

## Error común
**Factor con números y nombre desconocido.** Una columna "Espaciamiento" con 20, 40 y 60 parece una respuesta, porque solo tiene números. Llámela Dosis, Trat, A o B. Si quiere tratar números como categorías, escríbalos con texto: E20, E40, E60.
)M" },

{ "importar", "Comenzar", "Abrir, pegar y guardar datos", "importar csv xlsx excel google sheets url archivo dbf json rio convertir exportar", Action::Go, 6, -1, "", R"M(## Formas de entrada (sección Datos)
- **Pegar de planilla:** copie las celdas en Excel o LibreOffice y haga clic en el botón, o use Ctrl+V en el editor. Es el camino más simple y no depende de nada más.
- **Agregar base de datos:** abre CSV, TSV, TXT, DBF, JSON, XML, HTML, ARFF, DIF y YAML directamente. Puede seleccionar varios archivos a la vez.
- **Importar URL:** descarga un archivo de internet o una hoja pública de Google Sheets.

## Excel, SPSS, Stata y SAS
La lectura directa de .xlsx, .xls, .ods, .sav, .dta, .sas7bdat y .rds usa el **R** instalado en la computadora. Sin R, copie y pegue las celdas o guarde la planilla como CSV.

## Verificar y guardar
- **Verificar datos** vuelve a leer el editor y muestra un resumen de las columnas.
- **Guardar/Exportar** graba lo que está en el editor en CSV, TSV, JSON, HTML, XML, ARFF, YAML o TXT.
- **Convertir** cambia el formato de un archivo sin abrirlo en el análisis.
- **Info del archivo** muestra formato, tamaño y dimensiones.

> El editor no se guarda solo al cerrar el programa. Si escribió los datos aquí, use Guardar/Exportar.
)M" },

{ "transformar", "Comenzar", "Transformar los datos", "transformación raíz log logaritmo arcoseno box-cox inversa cuadrado porcentaje conteo", Action::Go, 6, -1, "", R"M(Transforme cuando los residuos no son normales o las varianzas son desiguales, y el ANOVA no cumple los supuestos.

## Qué transformación usar
- **Raíz cuadrada:** conteos (insectos, malezas). Con ceros, use raíz de x + 0,5.
- **Logaritmo:** cuando la variación crece junto con la media. Con ceros, use log de x + 1.
- **Arcoseno de la raíz de %:** porcentajes que vienen de proporciones (germinación), sobre todo cerca de 0 o de 100.
- **Inversa, cuadrado e inversa de la raíz:** cuando la sección de Box-Cox las sugiera.

## Deje que Box-Cox elija
El informe del ANOVA trae la sección "TRANSFORMACIÓN DE BOX-COX", con lambda y su intervalo de confianza. Si el intervalo contiene 1, no hace falta transformar. Exige que todos los valores sean mayores que cero y no sale en las parcelas divididas.

## Cómo aplicarla
1. En **Datos**, elija la transformación y haga clic en **Aplicar**.
2. Ejecute el ANOVA de nuevo.

**Atención:** la transformación reemplaza los valores en el editor, en **todas** las columnas de respuesta. Guarde una copia de la tabla original.

En el artículo, presente las medias en la escala original y diga que la prueba se hizo con los datos transformados.
)M" },

{ "escolher", "Diseños y ANOVA", "Qué diseño elegir", "diseño elección dca dbca dcl factorial cuál usar", Action::Go, 0, -1, "", R"M(El diseño del análisis tiene que ser el que usó para instalar el ensayo. No se elige después, por el resultado.

## Por la forma en que se sortearon las parcelas
- **Área o ambiente uniforme, sorteo libre** (invernadero, laboratorio): DCA.
- **Un gradiente** (pendiente, fertilidad, mesada), parcelas agrupadas en bloques: DBCA.
- **Dos gradientes cruzados,** con igual número de tratamientos, filas y columnas: DCL.

## Por la estructura de los tratamientos
- **Un factor** (cultivares, dosis): DCA, DBCA o DCL.
- **Dos o tres factores combinados:** factorial A x B o A x B x C.
- **Factorial más un testigo fuera de él:** factorial + adicional.
- **Un factor en parcelas grandes y otro dentro de ellas** (riego y cultivar): parcelas divididas.
- **La misma parcela medida varias veces:** parcelas divididas en el tiempo.
- **El mismo ensayo en varias localidades o años:** análisis conjunto.
- **Una medida inicial que afecta la respuesta** (densidad, peso inicial): ANCOVA.

## Error común
**Repetición verdadera o muestra.** Diez plantas medidas en la misma parcela no son diez repeticiones. Use la media de la parcela; de lo contrario el error queda demasiado pequeño y aparecen diferencias falsas.
)M" },

{ "dic", "Diseños y ANOVA", "DCA - Completamente al azar", "completamente al azar un factor repeticiones desiguales dca dic", Action::Design, 0, 0, "", R"M(## Cuándo usarlo
Condiciones uniformes y tratamientos sorteados libremente entre todas las parcelas.

## Tabla
    Trat    Valor
    T1      35
    T1      19
    T2      40
    T2      35

También acepta una columna por tratamiento. El número de repeticiones puede ser diferente entre tratamientos.

## Cómo ejecutarlo
1. Elija **DCA - Completamente al Azar**.
2. Elija la prueba de medias y la significancia.
3. Pulse F5.

## Cómo leerlo
- **Tratamientos con p < 0,05:** al menos una media difiere de las otras. Vea cuáles en las letras de la prueba.
- **ns:** el ensayo no mostró diferencia. Eso no prueba que los tratamientos sean iguales; vea la menor diferencia detectable en la sección "TAMAÑO DEL EFECTO Y PODER".

Si los tratamientos son dosis (0, 50, 100), sale también la regresión. En ese caso prefiera la curva a la prueba de medias.
)M" },

{ "dbc", "Diseños y ANOVA", "DBCA - Bloques completos al azar", "bloques al azar dbca dbc bloque", Action::Design, 0, 1, "", R"M(## Cuándo usarlo
Hay un gradiente en el área y cada bloque, uniforme por dentro, recibe todos los tratamientos una vez.

## Tabla
    Trat    Bloque  Valor
    T1      1       9,2
    T1      2       13,4
    T2      1       21,1
    T2      2       27,0

O una columna por tratamiento y una fila por bloque.

## Cómo ejecutarlo
1. Elija **DBCA - Bloques Completos al Azar**.
2. Elija la prueba de medias y pulse F5.

## Cómo leerlo
- **Tratamientos:** es el efecto que interesa.
- **Bloques significativos:** el control local funcionó, porque quitó variación del error.
- **Bloques no significativos:** manténgalos en el análisis de todos modos. El modelo tiene que seguir el sorteo que hizo.

## Parcela perdida
Escriba NA en el valor. DataVance estima la parcela y corrige los grados de libertad (vea "Parcelas perdidas").
)M" },

{ "dql", "Diseños y ANOVA", "DCL - Cuadrado latino", "cuadrado latino fila columna dcl dql", Action::Design, 0, 2, "", R"M(## Cuándo usarlo
Hay dos gradientes al mismo tiempo (por ejemplo, pendiente y dirección del viento). El número de filas, de columnas y de tratamientos es igual, y cada tratamiento aparece una vez en cada fila y en cada columna.

## Tabla
    Fila    Columna Trat    Valor
    1       1       T1      432
    1       2       T2      518
    2       1       T2      724

## Cómo ejecutarlo
1. Elija **DCL - Cuadrado Latino**.
2. Pulse F5.

## Error común
**Falta la columna Trat.** Sin ella, DataVance supone el cuadrado cíclico estándar (sin sorteo) y lo avisa en el informe. Informe siempre el tratamiento que estaba en cada posición.

Con 3 o 4 tratamientos quedan pocos grados de libertad en el residual. Lo usual es usar de 5 a 8.
)M" },

{ "fatorial", "Diseños y ANOVA", "Factorial A x B", "factorial dos factores interacción desdoblamiento doble", Action::Design, 0, 3, "", R"M(## Cuándo usarlo
Dos factores estudiados juntos, con todas las combinaciones presentes. Elija la versión **DCA** o **Bloques** según el sorteo.

## Tabla
    Cultivar  Abono   Rep     Valor
    C1        Sin     1       44
    C1        Con     1       56
    C2        Sin     1       25
    C2        Con     1       37

En la versión en bloques, use la columna Bloque en lugar de Rep.

## Cómo leerlo: empiece por la interacción
- **A x B significativa:** el efecto de un factor depende del nivel del otro. Ignore las medias generales y use el **desdoblamiento** que trae el informe: A dentro de cada nivel de B y B dentro de cada nivel de A.
- **A x B no significativa:** los factores actúan de forma independiente. Use las medias generales de A y de B.

Un factor con niveles numéricos (dosis) recibe regresión, dentro de cada nivel del otro factor cuando hay interacción.

## Datos incompletos
El factorial en DCA acepta repeticiones desiguales; el factorial en bloques acepta parcela perdida (NA).
)M" },

{ "triplo", "Diseños y ANOVA", "Factorial A x B x C", "factorial triple tres factores interacción triple", Action::Design, 0, 7, "", R"M(## Cuándo usarlo
Tres factores con todas las combinaciones, en DCA o en bloques.

## Tabla
    Abono   Dosis   Cultivar  Bloque  Valor
    Sin     0       C1        1       20,9
    Sin     0       C2        1       23,0
    Con     0       C1        1       24,3

Los factores se leen de izquierda a derecha como A, B y C.

## Cómo leerlo
Vaya de la interacción más alta a la más baja:
1. **A x B x C significativa:** compare cada factor dentro de cada combinación de los otros dos.
2. **Solo interacciones dobles significativas:** use el desdoblamiento de cada par.
3. **Ninguna interacción:** use las medias generales de cada factor.

El informe ya hace los desdoblamientos correctos para su resultado.

> El factorial triple exige datos completos; no acepta parcela perdida.
)M" },

{ "adicional", "Diseños y ANOVA", "Factorial con tratamiento adicional", "testigo adicional control factorial dunnett", Action::Design, 0, 9, "", R"M(## Cuándo usarlo
Un factorial A x B más un testigo que no forma parte de él. Ejemplo: 2 fuentes x 3 dosis de N, más un testigo sin abono.

## Tabla
En las filas del testigo, escriba **Testigo** (o Adicional, o Control) en la columna del primer factor:

    Fuente       Dosis   Bloque  Valor
    Urea         50      1       36,7
    Urea         100     1       42,8
    Testigo      0       1       25,6

El valor del otro factor en esas filas se ignora.

## Cómo leerlo
- **Factorial vs Adicional:** compara la media de todo el factorial con la del testigo.
- **Dunnett:** compara cada combinación con el testigo.
- **A, B y A x B:** se leen como en cualquier factorial, sin el testigo.

> El testigo no entra como dosis cero en la regresión. Se necesitan repeticiones iguales y ninguna parcela perdida.
)M" },

{ "subdividida", "Diseños y ANOVA", "Parcelas divididas", "split-plot subparcela parcela dividida subdividida error a error b", Action::Design, 0, 5, "", R"M(## Cuándo usarlas
Un factor es difícil de aplicar en un área pequeña (riego, preparación del suelo) y va en la parcela entera. El otro se sortea en las subparcelas, dentro de cada parcela.

## Tabla
    Parcela   Subparcela  Bloque  Valor
    Riego     C1          1       86,8
    Riego     C2          1       44,0
    Secano    C1          1       83,8

## Cómo leerlas
Hay dos errores, porque hubo dos sorteos:
- **Error A:** prueba el factor de la parcela. Tiene menos grados de libertad, así que ese factor se evalúa con menos precisión.
- **Error B:** prueba el factor de la subparcela y la interacción.
- **CV(a) y CV(b):** uno para cada error.

Con interacción significativa, la comparación entre parcelas dentro de cada subparcela usa un error combinado, que el programa calcula.

## Error común
**Analizarlas como factorial.** Usar un solo error hace que el factor de la parcela parezca más preciso de lo que es.

> No acepta parcela perdida.
)M" },

{ "tempo", "Diseños y ANOVA", "Parcelas en el tiempo y medidas repetidas", "medidas repetidas tiempo días mauchly esfericidad greenhouse geisser huynh feldt pillai wilks épocas evaluaciones", Action::Design, 0, 11, "", R"M(## Cuándo usarlas
La misma parcela (planta, maceta, animal) se midió varias veces: 0, 15, 30, 45 días.

## Tabla
    Fertilizacion  Dias    Bloque  Altura
    Mineral        0       1       8,7
    Mineral        15      1       15,7
    Organico       0       1       9,1

Todas las parcelas deben haberse medido en todos los tiempos.

## Cómo leerlas
1. **Prueba de Mauchly (esfericidad).** Si p >= 0,05, use los valores-p del cuadro.
2. **Si Mauchly rechaza,** use el p corregido: Greenhouse-Geisser, o Huynh-Feldt cuando épsilon pasa de 0,75.
3. **Pruebas multivariadas** (Pillai, Wilks): no dependen de la esfericidad y sirven de confirmación.
4. **Interacción Tratamiento x Tiempo significativa:** los tratamientos evolucionan de forma diferente. Vea el desdoblamiento.
5. **Contrastes en el tiempo:** el lineal indica tendencia; el cuadrático indica curva.

Con tiempos numéricos sale también la regresión en el tiempo.

## Gráfico
En Gráficos, **Perfiles en el tiempo** muestra una línea por tratamiento con el error estándar.
)M" },

{ "conjunta", "Diseños y ANOVA", "Análisis conjunto de localidades o años", "localidades años campañas ambientes conjunto grupos de experimentos genotipo ambiente", Action::Design, 0, 13, "", R"M(## Cuándo usarlo
El mismo ensayo, con los mismos tratamientos y el mismo número de bloques, se repitió en varias localidades, años o campañas.

## Tabla
    Localidad  Cultivar  Bloque  Rendimiento
    Rio Verde  BRS 7280  1       54,5
    Jatai      BRS 7280  1       59,1

## Cómo leerlo
1. **Análisis individuales:** el resultado de cada localidad.
2. **Homogeneidad de los residuales:** la razón entre el mayor y el menor CM del residual debe ser de hasta 7. Por encima de eso, analice las localidades por separado o en grupos parecidos.
3. **Localidades x Tratamientos significativa:** el mejor cultivar cambia con la localidad. Recomiende por localidad, usando el desdoblamiento.
4. **No significativa:** la recomendación puede ser general.

El cuadro considera las localidades fijas. Justo debajo sale el F con **localidades aleatorias**, indicado cuando son una muestra de una región mayor y la conclusión vale para ella.

> No acepta parcelas perdidas.
)M" },

{ "ancova", "Diseños y ANOVA", "ANCOVA - Análisis de covarianza", "covariable covarianza densidad peso inicial medias ajustadas", Action::Design, 0, 15, "", R"M(## Cuándo usarla
Una medida que no depende del tratamiento ayuda a explicar la respuesta: densidad inicial, peso inicial del animal, fertilidad de la parcela. La ANCOVA descuenta ese efecto y compara los tratamientos en igual condición.

## Tabla
    Hibrido  Bloque  Densidad  Rendimiento
    AG 8088  1       46        7778
    AG 8088  2       54        9117
    DKB 390  1       44        8564

La covariable es la primera columna numérica después de los factores, o la que tenga un nombre como Cov, Densidad o Inicial.

## Cómo leerla
1. **Covariable:** si es significativa, valió la pena usarla. La eficiencia relativa muestra la ganancia sobre el análisis común.
2. **Paralelismo de las rectas:** debe ser **no** significativo. Si es significativo, el efecto de la covariable cambia con el tratamiento y las medias ajustadas no sirven.
3. **Covariable x tratamientos:** si el tratamiento afectó la covariable, ajustar por ella puede esconder el propio efecto del tratamiento.
4. **Medias ajustadas:** son las que se comparan y se publican. Las letras son de la prueba de Tukey.

## Error común
**Covariable medida después del efecto del tratamiento.** La densidad final puede haber cambiado a causa del tratamiento; use la inicial.
)M" },

{ "perdidas", "Diseños y ANOVA", "Parcelas perdidas", "na faltante perdida desbalanceado vacío parcela muerta", Action::None, 0, -1, "", R"M(## Cómo informarlas
Mantenga la fila en la tabla y escriba **NA** (o déjela vacía) en el valor.

    Trat    Bloque  Valor
    T1      1       9,2
    T1      2       NA

Nunca escriba cero en una parcela perdida. Cero es una medida: dice que la producción fue nula.

## Qué hace DataVance
- **DCA:** ignora la parcela; el tratamiento queda con menos repeticiones.
- **DBCA, DCL y factorial en bloques:** estima el valor por mínimos cuadrados, quita 1 grado de libertad del residual por parcela y prueba cada efecto con SC ajustada. Las medias también se ajustan.
- **Factorial en DCA:** acepta repeticiones desiguales.
- **ANCOVA:** usa solo las parcelas completas.

## Dónde no se aceptan
Factorial triple, factorial + adicional, parcelas divididas (también en el tiempo) y análisis conjunto. El programa avisa. Friedman y Cochran también exigen los bloques completos.

> Con SC ajustada, la suma de las filas del cuadro no coincide con el total. Es lo esperado.
)M" },

{ "doses", "Diseños y ANOVA", "Regresión en los tratamientos (dosis)", "dosis niveles cuantitativos lineal cuadrático desvíos regresión anova", Action::Data, 0, 1, R"M(# EJEMPLO dosis de N en bloques (datos ficticios)
Dosis	Bloque	Rendimiento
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
)M", R"M(## Cuándo usarla
Los tratamientos son cantidades: dosis de abono, láminas de agua, épocas. Lo que interesa es la curva de respuesta, y no qué dosis difiere de cuál.

## Cómo hacerla
1. Escriba los niveles como **números** en la columna Dosis o Trat (0, 50, 100), sin unidad.
2. Deje "Regresión" en **Automática** y ejecute el ANOVA.

## Cómo leerla
La SC de tratamientos se divide en efecto lineal, cuadrático, cúbico y desvíos de la regresión.
- El modelo indicado es el de **menor grado significativo con desvíos no significativos**.
- **Desvíos significativos:** la curva todavía no describe bien los datos.
- **Cuadrático:** el informe trae la dosis de máximo (o de mínimo).

La curva aparece en Gráficos, tipo **Curva de regresión**.

## Errores comunes
- **Unidad junto al número.** "50 kg" se lee como texto y la regresión no sale.
- **Extrapolar.** La ecuación solo vale entre la menor y la mayor dosis probadas.
)M" },

{ "medias", "Comparar medias", "Pruebas de medias: cuál usar", "tukey scott-knott duncan dunnett snk bonferroni scheffé games-howell waller prueba t lsd dms dhs letras comparación", Action::AfterAnova, 1, 0, "", R"M(La prueba sale junto con el ANOVA. En la sección Pruebas de medias se cambia la prueba sin rehacer el ANOVA.

## Cuál elegir
- **Tukey:** comparar todas las medias entre sí. Es la elección más segura para la mayoría de los ensayos.
- **Scott-Knott:** muchos tratamientos (cultivares, progenies). Forma grupos sin letras repetidas.
- **Dunnett:** comparar cada tratamiento solo con el testigo. Informe su número en "Testigo".
- **SNK y Duncan:** encuentran más diferencias que Tukey, con más riesgo de diferencia falsa.
- **Prueba t (DMS):** la más liberal. Resérvela para pocas comparaciones planeadas, después de un F significativo.
- **Bonferroni:** pocas comparaciones planeadas, con control estricto.
- **Scheffé:** protege cualquier contraste; es la más conservadora.
- **Games-Howell:** DCA con varianzas desiguales.
- **Waller-Duncan:** alternativa bayesiana, que considera el F de tratamientos.

## Cómo leer las letras
Las medias con **al menos una letra igual no difieren** entre sí.

    T2   45,2   a
    T3   41,8   ab
    T1   36,4   b

T2 y T1 difieren. T3 no difiere de ninguna de las dos.

## Errores comunes
- **Ejecutar varias pruebas y quedarse con la "mejor".** Elija la prueba antes de ver los datos y cítela en el artículo.
- **Comparar dosis con letras.** Para tratamientos cuantitativos, use la regresión.
)M" },

{ "contrastes", "Comparar medias", "Contrastes entre grupos de medias", "contraste ortogonal grupos coeficientes scheffé vs", Action::AfterAnova, 1, -1, "", R"M(## Cuándo usarlos
Cuando la pregunta es sobre grupos: testigo contra abonados, orgánicos contra minerales.

## Cómo hacerlos
1. Ejecute el ANOVA.
2. En **Pruebas de medias**, escriba un contraste por línea.
3. Haga clic en **Probar contrastes**.

    Testigo vs abonados: T1 vs T2 T3 T4
    T2 vs T3 T4
    Lineal: -3 -1 1 3

- Antes de los dos puntos va un nombre, que es opcional.
- Los grupos usan nombres o números de los tratamientos. Si los nombres tienen espacio, sepárelos con coma: BRS 1, BRS 2 vs Local.
- También puede dar los coeficientes, uno por tratamiento, con suma cero.

## Cómo leerlos
- **Estimación:** media del primer grupo menos media del segundo.
- **p:** para contrastes planeados antes del ensayo.
- **p de Scheffé:** para contrastes que pensó después de ver las medias.
- **Ortogonalidad:** con t - 1 contrastes ortogonales, la suma de las SC es igual a la SC de Tratamientos.

> No se aplica a parcelas divididas (hay dos residuales) ni a la ANCOVA.
)M" },

{ "planejar", "Comparar medias", "Cuántas repeticiones usar", "poder planificación tamaño muestra repeticiones necesarias diferencia detectar", Action::AfterAnova, 1, -1, "", R"M(## Cuándo usarlo
Antes de instalar un ensayo, para saber cuántas repeticiones detectan la diferencia que importa en la práctica.

## Cómo hacerlo
1. Ejecute el ANOVA de un ensayo parecido, en DCA, DBCA o factorial. De él sale el error esperado.
2. En **Pruebas de medias**, informe la diferencia a detectar, en % de la media.
3. Elija el poder. Lo usual es 80%.
4. Haga clic en **Planificar repet.**

## Cómo leerlo
La tabla va de 2 a 20 repeticiones y marca el mínimo necesario. **Poder de 80%** quiere decir que, si la diferencia existe, 8 de cada 10 ensayos iguales a ese la detectan.

## Consejo
Si el número resulta demasiado alto, reduzca el error (parcelas más uniformes, bloques bien hechos) o acepte detectar solo diferencias mayores. Duplicar la precisión exige cerca de cuatro veces más repeticiones.
)M" },

{ "regressao", "Otros análisis", "Regresión polinómica", "regresión lineal cuadrática cúbica ecuación r2 punto máximo curva polinomial", Action::Data, 2, 1, R"M(# EJEMPLO respuesta a dosis (datos ficticios)
Dosis	Rendimiento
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
)M", R"M(## Cuándo usarla
Para describir Y en función de X: producción según la dosis, altura según la edad.

## Tabla
    Dosis   Rendimiento
    0       3,1
    50      4,6
    100     5,7

La primera columna numérica es X y la segunda es Y. Coloque las repeticiones en filas separadas.

## Cómo ejecutarla
1. En **Regresión y curvas**, elija el grado (1.º a 4.º).
2. Pulse F5.

## Cómo leerla
- **p de la regresión:** muestra si la curva explica parte de la variación.
- **t de cada coeficiente:** si el de mayor grado no es significativo, pruebe un grado menor.
- **R²:** fracción de la variación explicada. Siempre sube con el grado, por eso no sirve solo para elegir; compare el R² ajustado.
- **Punto crítico (2.º grado):** el X de máximo o de mínimo.

## Error común
**Grado demasiado alto.** Un polinomio de 4.º grado con 5 dosis pasa por todas las medias y no describe nada. Quédese con el menor grado que tenga sentido.

> Si el ensayo tiene un diseño, prefiera la regresión dentro del ANOVA, que usa el error del experimento.
)M" },

{ "naolinear", "Otros análisis", "Regresión no lineal y meseta", "mitscherlich logístico gompertz meseta plateau crecimiento aic no lineal", Action::Data, 2, 9, R"M(# EJEMPLO crecimiento de plantas (datos ficticios)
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
)M", R"M(## Qué modelo usar
- **Mitscherlich:** respuesta a dosis que crece cada vez menos hasta un techo.
- **Logístico:** crecimiento en S simétrico (altura, masa, área foliar).
- **Gompertz:** crecimiento en S que acelera temprano y desacelera despacio.
- **Lineal-meseta y cuadrático-meseta:** la respuesta sube y después se detiene. El inicio de la meseta es la dosis que basta.
- **Comparar todos los modelos (AIC):** ajusta siete modelos y los ordena del mejor al peor.

## Cómo ejecutarla
1. Arme la tabla con X e Y, como en la regresión polinómica.
2. Elija el modelo y pulse F5. El programa encuentra los valores iniciales.

## Cómo leerla
- **Parámetros:** con error estándar y p. La interpretación viene escrita en el informe (techo, dosis para 95% del máximo, punto de inflexión, inicio de la meseta).
- **AIC:** menor es mejor. Una diferencia menor que 2 es empate; quédese con el modelo más simple o con el que tenga sentido biológico.

## Si el modelo no se ajusta
Los datos pueden no tener su forma. Una meseta, por ejemplo, solo se acepta si comienza dentro de las dosis probadas.
)M" },

{ "correlacao", "Otros análisis", "Correlación y mapa de calor", "correlación pearson spearman matriz mapa de calor heatmap holm fdr", Action::Data, 5, -2, R"M(# EJEMPLO maíz: 5 variables en 12 parcelas (datos ficticios)
Altura	Diametro	Mazorcas	Rendimiento	Acame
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
)M", R"M(## Dos variables
En **Regresión y curvas**, el botón **Correlación de Pearson** usa las dos primeras columnas numéricas.

## Varias variables
1. Arme la tabla con una variable por columna y una observación por fila.
2. En **Análisis multivariado**, elija el tipo y el ajuste del p.
3. Haga clic en **Matriz de correlación**. El mapa de calor aparece en Gráficos.

- **Pearson:** relación en línea recta.
- **Spearman:** relación que solo sube o solo baja, aunque sea curva. Resiste mejor los valores extremos y sirve para notas.
- **Ajuste de Holm:** úselo con muchas variables. Con 10 variables hay 45 pares, y unos 2 darían significativos por azar.

## Cómo leerla
- **r** va de -1 a 1. El signo es la dirección y el tamaño es la fuerza.
- Un **p** pequeño dice que la correlación no es cero; no dice que sea fuerte. Mire el r y el intervalo de confianza.

## Errores comunes
- **Concluir causa.** Dos variables pueden subir juntas a causa de una tercera.
- **Mezclar tratamientos muy diferentes.** La correlación puede reflejar solo la diferencia entre ellos.
)M" },

{ "naoparam", "Otros análisis", "Pruebas no paramétricas", "kruskal-wallis mann-whitney friedman cochran bartlett dunn rangos notas", Action::Data, 3, 0, R"M(# EJEMPLO notas de severidad de enfermedad, 1 a 9 (datos ficticios)
Trat	Nota
Testigo	8
Testigo	9
Testigo	7
Testigo	8
Testigo	9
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
)M", R"M(## Cuándo usarlas
La respuesta es una nota o escala, o los residuos no son normales ni después de transformar.

## Qué prueba
- **Mann-Whitney:** 2 grupos independientes.
- **Kruskal-Wallis:** 3 o más grupos independientes (equivale al DCA). Trae las comparaciones de Dunn.
- **Friedman:** tratamientos en bloques (equivale al DBCA). Exige bloques completos.
- **Q de Cochran:** respuesta sí o no (1 o 0) en bloques.
- **Bartlett:** no compara medias; prueba si las varianzas son iguales.

## Tabla
    Trat          Nota
    Testigo       8
    Fungicida A   3

Para Friedman y Cochran incluya la columna Bloque.

## Cómo leerlas
- **p < 0,05:** al menos un grupo difiere. En las comparaciones de Dunn, use el **p ajustado** para saber cuál.
- Estas pruebas comparan **rangos**. En el texto, presente medianas o rangos medios.

## Error común
**Cambiar de prueba hasta que dé significativo.** Decida antes, por el tipo de dato.
)M" },

{ "descritiva", "Otros análisis", "Estadística descriptiva y normalidad", "media mediana desviación estándar cv asimetría curtosis shapiro-wilk lilliefors kolmogorov normalidad", Action::Data, 4, -1, R"M(# EJEMPLO masa de frutos, en g (datos ficticios)
Masa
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
)M", R"M(## Qué hace cada botón
- **Estadística descriptiva:** media, mediana, cuartiles, varianza, desviación estándar, error estándar, CV, asimetría y curtosis de cada columna.
- **Shapiro-Wilk:** prueba de normalidad recomendada. Acepta de 3 a 2000 valores.
- **Lilliefors:** alternativa a Shapiro-Wilk. Tiene menos poder.

## ¿Desviación estándar o error estándar?
- **Desviación estándar:** cuánto varían las observaciones entre sí.
- **Error estándar:** qué tan precisa es la media. Siempre es menor.

Diga siempre cuál de los dos está en el texto y en las barras del gráfico.

## Cómo leer la normalidad
**p >= 0,05:** no hay evidencia contra la normalidad. **p < 0,05:** los datos se apartan de la normal.

## Error común
**Probar los datos brutos de un experimento.** El ANOVA pide normalidad de los **residuos**. Los datos de tratamientos con medias diferentes pueden parecer no normales sin que haya ningún problema. Use la prueba que ya viene en el informe del ANOVA.
)M" },

{ "pca", "Otros análisis", "Componentes principales (PCA)", "pca acp autovalores autovectores scree componentes multivariado cargas puntuaciones", Action::Data, 5, 0, R"M(# EJEMPLO maíz: 4 variables en 12 parcelas (datos ficticios)
Altura	Diametro	Mazorcas	Rendimiento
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
)M", R"M(## Cuándo usarlo
Hay muchas variables correlacionadas y se quiere resumirlas en pocos ejes.

## Cómo ejecutarlo
1. Arme la tabla con una variable por columna y una observación por fila. Las filas con valor ausente quedan fuera.
2. Elija la matriz:
- **Correlación:** variables en unidades diferentes (cm, g, %). Es el caso más común.
- **Covarianza:** todas en la misma unidad y con variación parecida.
3. Pulse F5.

## Cómo leerlo
- **Varianza explicada:** cuánto resume cada componente. Se suelen conservar los que suman de 70 a 80%, o los que tienen autovalor mayor que 1 en la matriz de correlación.
- **Cargas:** la relación de cada variable con el componente. Las cargas altas muestran lo que representa el eje.
- **Puntuaciones:** la posición de cada observación en los ejes.
- **Scree plot:** en Gráficos; busque el "codo" de la curva.

> El PCA describe los datos. No prueba si los tratamientos difieren.
)M" },

{ "ahp", "Otros análisis", "AHP (decisión por criterios)", "ahp saaty decisión criterios consistencia pesos", Action::Go, 5, -1, "", R"M(El AHP, de Saaty, transforma comparaciones entre criterios, hechas de a pares, en pesos. Sirve para decisiones, como elegir un área o un proveedor.

## Qué está disponible
El botón **Ejemplo de AHP (Saaty)** calcula una matriz lista con cuatro criterios: Calidad, Precio, Plazo y Garantía. En esta versión **todavía no es posible escribir su propia matriz**; el botón sirve para estudiar el método.

## Cómo leerlo
- **Vector de prioridades:** el peso de cada criterio. La suma es 1.
- **Razón de consistencia (CR):** hasta 0,10 las comparaciones son coherentes. Por encima de eso, deberían revisarse.
)M" },

{ "leranova", "Interpretar resultados", "Cómo leer el cuadro del ANOVA", "cuadro tabla anova gl sc cm f cv coeficiente de variación residual significativo asterisco", Action::Design, -1, 1, "", R"M(## Las columnas
- **GL:** grados de libertad. Para tratamientos, es su número menos 1.
- **SC:** suma de cuadrados, la variación atribuida a cada fuente.
- **CM:** SC dividida por los GL.
- **F:** CM de la fuente dividido por el CM del residual. Cerca de 1, no hay señal de efecto.
- **valor-p:** vea el tema "Qué dice el valor-p".

## Los símbolos
- ** : p < 0,01
- * : p entre 0,01 y 0,05
- ns: no significativo, p >= 0,05

## Residual y CV
El CM del residual es el error experimental. El **CV%** es ese error en relación con la media, y solo tiene sentido comparado con ensayos del mismo cultivo y de la misma variable. Como orden de magnitud en campo: hasta 10% es bajo, de 10 a 20% es medio, de 20 a 30% es alto y más de 30% es muy alto. Los conteos de insectos y malezas suelen pasar de eso.

## Después del cuadro
1. Verifique los supuestos.
2. En un factorial, mire primero la interacción.
3. Vea el tamaño de las diferencias entre las medias, y no solo las letras.
)M" },

{ "pvalor", "Interpretar resultados", "Qué dice el valor-p (y qué no dice)", "valor-p p-valor significancia alfa hipótesis error tipo i no significativo", Action::None, -1, -1, "", R"M(El valor-p es la probabilidad de que aparezca una diferencia igual o mayor que la observada **si los tratamientos fueran iguales**. Cuanto menor, menos concuerdan los datos con la idea de igualdad.

## Lo que no dice
- **No es** la probabilidad de que los tratamientos sean iguales.
- **No mide** el tamaño del efecto. Con muchas repeticiones, una diferencia sin importancia puede tener un p pequeño.
- **Un p alto no prueba igualdad.** Pueden haber faltado repeticiones.
- **0,049 y 0,051 son prácticamente la misma evidencia.** El límite de 5% es una convención.

## Ejemplo
Dos cultivares difieren en 15 kg/ha, en 3850, con p = 0,03. La diferencia es significativa, pero representa 0,4% de la producción y difícilmente paga el cambio de semilla.

## Qué escribir en el artículo
Informe la media, la medida de error, la prueba, el nivel de significancia y el p. Ejemplo: "Las medias difirieron por la prueba de Tukey al 5% (F = 5,57; p = 0,008)".

Evite "tendencia a la significancia" y escriba "no se detectó diferencia" en vez de "los tratamientos son iguales".
)M" },

{ "pressupostos", "Interpretar resultados", "Supuestos del ANOVA", "normalidad homogeneidad homocedasticidad bartlett levene residuos atípico outlier qq-plot independencia", Action::Design, -1, 1, "", R"M(El informe verifica los supuestos justo después del cuadro.

## Qué se prueba
- **Normalidad de los residuos (Shapiro-Wilk):** lo deseado es p >= 0,05.
- **Varianzas iguales (Bartlett y Levene):** lo deseado es p >= 0,05. Bartlett es sensible a la falta de normalidad; si los dos no coinciden, confíe en Levene.
- **Valores atípicos:** residuo estandarizado fuera de -3 a +3.

## Los gráficos valen tanto como las pruebas
- **Residuos vs ajustados:** los puntos deben formar una franja sin patrón. Un embudo indica varianza que crece con la media.
- **QQ-plot:** los puntos deben seguir la recta.

## Si falla
1. Busque errores de digitación en los valores atípicos. Solo retire un valor si hay motivo técnico, e infórmelo en el trabajo.
2. Vea la sugerencia de Box-Cox, transforme y ejecute de nuevo.
3. Si solo las varianzas son desiguales en el DCA, compare las medias con Games-Howell.
4. Si nada lo resuelve, use una prueba no paramétrica.

**Ninguna prueba garantiza la independencia.** Ella viene del sorteo de las parcelas.
)M" },

{ "efeito", "Interpretar resultados", "Tamaño del efecto y poder", "eta omega cohen poder potencia tamaño efecto diferencia detectable", Action::Design, -1, 1, "", R"M(La sección "TAMAÑO DEL EFECTO Y PODER" sale en todo ANOVA y responde cuánto importa el tratamiento.

- **Eta²:** fracción de la variación total que explica el efecto.
- **Eta² parcial:** la misma idea, contra el error que prueba el efecto. Es lo que informa SPSS.
- **Omega² parcial:** corrige la exageración de eta² en ensayos pequeños. Es el mejor para publicar.
- **f de Cohen:** 0,10 es pequeño, 0,25 es mediano y 0,40 es grande. Esos límites vienen de las ciencias del comportamiento; en ensayos agrícolas, los valores altos son comunes.
- **Poder observado:** solo repite el valor-p en otra escala. No lo use para justificar un resultado no significativo.

## La frase más útil
Al final de la sección sale la **menor diferencia detectable** con 80% de poder, en valor y en % de la media. Si es de 25% y se esperaba 10%, el ensayo no tenía cómo mostrar el efecto. Para el próximo, vea "Cuántas repeticiones usar".
)M" },

{ "graficos", "Gráficos y exportación", "Gráficos", "gráfico barras error estándar colores png svg pdf dpi título eje", Action::AfterAnova, 7, 0, "", R"M(El gráfico usa el último análisis hecho. Ejecute el análisis y abra **Gráficos**.

## Tipos
- **Barras de medias:** con las letras de la prueba (después del ANOVA).
- **Curva de regresión:** después de la regresión o de un ANOVA con dosis.
- **Scree plot:** después del PCA.
- **Residuos vs ajustados y QQ-plot:** supuestos del ANOVA.
- **Perfiles en el tiempo:** después de las parcelas divididas en el tiempo.
- **Mapa de calor:** después de la matriz de correlación.

## Opciones del gráfico de barras
- **Barra de error:** error estándar, desviación estándar, intervalo de 95% o ninguna. Diga en la leyenda cuál usó.
- **Orden, colores y rótulos:** escala de grises o blanco y negro para revistas impresas.
- **Título:** bórrelo si la revista pide la leyenda fuera de la figura.

## Formato para publicar
- **SVG o PDF:** vectoriales, no pierden calidad. Son la mejor elección cuando la revista los acepta.
- **PNG 300 DPI:** para Word y para la mayoría de los envíos.
- **JPEG:** solo si se exige.
- **Copiar imagen:** pega directamente en Word o PowerPoint.
)M" },

{ "exportar", "Gráficos y exportación", "Llevar el informe a Word", "word docx html txt copiar exportar informe tabla", Action::AfterAnova, 0, -2, "", R"M(Los botones están encima del informe.

- **Exportar Word:** crea un .docx con los cuadros ya en tablas de Word y coma decimal (en inglés, punto). El programa pregunta si quiere incluir el gráfico elegido en Gráficos.
- **Copiar informe:** copia el texto. Al pegar en Word, use la fuente **Consolas**; con otra fuente las columnas se desalinean.
- **Guardar TXT** y **Exportar HTML:** para guardar o abrir en el navegador.
- **Limpiar:** borra el informe de la pantalla.

> Un nuevo ANOVA reemplaza el informe en la pantalla. Expórtelo antes de analizar la próxima variable.

## Cómo citar DataVance
"Los análisis se realizaron con el programa DataVance (DUARTE, 2026), disponible en https://github.com/LucasCoutoDuarte/DataVance."

En la lista de referencias:

DUARTE, L. C. **DataVance**: software de estadística experimental para Windows. 2026. Disponible en: https://github.com/LucasCoutoDuarte/DataVance.
)M" },

{ "croqui", "Planificar el ensayo", "Croquis y sorteo", "croquis sorteo aleatorización azar libro de campo semilla parcelas", Action::Go, 8, -1, "", R"M(## Para qué sirve
Sortea los tratamientos en las parcelas **antes** de la instalación y arma el dibujo del área y el libro de campo.

## Cómo hacerlo
1. Elija el diseño.
2. Escriba los tratamientos separados por punto y coma. El nombre del factor va antes de los dos puntos:

    Cultivar: BRS 1; BRS 2; IAC 3; Local

Si escribe solo un número (5), salen T1 a T5.
3. Informe las repeticiones o los bloques y haga clic en **Sortear croquis**.

## Qué se obtiene
- El dibujo del área, con el número y el tratamiento de cada parcela.
- El libro de campo, con la columna de valores en blanco.
- El comando de R que repite el mismo sorteo.

**Enviar libro a Datos** lleva la planilla al editor, ya con el diseño elegido en el ANOVA. Después de la cosecha, basta escribir los valores y pulsar F5.

> Anote la **semilla** en su protocolo: la misma semilla genera siempre el mismo croquis.
)M" },

{ "assistente", "Asistente IA", "Asistente IA (opcional)", "ia inteligencia artificial chatgpt gemini lm studio ollama llm modelo clave api nube local interpretar redactar", Action::Go, 10, -1, "", R"M(El asistente es opcional. Lee el informe que está abierto y escribe un texto sobre él. Quien calcula es siempre DataVance: la IA no hace cuentas ni cambia ningún resultado.

## Cómo usarlo
1. Haga el análisis, por ejemplo el ANOVA.
2. Abra **Asistente IA** o haga clic en **Analizar con IA**, encima del informe.
3. Elija la acción. Si quiere, informe el contexto, como el cultivo y la unidad de la variable.
4. Presione **F5**. La tecla **Esc** cancela.

## Acciones
- **Interpretar resultados:** explica el F, el valor-p, el CV% y las letras.
- **Redactar para artículo científico:** escribe párrafos para Resultados y Discusión.
- **Diagnóstico de supuestos:** comenta normalidad, varianzas y valores atípicos.
- **Pregunta libre:** responde una pregunta sobre el informe.

## IA en su computadora
Nada sale de la computadora. Se necesita un programa de IA con un modelo descargado.
1. Abra LM Studio, cargue un modelo y active el servidor local. En Ollama, basta con que el programa esté abierto.
2. En DataVance, haga clic en **Configurar IA** y elija el proveedor.
3. Haga clic en **Listar modelos**, elija uno y guarde.

> Si aparece el aviso de que el modelo leyó solo parte del informe, aumente el tamaño del contexto (context length) en LM Studio u Ollama.

## IA en la nube
OpenAI, Google Gemini, Groq, DeepSeek y OpenRouter piden una clave de API, creada en el sitio del proveedor, y pueden cobrar por el uso. El texto del informe, el contexto y la pregunta se envían por internet. El programa pide su autorización la primera vez que usa cada servidor.

- La clave es cifrada por Windows y solo su usuario puede leerla.
- El **Modo Estrictamente Local** hace que el asistente rechace cualquier servidor fuera de la computadora.

## Revise antes de usar
DataVance compara los números del texto con los del informe y lista los que no encontró. Esto no garantiza que el número correcto esté en el lugar correcto, ni que la explicación sea correcta. Lea todo con el informe al lado.

> Muchas revistas piden que se declare el uso de IA en la redacción. Consulte las normas de la revista.
)M" },

{ "problemas", "Apoyo", "Problemas comunes", "error no funciona falta columna mensaje problema ayuda", Action::None, -1, -1, "", R"M(## "Falta la columna ..."
El programa no encontró el factor. Verifique si la primera fila tiene los nombres y si están en la lista de "Cómo armar la tabla de datos".

## "No se encontró ninguna columna numérica de respuesta"
Algún valor de la respuesta se leyó como texto. Busque unidades ("12 kg"), letras, espacios o dos separadores en el mismo número. Para una parcela sin valor, use NA.

## El número de tratamientos está mal
El mismo tratamiento se escribió de formas diferentes: "T1" y "t1", o "Mineral" y "Minerales". Vea los niveles en LECTURA DE LOS DATOS.

## El ANOVA analizó la columna equivocada
Usa la primera columna numérica después de los factores. Cambie el orden de las columnas.

## La regresión no salió en el ANOVA
Los niveles deben ser solo números y la opción "Regresión" debe estar en Automática.

## El gráfico está vacío o es de otro análisis
Ejecute el análisis correspondiente y elija el tipo correcto en Gráficos.

## El archivo de Excel no abre
La lectura directa de .xlsx necesita R. Copie y pegue las celdas o guarde como CSV. Cierre el archivo en Excel si aparece "bloqueado".

## Los resultados son diferentes de los de otro programa
Compare antes el diseño, la transformación y las parcelas perdidas. Con datos desbalanceados, el tipo de suma de cuadrados también cambia el resultado: DataVance usa el tipo II.

## Windows avisó que el programa es desconocido
El ejecutable no tiene firma digital paga. Si lo descargó del repositorio oficial o lo compiló, haga clic en "Más información" y en "Ejecutar de todas formas".
)M" },

{ "limites", "Apoyo", "Lo que DataVance no hace", "limitaciones límites no hace reml blup ammi gge biplot", Action::None, -1, -1, "", R"M(En esta versión no hay:
- Modelos mixtos (REML/BLUP) ni componentes de varianza.
- Parámetros genéticos, divergencia, análisis de sendero ni estabilidad (AMMI, GGE).
- Látices ni bloques aumentados.
- Parcelas divididas con parcela perdida.
- ANCOVA en factorial o en parcelas divididas.
- Biplot del PCA ni agrupamiento (dendrograma).
- Superficie de respuesta ni regresión múltiple.
- Modelos para conteos o proporciones (GLM: Poisson, binomial).

Para esos casos, use R u otro programa.

DataVance funciona en Windows 10 y 11 de 64 bits. Funciona sin internet. La conexión solo se usa si usted importa datos de una dirección web o configura una IA en la nube.
)M" },

{ "atalhos", "Apoyo", "Atajos del teclado", "atajo tecla f1 f5 ctrl", Action::None, -1, -1, "", R"M(- **F5:** ejecuta el análisis de la sección abierta.
- **F1:** abre el manual en el tema de la pantalla actual.
- **Esc:** limpia la búsqueda del manual o cancela la respuesta de la IA.
- **Ctrl+A:** selecciona toda la tabla en el editor o todo el informe.
- **Ctrl+C y Ctrl+V:** copian y pegan, también desde y hacia Excel.
- **Botón derecho en el gráfico:** menú para copiar o guardar la imagen.
- **Flechas arriba y abajo:** cambian de tema cuando el índice del manual está seleccionado.
)M" },

{ "glossario", "Apoyo", "Glosario", "términos definición significado conceptos", Action::None, -1, -1, "", R"M(- **Aleatorización:** sorteo de los tratamientos en las parcelas.
- **Alfa:** riesgo aceptado de señalar una diferencia que no existe. Lo usual es 5%.
- **Bloque:** grupo de parcelas parecidas que recibe todos los tratamientos.
- **Contraste:** comparación entre medias o grupos de medias, con coeficientes de suma cero.
- **Covariable:** medida auxiliar usada para corregir la respuesta.
- **CV%:** desviación estándar del residual en % de la media.
- **Desdoblamiento:** estudio de un factor dentro de cada nivel de otro (efectos simples).
- **DHS y DMS:** la menor diferencia que señala la prueba; DHS en Tukey y DMS en Fisher.
- **Error estándar:** medida de la precisión de una media.
- **Error tipo I:** señalar una diferencia que no existe.
- **Error tipo II:** no detectar una diferencia que existe.
- **Esfericidad:** condición sobre las medidas repetidas en el tiempo, evaluada con la prueba de Mauchly.
- **Factor:** lo que se varía a propósito (cultivar, dosis). Sus valores son los niveles.
- **GL:** grados de libertad.
- **IC 95%:** intervalo de confianza; el rango de valores compatibles con los datos.
- **Interacción:** cuando el efecto de un factor depende del nivel del otro.
- **Parcela:** unidad que recibe un tratamiento.
- **Poder:** probabilidad de detectar una diferencia que existe.
- **Repetición:** parcelas diferentes con el mismo tratamiento.
- **Residual:** lo que el modelo no explica; observado menos ajustado.
- **Testigo:** tratamiento de referencia.
)M" },

{ "sobre", "Apoyo", "Acerca de DataVance", "versión licencia autor mit créditos validación", Action::None, -1, -1, "", R"M(**DataVance** es un programa de estadística experimental para Windows, con interfaz, informes y manual en portugués, inglés y español.

- **Autor:** Lucas Couto Duarte
- **Licencia:** MIT. El uso es libre, incluso comercial, siempre que se mantenga el aviso de autoría.
- **Código fuente:** https://github.com/LucasCoutoDuarte/DataVance

## Validación
Los cálculos se verificaron con R 4.6.2: ANOVA, pruebas de medias, regresiones, ANCOVA, medidas repetidas, correlaciones y pruebas no paramétricas. Un conjunto de pruebas automáticas repite la verificación en cada nueva versión.

## Garantía
El programa se ofrece sin garantías, como dice la licencia. Quien firma el trabajo es usted: verifique la lectura de los datos y evalúe si el resultado tiene sentido.

## ¿Encontró un error?
Abra una *issue* en GitHub con los datos, lo que hizo y lo que esperaba ver.
)M" },

    };
    return T;
}

} // namespace manual
} // namespace datavance
