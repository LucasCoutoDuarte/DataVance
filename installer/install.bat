@echo off
setlocal
echo =========================================================================
echo       INSTALADOR DO DATAVANCE PARA WINDOWS 11 (EDICAO C++ 64 BITS)
echo =========================================================================
echo.

set "INSTALL_DIR=C:\DataVance"

if not exist "%INSTALL_DIR%" (
    mkdir "%INSTALL_DIR%"
)

echo Copiando arquivos do programa para %INSTALL_DIR%...
copy /Y "%~dp0..\bin\DataVance.exe" "%INSTALL_DIR%\DataVance.exe"

echo Criando atalho no Menu Iniciar...
powershell -NoProfile -Command "$sh = New-Object -ComObject WScript.Shell; $menu = [Environment]::GetFolderPath('Programs'); $dir = Join-Path $menu 'DataVance'; if (!(Test-Path $dir)) { New-Item -ItemType Directory -Force -Path $dir | Out-Null }; $lnk = $sh.CreateShortcut((Join-Path $dir 'DataVance.lnk')); $lnk.TargetPath = 'C:\DataVance\DataVance.exe'; $lnk.WorkingDirectory = 'C:\DataVance'; $lnk.Description = 'DataVance - Statistical Analysis & Intelligence (Windows 11 Edition - C++)'; $lnk.Save()"

echo Criando atalho na Area de Trabalho...
powershell -NoProfile -Command "$sh = New-Object -ComObject WScript.Shell; $desktop = [Environment]::GetFolderPath('Desktop'); $lnk = $sh.CreateShortcut((Join-Path $desktop 'DataVance.lnk')); $lnk.TargetPath = 'C:\DataVance\DataVance.exe'; $lnk.WorkingDirectory = 'C:\DataVance'; $lnk.Description = 'DataVance - Statistical Analysis & Intelligence (Windows 11 Edition - C++)'; $lnk.Save()"

echo.
echo =========================================================================
echo  INSTALACAO CONCLUIDA COM SUCESSO!
echo  O DataVance ja pode ser aberto pelo Menu Iniciar ou Area de Trabalho.
echo =========================================================================
pause
