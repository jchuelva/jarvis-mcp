# JARVIS — Firmware experimental v0.6

Placa única: Spotpear ESP32-S3 1.28 BOX, N16R8, pantalla redonda GC9A01, códec ES8311, firmware base XiaoZhi 2.4.2 (commit e8d8a4010788afd60f0c8aa3b2e3d0a7bb8f02e5).

Esta primera fase añade herramientas MCP directamente en el ESP32, sin un servidor externo:
- tiempo actual y previsión de Fuengirola y Sevilla (Open-Meteo);
- cinco titulares recientes nacionales/locales (Google News RSS; solo titulares);
- aumento/reducción de volumen;
- diagnóstico de WakeNet Jarvis: contadores, niveles de señal y estado del detector, sin guardar muestras de sonido.

v0.2: ganancia inicial de micrófono 18 dB (antes 30), umbral WakeNet 0.52, diagnóstico de muestras cercanas a saturación y herramienta explícita ajustar_microfono para calibrar sin reflashear. Activación YARVIS confirmada por el usuario en dispositivo real con v0.2. v0.3 preserva exactamente los ajustes y parches de audio de v0.2. La voz se configura en XiaoZhi; es-ES en la compilación configura recursos de interfaz, no fuerza el timbre del TTS.

v0.3: calendario de Sevilla FC, Real Betis, selección masculina española y LaLiga mediante consulta HTTPS directa al endpoint público no documentado de ESPN, sin claves ni servidor adicional. Muestra hasta cinco próximos partidos de un equipo o doce de LaLiga en los próximos 14 días, horas peninsulares, horario pendiente si la fuente no lo confirma. Descarta partidos pasados, acabados y aplazados. El lector analiza un partido por vez para limitar memoria. La disponibilidad y formato de ESPN no están garantizados; el robot informa de los fallos. El acceso real se comprueba en CI y requiere validación física.

v0.4: lente roja original de 176×176 píxeles en pantalla circular de 240×240 con tres intensidades: espera, escucha y habla. Sustituye los emojis sin cambiar los recursos ni los ajustes de audio; conserva estado, subtítulos y alertas. Consulta de LaLiga con alternativas de consulta si falla la petición principal. El test real de v0.3 confirmó Sevilla, Betis y España, pero LaLiga respondió HTTP 400. La corrección se verifica en CI y en el dispositivo.

v0.5: modo No molestar local con horario diario por defecto 23:00–08:00 (Europe/Madrid, CET/CEST), cruza medianoche, guarda un único valor NVS, conserva horario al reiniciar, herramientas MCP consultar/cambiar/activar. Bloquea la activación por wake-word durante el horario y deja intacta la activación táctil y conversación posterior. El bucle principal actualiza el detector cada transición de horario; si llega una detección al límite, se rechaza sin pitido ni conexión. Si aún no hay hora sincronizada, el modo habilitado bloquea la activación por voz hasta sincronizar, pero permite tocar. Se recupera UTC del reloj de XiaoZhi que suma un desplazamiento del servidor; la presentación de la hora original no se cambia. Las pruebas de lógica (cruce de medianoche, límites exactos, cambio CET/CEST, persistencia simulada y rechazo de horarios erróneos) pasaron; falta validación física. La prueba real de v0.4 volvió a confirmar Sevilla, Betis y España; el endpoint general de LaLiga siguió devolviendo 400.

v0.6: modo visual HAL de pantalla limpia: lente roja ampliada a 224×224 píxeles en pantalla circular de 240×240, fondo negro; durante espera, escucha, conexión, habla y No molestar se ocultan reloj, iconos, barras, subtítulos y previsualizaciones. Se conservan el toque, audio, detección YARVIS, hora y horario No molestar de v0.5. Las pantallas de configuración, activación y errores pueden mostrar el texto necesario y las alertas de batería crítica se mantienen. El usuario debe verificar en el dispositivo la visibilidad y que las alertas se superponen correctamente.

Pendientes: voz grave castellana (servicio TTS de XiaoZhi, selección de timbre desde su consola; no prometer réplica exacta de actor), MP3 microSD/ID3 y control mediante voz durante reproducción (confirmar hardware y controlador), cine y series (datos oficiales personales de IMDb en microSD, TMDB en línea si el usuario autoriza su clave gratuita), memoria de títulos y preferencias, filmografías, reparto y puntuaciones IMDb reales indicando fecha si están desactualizadas. No se incluye música ni se descarga.

## Compilación
La acción compila solo la variante Spotpear con ESP-IDF 6.0.2, a partir de código upstream fijado y un overlay. El resultado que se debe revisar es el binario de aplicación, NO una imagen completa. No se distribuye ningún backup ni credencial. No flashear hasta comprobar tamaño, versión, tabla de particiones, eFuses de seguridad, SHA y slot activo. El backup actual tiene 16 MiB. El paquete de recursos del usuario debe conservarse.
