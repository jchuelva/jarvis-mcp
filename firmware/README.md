# JARVIS — Firmware experimental v0.2

Placa única: Spotpear ESP32-S3 1.28 BOX, N16R8, pantalla redonda GC9A01, códec ES8311, firmware base XiaoZhi 2.4.2 (commit e8d8a4010788afd60f0c8aa3b2e3d0a7bb8f02e5).

Esta primera fase añade herramientas MCP directamente en el ESP32, sin un servidor externo:
- tiempo actual y previsión de Fuengirola y Sevilla (Open-Meteo);
- cinco titulares recientes nacionales/locales (Google News RSS; solo titulares);
- aumento/reducción de volumen;
- diagnóstico de WakeNet Jarvis: contadores, niveles de señal y estado del detector, sin guardar muestras de sonido.

v0.2: ganancia inicial de micrófono 18 dB (antes 30), umbral WakeNet 0.52, diagnóstico de muestras cercanas a saturación y herramienta explícita ajustar_microfono para calibrar sin reflashear. No afirma corregir todavía el fallo de activación. Hay que validar el binario en el dispositivo y leer los logs. La voz se configura en XiaoZhi; es-ES en la compilación configura recursos de interfaz, no fuerza el timbre del TTS.

Pendientes: fútbol (datos y credencial/cobertura), MP3 microSD/ID3/controles por voz mientras suena música (hay que confirmar pines y controlador de la tarjeta), ojos animados. No se incluye música ni se descarga.

## Compilación
La acción compila solo la variante Spotpear con ESP-IDF 6.0.2, a partir de código upstream fijado y un overlay. El resultado que se debe revisar es el binario de aplicación, NO una imagen completa. No se distribuye ningún backup ni credencial. No flashear hasta comprobar tamaño, versión, tabla de particiones, eFuses de seguridad, SHA y slot activo. El backup actual tiene 16 MiB. El paquete de recursos del usuario debe conservarse.
