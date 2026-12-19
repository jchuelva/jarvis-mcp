# Jarvis MCP
Servidor experimental para XiaoZhi: tiempo de Fuengirola (Open-Meteo), titulares locales y nacionales (Google News RSS), fútbol (football-data.org). Sin tenis.

## Despliegue
Construir el Dockerfile en un alojamiento que permita procesos persistentes y WebSocket saliente. Configurar MCP_ENDPOINT y FOOTBALL_DATA_TOKEN como secretos del alojamiento, nunca en Git. No hay alojamiento contratado ni desplegado todavía. GitHub Actions no es un servidor permanente.

## Prueba
Instalar requirements.txt y ejecutar python jarvis.py con las variables de entorno configuradas. Verificar Connected en XiaoZhi y solicitar cada herramienta. Desactivar Weather oficial si compite con la herramienta nueva. La cobertura de selección y competiciones depende del plan de football-data.org. No se ha probado aún con el dispositivo real.
