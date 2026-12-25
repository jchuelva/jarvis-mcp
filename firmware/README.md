# JARVIS — Firmware experimental v0.3

Placa única: Spotpear ESP32-S3 1.28 BOX, N16R8, pantalla redonda GC9A01, códec ES8311, firmware base XiaoZhi 2.4.2 (commit e8d8a4010788afd60f0c8aa3b2e3d0a7bb8f02e5).

Esta primera fase añade herramientas MCP directamente en el ESP32, sin un servidor externo:
- tiempo actual y previsión de Fuengirola y Sevilla (Open-Meteo);
- cinco titulares recientes nacionales/locales (Google News RSS; solo titulares);
- aumento/reducción de volumen;
- diagnóstico de WakeNet Jarvis: contadores, niveles de señal y estado del detector, sin guardar muestras de sonido.

v0.2: ganancia inicial de micrófono 18 dB (antes 30), umbral WakeNet 0.52, diagnóstico de muestras cercanas a saturación y herramienta explícita ajustar_microfono para calibrar sin reflashear. Activación YARVIS confirmada por el usuario en dispositivo real con v0.2. v0.3 preserva exactamente los ajustes y parches de audio de v0.2. La voz se configura en XiaoZhi; es-ES en la compilación configura recursos de interfaz, no fuerza el timbre del TTS.

v0.3: calendario de Sevilla FC, Real Betis, selección masculina española y LaLiga mediante consulta HTTPS directa al endpoint público no documentado de ESPN, sin claves ni servidor adicional. Muestra hasta cinco próximos partidos de un equipo o doce de LaLiga en los próximos 14 días, horas peninsulares, horario pendiente si la fuente no lo confirma. Descarta partidos pasados, acabados y aplazados. El lector analiza un partido por vez para limitar memoria. La disponibilidad y formato de ESPN no están garantizados; el robot informa de los fallos. El acceso real se comprueba en CI y requiere validación física.\n\nPendientes: MP3 microSD/ID3/controles por voz mientras suena música (hay que confirmar pines y controlador de la tarjeta), ojos animados. No se incluye música ni se descarga.

## Compilación
La acción compila solo la variante Spotpear con ESP-IDF 6.0.2, a partir de código upstream fijado y un overlay. El resultado que se debe revisar es el binario de aplicación, NO una imagen completa. No se distribuye ningún backup ni credencial. No flashear hasta comprobar tamaño, versión, tabla de particiones, eFuses de seguridad, SHA y slot activo. El backup actual tiene 16 MiB. El paquete de recursos del usuario debe conservarse.
