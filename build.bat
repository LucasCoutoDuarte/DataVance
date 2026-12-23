@echo off
setlocal
echo ========================================================
echo  Compilando DataVance C++ para Windows 11 (64 bits)
echo ========================================================

set PATH=%~dp0build_tools\w64devkit\bin;%PATH%

if not exist bin mkdir bin

echo [1/4] Compilando recursos e icones...
cd src\resources
windres resource.rc -O coff -o resource.o
cd ..\..

echo [2/4] Compilando modulos C++...
g++ -O2 -c src\core\distributions.cpp -o src\core\distributions.o -I src\core
g++ -O2 -c src\core\anova.cpp -o src\core\anova.o -I src\core
g++ -O2 -c src\core\mean_tests.cpp -o src\core\mean_tests.o -I src\core
g++ -O2 -c src\core\regression.cpp -o src\core\regression.o -I src\core
g++ -O2 -c src\core\nonparametric.cpp -o src\core\nonparametric.o -I src\core
g++ -O2 -c src\core\normality.cpp -o src\core\normality.o -I src\core
g++ -O2 -c src\core\descriptive.cpp -o src\core\descriptive.o -I src\core
g++ -O2 -c src\core\multivariate.cpp -o src\core\multivariate.o -I src\core
g++ -O2 -c src\data\file_io.cpp -o src\data\file_io.o -I src\data
g++ -O2 -c src\data\rio.cpp -o src\data\rio.o -I src\data
g++ -O2 -c src\ui\chart_renderer.cpp -o src\ui\chart_renderer.o -I src\ui -I src\core
g++ -O2 -c src\ui\main_window.cpp -o src\ui\main_window.o -I src\ui -I src\core -I src\data
g++ -O2 -c src\ui\main_shell.cpp -o src\ui\main_shell.o -I src\ui -I src\core -I src\data
g++ -O2 -c src\main.cpp -o src\main.o -I src\ui -I src\core -I src\data

echo [3/4] Vinculando executavel nativo DataVance...
g++ -O2 -s -mwindows -static -static-libgcc -static-libstdc++ ^
  src\main.o ^
  src\ui\main_window.o ^
  src\ui\main_shell.o ^
  src\ui\chart_renderer.o ^
  src\data\rio.o ^
  src\data\file_io.o ^
  src\core\multivariate.o ^
  src\core\descriptive.o ^
  src\core\normality.o ^
  src\core\nonparametric.o ^
  src\core\regression.o ^
  src\core\mean_tests.o ^
  src\core\anova.o ^
  src\core\distributions.o ^
  src\resources\resource.o ^
  -lgdiplus -lgdi32 -lcomctl32 -lcomdlg32 -lwininet -luser32 -lkernel32 ^
  -o bin\DataVance.exe

echo [4/4] Compilando suite de testes de validacao...
g++ -O2 -s -static -static-libgcc -static-libstdc++ ^
  src\test_runner.cpp ^
  src\ui\chart_renderer.o ^
  src\data\rio.o ^
  src\data\file_io.o ^
  src\core\multivariate.o ^
  src\core\descriptive.o ^
  src\core\normality.o ^
  src\core\nonparametric.o ^
  src\core\regression.o ^
  src\core\mean_tests.o ^
  src\core\anova.o ^
  src\core\distributions.o ^
  -lgdiplus -lgdi32 -luser32 -lcomctl32 -lwininet ^
  -o bin\test_runner.exe

if %ERRORLEVEL% EQU 0 (
    echo ========================================================
    echo  SUCESSO! Executaveis gerados:
    echo    - bin\DataVance.exe   [Interface Grafica Windows 11]
    echo    - bin\test_runner.exe [Suite de Testes de Validacao]
    echo ========================================================
) else (
    echo ========================================================
    echo  ERRO NA COMPILACAO!
    echo ========================================================
)
