@echo off
setlocal
echo =========================================================================
echo              DESINSTALADOR DO DATAVANCE - WINDOWS 11
echo =========================================================================
echo.

echo Removendo atalhos...
powershell -NoProfile -Command "$desktop = [Environment]::GetFolderPath('Desktop'); $dlnk = Join-Path $desktop 'DataVance.lnk'; if (Test-Path $dlnk) { Remove-Item $dlnk -Force }"
powershell -NoProfile -Command "$menu = [Environment]::GetFolderPath('Programs'); $dir = Join-Path $menu 'DataVance'; if (Test-Path $dir) { Remove-Item $dir -Recurse -Force }"

echo Desinstalacao concluida.
pause
