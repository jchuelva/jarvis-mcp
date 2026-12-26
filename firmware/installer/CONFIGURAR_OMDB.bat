@echo off
setlocal
cd /d "%~dp0"
title Configurar OMDb - SOLO si no estaba guardado
echo Usar solo si JARVIS indica que no tiene clave persistente.
python configurar_jarvis.py --configurar
if errorlevel 1 echo ERROR. No repitas la escritura sin revisar el mensaje.
pause
