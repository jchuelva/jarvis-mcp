# JARVIS — agendas locales, siguiente módulo

Prioridades de cobertura: **Fuengirola, Sevilla, Cádiz, Madrid y París**.

La v0.15 tiene memoria de ciudad y consulta de establecimientos mapeados; no confirma conciertos, horarios, aforos o exposiciones vigentes. La agenda fechada requiere fuentes verificadas.

| Ciudad | Fuente inicial | Tipo |
|---|---|---|
| Fuengirola | https://www.fuengirola.es/concejalia/concejalia-de-cultura/ | Agenda y actividades municipales |
| Sevilla | https://icas.sevilla.org/agenda | Agenda del Instituto de la Cultura y las Artes |
| Cádiz | https://institucional.cadiz.es/eventos | Agenda municipal; complementar con https://visitasespaciosculturales.cadiz.es/AytoCadiz/ |
| Madrid | https://datos.madrid.es/dataset/300107-0-agenda-actividades-eventos | Datos abiertos, actualización diaria |
| París | https://opendata.paris.fr/explore/dataset/que-faire-a-paris-/information/ | Agenda participativa, datos abiertos ODbL |

## Requisitos
- Música en directo, conciertos, exposiciones, museos, cine, teatro y actividades; karting y tiendas de recuerdos como lugares, no eventos.
- Diferenciar actividades con horario y fecha publicados de espacios disponibles sin agenda.
- No declarar una actividad vigente si la fuente no da una fecha o el dato es antiguo.
- Guardar solo la información factual necesaria, atribución y vínculo al evento. No copiar descripciones extensas.
- Iniciar una consulta según la ciudad recordada; si es distinta de las ciudades con fuente, indicar cobertura no disponible.
- Reconocimiento musical ambiental: pendiente de una alternativa gratuita y verificada. Solo bajo pedido explícito, no escucha continua.

Estado: fuentes identificadas, integración de agenda fechada pendiente.