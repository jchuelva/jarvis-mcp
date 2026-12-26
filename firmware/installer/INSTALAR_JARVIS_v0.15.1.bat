@echo off
setlocal
cd /d "%~dp0"
title Cesped Company - Instalador JARVIS v0.15.1
echo Cierra antes el monitor serie. Conserva C:\BALL\firmware_backup.bin.
echo No pide la clave otra vez; conserva NVS y configuracion V0.15.
python configurar_jarvis.py
if errorlevel 1 echo ERROR. No repitas la escritura sin revisar el mensaje.
pause
