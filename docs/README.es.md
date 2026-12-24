# <img src="../src/resources/logo.png" width="44" height="44" alt="Logotipo de DataVance" align="center" /> DataVance — Statistical Analysis & Intelligence

🌐 [Português (BR)](../README.md) | [English](README.en.md) | **Español**

[![Plataforma](https://img.shields.io/badge/Plataforma-Windows%2011%20%7C%20Windows%2010%20(64--bit)-1F3864?logo=windows&logoColor=white)](instalacao.md)
[![Lenguaje](https://img.shields.io/badge/Lenguaje-C%2B%2B%20Nativo%20(Win32%20%2F%20GDI%2B)-00599C?logo=c%2B%2B&logoColor=white)](instalacao.md)
[![Compilador](https://img.shields.io/badge/Compilador-MinGW--w64%20GCC%2014.1-333333)](instalacao.md)
[![Gr%C3%A1ficos](https://img.shields.io/badge/Gr%C3%A1ficos-PNG%20300%20DPI%20%7C%20SVG%20%7C%20PDF-0078D4)](graficos.md)
[![Pruebas](https://img.shields.io/badge/Pruebas-100%25%20Aprobadas-success)](../src/test_runner.cpp)
[![Licencia](https://img.shields.io/badge/Licencia-MIT%20(uso%20libre)-green)](../LICENSE)
[![Documentaci%C3%B3n](https://img.shields.io/badge/Documentaci%C3%B3n-Manual%20Completo%20(pt--BR)-informational)](index.md)

**DataVance — Statistical Analysis & Intelligence** es una plataforma de computación y análisis estadístico desarrollada de forma nativa en **C++ (64 bits)** para Windows 11 y Windows 10. Diseñado con rigor matemático decimal y una arquitectura ergonómica basada en **Windows 11 Fluent Design**, el software atiende a investigadores, estudiantes de posgrado, profesores, agrónomos, biólogos, ingenieros y analistas de datos experimentales.

El programa funciona como una aplicación autónoma (*standalone*), sin bloqueos por vencimiento, ejecuta análisis en memoria en milisegundos y genera cuadros de ANOVA, agrupamientos por letras estadísticas y gráficos científicos listos para publicar en revistas internacionales.

La interfaz, los informes, los gráficos y el manual están en **portugués (BR)**, **inglés** y **español**. El idioma se cambia en el selector de la esquina superior derecha, sin reiniciar el programa, y la elección queda guardada para la próxima vez.

---

## 📑 Documentación Técnica Oficial

El programa trae el manual completo en español: pulse **F1** o abra la sección **Manual y ayuda**. Los documentos de la carpeta [`docs/`](index.md), listados abajo, están **en portugués**:

| Categoría | Documento | Contenido principal |
| :--- | :--- | :--- |
| **Manual** | [**Manual de DataVance**](manual.md) | Cuándo usar cada análisis, cómo armar la tabla, cómo leer el resultado y errores comunes. Es el mismo texto del programa (tecla F1). |
| **Comenzar** | [**Instalación y Compilación**](instalacao.md) | Requisitos, instalación por script, compilación con `build.bat` y pruebas. |
| **Comenzar** | [**Guía de Primeros Pasos**](primeiros-passos.md) | Tutorial rápido paso a paso para ejecutar su primer ANOVA y generar gráficos. |
| **Interfaz** | [**Manual de la Interfaz Gráfica**](interface.md) | Navegación lateral, 11 secciones, informes, atajos y Fluent Design. |
| **Datos** | [**Datos y Motor Rio**](dados-e-importacao.md) | Importación de más de 20 formatos, planillas de la web, conversión y transformaciones. |
| **Experimentación** | [**Diseños Experimentales**](delineamentos-experimentais.md) | Fundamentos de repetición, aleatorización, bloques y planificación de ensayos. |
| **Experimentación** | [**Análisis de Varianza (ANOVA)**](anova.md) | Ecuaciones, cuadros de ANOVA y ejemplos para DCA, DBCA, DCL, factoriales y parcelas divididas. |
| **Medias** | [**Pruebas de Comparación de Medias**](testes-de-medias.md) | Tukey (DHS), Scott-Knott, Duncan, Dunnett, SNK y prueba t con letras estadísticas. |
| **Modelado** | [**Regresión Polinómica y Correlación**](regressao-e-correlacao.md) | Polinomios de 1.º a 4.º grado, ANOVA de la regresión, puntos críticos y $r$ de Pearson. |
| **Estadística** | [**Estadística Descriptiva**](estatistica-descritiva.md) | Media, mediana, moda, cuantiles, dispersión, asimetría ($C_s$) y curtosis ($K_k$). |
| **Estadística** | [**Pruebas de Normalidad**](testes-de-normalidade.md) | Shapiro-Wilk (algoritmo AS 181 de Royston) y Kolmogorov-Smirnov. |
| **No paramétricos** | [**Pruebas No Paramétricas**](testes-nao-parametricos.md) | Mann-Whitney U, Kruskal-Wallis (con la prueba posterior de Dunn), Friedman, Cochran y Bartlett. |
| **Multivariado** | [**Análisis Multivariado (PCA y AHP)**](analise-multivariada.md) | Descomposición espectral de Jacobi, autovalores, autovectores, scree plot y AHP de Saaty. |
| **Comunicación** | [**Gráficos Científicos**](graficos.md) | Renderizado GDI+, barras de error ($\pm SE$), letras sobre las barras y curvas ajustadas. |
| **Comunicación** | [**Exportación de Resultados**](exportacao-de-resultados.md) | Archivos PNG (300 DPI), JPEG (95%), SVG vectorial, PDF nativo, TXT y HTML. |
| **Fundamentos** | [**Guía de Interpretación Estadística**](interpretacao-estatistica.md) | Valores-p, significancia y relevancia práctica, multiplicidad y buenas prácticas. |
| **Apoyo** | [**Solución de Problemas**](solucao-de-problemas.md) | Fallas de inicio, archivos bloqueados y problemas de compilación. |
| **Apoyo** | [**Preguntas Frecuentes (FAQ)**](perguntas-frequentes.md) | Dudas comunes sobre licencia, citas académicas y uso sin conexión. |
| **Transparencia** | [**Limitaciones Conocidas**](limitacoes-conhecidas.md) | Alcance del software, requisitos de formatos y límites matemáticos. |
| **Referencia** | [**Glosario Estadístico**](glossario.md) | Diccionario de términos técnicos, siglas y definiciones. |

---

## 🔬 Funcionalidades Implementadas y Verificadas

Todos los métodos listados abajo se inspeccionaron directamente en el código fuente en C++ y aprobaron el conjunto de validación automatizada (`bin/test_runner.exe`):

| Módulo | Funcionalidad | Entradas principales | Salidas principales | Estado |
| :--- | :--- | :--- | :--- | :---: |
| **ANOVA** | Diseño Completamente al Azar (DCA) | Tratamientos ($k$) y repeticiones ($r$) | GL, SC, CM, F calc, F tab (5% y 1%), valor-p, CV% | **Implementada y verificada** |
| **ANOVA** | Diseño de Bloques Completos al Azar (DBCA) | Tratamientos ($k$) y bloques ($b$) | Efectos de tratamientos y de bloques, residual, CV% | **Implementada y verificada** |
| **ANOVA** | Diseño Cuadrado Latino (DCL) | Matriz balanceada $t \times t$ | Efectos de tratamientos, filas, columnas y residual | **Implementada y verificada** |
| **ANOVA** | Experimento factorial $A \times B$ | Niveles de A, niveles de B, repeticiones | Efectos principales (A, B), interacción $A \times B$, bloques | **Implementada y verificada** |
| **ANOVA** | Parcelas Divididas (*Split-Plot*) | Niveles de A, niveles de B, bloques | Efecto de A (Error A), B y $A \times B$ (Error B), CV(A)% y CV(B)% | **Implementada y verificada** |
| **ANOVA** | Factorial $A \times B \times C$ y factorial + adicional | Factores, repeticiones o bloques | Interacciones dobles y triple con desdoblamiento; factorial vs. adicional y Dunnett | **Implementada y verificada** |
| **ANOVA** | Parcelas divididas en el tiempo (medidas repetidas) | Tratamiento, tiempo, bloque | Mauchly, Greenhouse-Geisser, Huynh-Feldt, pruebas multivariadas, perfiles en el tiempo | **Implementada y verificada** |
| **ANOVA** | Análisis conjunto de localidades o años | Localidad, tratamiento, bloque | Análisis individuales, homogeneidad de los residuales, cuadro conjunto | **Implementada y verificada** |
| **ANOVA** | Covarianza (ANCOVA) en DCA y DBCA | Tratamiento, covariable, respuesta | Paralelismo de las rectas, medias ajustadas con Tukey | **Implementada y verificada** |
| **ANOVA** | Parcelas perdidas en DBCA, DCL y factorial | Valor NA en la tabla | Estimación por mínimos cuadrados, SC tipo II | **Implementada y verificada** |
| **ANOVA** | Regresión en los tratamientos cuantitativos | Niveles numéricos | Efectos lineal, cuadrático, cúbico y desvíos | **Implementada y verificada** |
| **ANOVA** | Diagnóstico, Box-Cox, tamaño del efecto y poder | Residuos del ANOVA | Shapiro-Wilk, Bartlett, Levene, lambda con IC, eta², omega², f de Cohen | **Implementada y verificada** |
| **Medias** | Prueba de Tukey (DHS) | Nivel $\alpha$ (5% o 1%), residual del ANOVA | DHS de Tukey, valor crítico $q$, agrupamiento con letras (`a`, `b`) | **Implementada y verificada** |
| **Medias** | Prueba de Scott-Knott | Nivel $\alpha$, medias de los tratamientos | Partición óptima de máxima verosimilitud ($\lambda_0$), grupos disjuntos | **Implementada y verificada** |
| **Medias** | Prueba de Duncan | Nivel $\alpha$, amplitudes escalonadas | Diferencia crítica por amplitud $p$, agrupamiento con letras | **Implementada y verificada** |
| **Medias** | Prueba de Dunnett | Nivel $\alpha$, índice del tratamiento testigo | Valor crítico de Dunnett, tratamientos vs. testigo | **Implementada y verificada** |
| **Medias** | Prueba SNK (Student-Newman-Keuls) | Nivel $\alpha$, residual del ANOVA | Amplitudes críticas escalonadas, agrupamiento con letras | **Implementada y verificada** |
| **Medias** | Prueba t de Student (DMS de Fisher) | Nivel $\alpha$, residual del ANOVA | DMS calculada con el cuantil $t$, comparaciones individuales | **Implementada y verificada** |
| **Medias** | Bonferroni, Scheffé, Games-Howell y Waller-Duncan | Residual del ANOVA o varianza de cada tratamiento | Agrupamiento con letras | **Implementada y verificada** |
| **Medias** | Contrastes y planificación de repeticiones | Grupos o coeficientes; diferencia y poder | F, p, p de Scheffé, ortogonalidad; repeticiones necesarias | **Implementada y verificada** |
| **Regresión** | Mitscherlich, Logístico, Gompertz, Lineal-meseta y Cuadrático-meseta | Pares ordenados $(X, Y)$ | Parámetros con error estándar, $R^2$, AIC, BIC y comparación de modelos | **Implementada y verificada** |
| **Regresión** | Polinomios de 1.º a 4.º grado | Pares ordenados $(X, Y)$ | Ecuación ajustada, coeficientes con error y prueba t, ANOVA de la regresión | **Implementada y verificada** |
| **Regresión** | Coeficientes de determinación | Datos y valores ajustados | $R^2$ y $R^2$ ajustado ($R^2_{\text{adj}}$) | **Implementada y verificada** |
| **Regresión** | Punto crítico de la parábola | Modelo cuadrático ajustado ($b_2 \ne 0$) | Coordenadas $(X_{\text{crítico}}, Y_{\text{crítico}})$, clasificación en máximo o mínimo | **Implementada y verificada** |
| **Regresión** | Correlación lineal de Pearson ($r$) | Pares ordenados $(X, Y)$ | Coeficiente $r$, prueba t de significancia, $r$ crítico al 5% y 1% | **Implementada y verificada** |
| **Descriptiva** | Medidas de resumen muestrales | Vector de datos cuantitativos | $N$, media, mediana, moda, mínimo, máximo, cuartiles, IQR, $s^2$, $s$, $SE$, $CV\%$ | **Implementada y verificada** |
| **Descriptiva** | Momentos de forma | Vector de datos | Asimetría ($C_s$) y curtosis en exceso ($K_k$) estandarizadas | **Implementada y verificada** |
| **Normalidad** | Prueba de Shapiro-Wilk ($W$) | Muestras ($3 \le n \le 2000$) | Estadístico $W$, normalización $Z$ (algoritmo AS 181 de Royston), valor-p | **Implementada y verificada** |
| **Normalidad** | Prueba de Kolmogorov-Smirnov ($D$) | Vector de datos | Estadístico $D$ de discrepancia empírica y valor-p | **Implementada y verificada** |
| **No param.** | Mann-Whitney (prueba U) | 2 muestras independientes | Estadístico $U$, suma de rangos, aproximación normal $Z$ con corrección de continuidad | **Implementada y verificada** |
| **No param.** | Kruskal-Wallis ($H$) con Dunn | $k \ge 3$ muestras independientes | Estadístico $H$ ajustado por empates + prueba posterior de Dunn por pares con Bonferroni | **Implementada y verificada** |
| **No param.** | Prueba de Friedman | $k$ tratamientos en $b$ bloques | Estadístico $\chi_r^2$ basado en rangos dentro de los bloques y valor-p | **Implementada y verificada** |
| **No param.** | Prueba de Cochran ($Q$) | Matriz binaria ($0$ y $1$) en bloques | Estadístico $Q$ para proporciones pareadas y valor-p | **Implementada y verificada** |
| **No param.** | Prueba de Bartlett | $k$ muestras independientes | Estadístico de homogeneidad de varianzas (homocedasticidad) | **Implementada y verificada** |
| **Multivariado** | Análisis de Componentes Principales (ACP / PCA) | Matriz de datos multivariada | Matriz de correlación/covarianza, autovalores, autovectores, puntuaciones, scree plot | **Implementada y verificada** |
| **Multivariado** | Matriz de correlación (Pearson o Spearman) | Una variable por columna | $r$, p ajustado (Holm, Bonferroni, FDR) y mapa de calor | **Implementada y verificada** |
| **Planificación** | Croquis y sorteo | Tratamientos, repeticiones, semilla | Dibujo del área, libro de campo y comando de R equivalente | **Implementada y verificada** |
| **Multivariado** | Método AHP de Thomas Saaty | Ejemplo incorporado ($4 \times 4$) | Vector de prioridades normalizado, $\lambda_{\max}$, $CI$, $RI$ y Razón de Consistencia ($CR$) | **Implementada y verificada** |
| **Datos** | Motor Rio (lectura multiformato) | Archivos locales (.csv, .xlsx, .dbf, etc.) | Inspección dinámica del formato, importación por lote y sincronización | **Implementada y verificada** |
| **Datos** | Importación web y Google Sheets | Dirección URL pública o planilla | Descarga mediante Windows WinINet y extracción tabular | **Implementada y verificada** |
| **Datos** | Portapapeles | Celdas copiadas de Excel o Calc | Interpretación de tabulaciones y carga instantánea | **Implementada y verificada** |
| **Gráficos** | Renderizado científico (GDI+) | Resultados de ANOVA, regresión y PCA | Gráficos con barras de error ($\pm SE$), letras de Tukey y líneas de cuadrícula | **Implementada y verificada** |
| **Exportación** | Exportación de imágenes científicas | Panel gráfico activo | **PNG a 300 DPI**, JPEG al 95%, **SVG vectorial**, **PDF 1.4 vectorial** | **Implementada y verificada** |
| **Exportación** | Exportación de informes | Visor de texto activo | Documento de Word (`.docx`) con tablas, copia del texto, archivos TXT (UTF-8) y páginas HTML | **Implementada y verificada** |
| **Asistente IA** | Interpretación y redacción opcionales con IA local o en la nube | Informe abierto y servidor compatible con la API de OpenAI (LM Studio, Ollama, OpenAI, Gemini y otros) | Texto en portugués, inglés o español, con verificación de los números contra el informe; la IA no hace cálculos | **Implementada y verificada** |

---

## 💻 Requisitos del Sistema

### Para Ejecutar el Software
- **Sistema operativo**: Windows 11 o Windows 10 (se recomienda la versión 2004 o posterior).
- **Arquitectura**: procesador x86_64 (64 bits).
- **Memoria RAM**: mínimo de 128 MB (consumo típico en ejecución: ~20 MB).
- **Espacio en disco**: 50 MB disponibles.
- **Entorno de ejecución**: **no se necesita ningún runtime adicional** para usar los formatos nativos (CSV, TSV, DBF, JSON, XML, HTML, ARFF, DIF, YAML).
- *(Opcional)*: R (versión 4.0+) instalado, si desea importar formatos binarios comerciales (`.xlsx`, `.sav`, `.dta`, `.sas7bdat`, `.rds`).

### Para Compilar Desde el Código Fuente
- **Compilador C++**: MinGW-w64 GCC 11.0 o superior. `build.bat` usa [w64devkit 1.23.0](https://github.com/skeeto/w64devkit/releases/tag/v1.23.0) (GCC 14.1), que se descarga por separado y se extrae en `build_tools\w64devkit` (el compilador no está en el repositorio).
- **GNU Binutils**: `windres` para compilar los recursos y el manifiesto High-DPI.
- **Bibliotecas del sistema**: enlazadas estáticamente (`-lgdiplus -lgdi32 -lcomctl32 -lcomdlg32 -lwininet -luser32 -lkernel32`).

---

## ⚡ Instalación y Ejecución Rápida

### 1. Ejecución Directa (Portátil)
El repositorio contiene solo el código fuente: compile primero (paso 3). Después, basta ejecutar el binario generado en `bin/`:
```cmd
bin\DataVance.exe
```

### 2. Instalación con Accesos Directos en Windows
Para crear automáticamente accesos directos en el Escritorio y en el Menú Inicio y copiar el ejecutable a `C:\DataVance`:
```cmd
installer\install.bat
```
*(Para quitar los accesos directos, ejecute `installer\uninstall.bat`)*.

### 3. Compilación Desde el Código Fuente
Descargue [w64devkit 1.23.0](https://github.com/skeeto/w64devkit/releases/tag/v1.23.0) y extráigalo de modo que exista `build_tools\w64devkit\bin\g++.exe`. Después, compile el ejecutable y el conjunto de pruebas con un solo comando:
```cmd
build.bat
```

### 4. Conjunto de Pruebas y Validación Matemática
Para auditar todos los algoritmos estadísticos y las funciones de importación del motor Rio:
```cmd
bin\test_runner.exe
```

---

## 🏛️ Estructura del Repositorio

```text
datavance/
├── bin/                  # (generado por build.bat) DataVance.exe y test_runner.exe
├── build_tools/          # (descargar por separado) w64devkit con MinGW-w64 GCC 14.1
├── docs/                 # Documentación técnica (en portugués)
│   ├── index.md          # Página de navegación e índice
│   ├── manual.md         # El mismo texto del manual del programa
│   ├── README.en.md      # Esta página en inglés
│   └── README.es.md      # Esta página
├── installer/
│   ├── install.bat       # Instala y crea los accesos directos
│   └── uninstall.bat     # Quita los accesos directos
├── src/
│   ├── core/             # Motores matemáticos, distribuciones de probabilidad y traducciones
│   ├── data/             # Motor Rio, datos de ejemplo y E/S
│   ├── resources/        # Icono multirresolución, manifiesto High-DPI y recursos
│   ├── ui/               # Shell Fluent Design, ventana principal y GDI+
│   ├── main.cpp          # Punto de entrada WinMain
│   └── test_runner.cpp   # Conjunto de pruebas automatizadas
├── build.bat             # Script oficial de compilación
├── LICENSE               # Licencia MIT
└── README.md             # Página inicial (en portugués)
```

---

## 📜 Citación y Rigor Científico

**DataVance** se concibió con el compromiso de que cualquier investigador pueda rastrear y verificar la exactitud de los algoritmos utilizados. Al publicar artículos científicos con resultados generados por el software, utilice la cita:

> *DataVance — Statistical Analysis & Intelligence (Windows 11 Edition, 64-bit). Disponible en: https://github.com/LucasCoutoDuarte/DataVance.*

---

## ⚖️ Licencia

Copyright © 2026 **Lucas Couto Duarte**, autor de DataVance.

Distribuido bajo la **[Licencia MIT](../LICENSE)**: el uso es libre, incluso con fines comerciales, y cualquier persona puede usar, copiar, modificar y redistribuir el programa, siempre que mantenga el aviso de copyright y el texto de la licencia. El software se ofrece "tal como está", sin garantías.
