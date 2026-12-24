@echo off
setlocal enabledelayedexpansion
echo ========================================================
echo  Compilando DataVance C++ para Windows 11 (64 bits)
echo ========================================================

cd /d "%~dp0"
set PATH=%~dp0build_tools\w64devkit\bin;%PATH%
set CXXFLAGS=-O2 -finput-charset=UTF-8 -fexec-charset=UTF-8 -I src\core -I src\data -I src\ui

rem Modulos usados pelo programa e pela suite de testes
set MODULOS=^
  core\distributions ^
  core\anova ^
  core\mean_tests ^
  core\regression ^
  core\nonparametric ^
  core\normality ^
  core\descriptive ^
  core\multivariate ^
  core\i18n ^
  core\i18n_text_ui ^
  core\i18n_text_reports ^
  core\i18n_text_data ^
  core\i18n_text_charts ^
  core\i18n_text_ai ^
  core\i18n_manual_pt ^
  core\i18n_manual_en ^
  core\i18n_manual_es ^
  core\ai_json ^
  core\ai_config ^
  core\ai_prompts ^
  core\ai_client ^
  data\file_io ^
  data\rio ^
  ui\chart_renderer

rem Modulos so da interface
set MODULOS_GUI=ui\main_window ui\main_shell ui\ai_panel main

if not exist bin mkdir bin

echo [1/4] Compilando recursos e icones...
pushd src\resources
windres resource.rc -O coff -o resource.o || (popd & goto erro)
popd

echo [2/4] Compilando modulos C++...
set OBJS=
for %%M in (%MODULOS%) do (
    g++ %CXXFLAGS% -c src\%%M.cpp -o src\%%M.o || goto erro
    set OBJS=!OBJS! src\%%M.o
)
set OBJS_GUI=
for %%M in (%MODULOS_GUI%) do (
    g++ %CXXFLAGS% -c src\%%M.cpp -o src\%%M.o || goto erro
    set OBJS_GUI=!OBJS_GUI! src\%%M.o
)

echo [3/4] Vinculando executavel nativo DataVance...
g++ -O2 -s -mwindows -static -static-libgcc -static-libstdc++ !OBJS_GUI! !OBJS! src\resources\resource.o ^
  -lgdiplus -lgdi32 -lcomctl32 -lcomdlg32 -lwininet -lcrypt32 -luser32 -lkernel32 ^
  -o bin\DataVance.exe || goto erro

echo [4/4] Compilando suite de testes de validacao...
g++ %CXXFLAGS% -s -static -static-libgcc -static-libstdc++ src\test_runner.cpp !OBJS! ^
  -lgdiplus -lgdi32 -luser32 -lcomctl32 -lwininet -lcrypt32 -lws2_32 ^
  -o bin\test_runner.exe || goto erro

echo ========================================================
echo  SUCESSO! Executaveis gerados:
echo    - bin\DataVance.exe   [Interface Grafica Windows 11]
echo    - bin\test_runner.exe [Suite de Testes de Validacao]
echo ========================================================
exit /b 0

:erro
echo ========================================================
echo  ERRO NA COMPILACAO!
echo ========================================================
exit /b 1
