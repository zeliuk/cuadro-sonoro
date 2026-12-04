# API del prototipo: endpoints y ejemplos

Este catálogo describe las once operaciones implementadas en `backend/main.py`. Todas salvo `/health` requieren el identificador del cuadro en Bearer como selector de ámbito, no como autenticación. Cualquier identificador válido crea o recupera automáticamente su registro. API y cliente directo calculan el mismo SHA-256 UTF-8 para aislar datos y medios; los huecos son `0`, `1`, `2` en HTTP y «01», «02», «03» en la interfaz. No hay usuarios ni lista de cuadros autorizados: quien use un identificador puede leer y cambiar ese ámbito por API. Por decisión expresa de Carlos, RTDB/Storage permiten además lectura sin sesión a quien conozca las URLs concretas, mientras sus reglas bloquean listados y escrituras públicas. Ver [Firebase](../firebase/README.md).

## Arranque y variables para los ejemplos

Sigue primero [backend/README.md](../backend/README.md). Desde la raíz, con `.venv` activado, la API arrancada y `backend/.env` generado:

```bash
export API_BASE='http://127.0.0.1:8000'
export FRAME_ID='mi-cuadro-prueba'
```

El identificador del cuadro tiene entre 1 y 128 caracteres ASCII: letra o número inicial, seguidos de letras, números, guion o guion bajo. `mi-cuadro-prueba` es válido. No es un secreto; la cabecera Bearer solo conserva el transporte existente y no concede ni comprueba permisos. En Swagger, «Authorize» recibe el identificador sin el prefijo `Bearer`. Después, `unset FRAME_ID` lo retira de esa terminal.

Las operaciones de cuadro requieren `Authorization: Bearer ...` con un identificador válido. Ausente o mal formado: 401. El primer `GET /state` crea `slots` y `jobs` vacíos y `home_image: null`; las peticiones posteriores recuperan el mismo estado. Identificadores distintos generan ámbitos independientes. Las validaciones del cuerpo producen 422, con detalles de Pydantic. Los ejemplos de respuesta son ilustrativos; IDs y tiempos reales cambian.

| Método | Ruta | Acceso | Uso |
|---|---|---|---|
| GET | `/health` | Público | Proceso y presencia de configuración. |
| POST | `/search` | Bearer del cuadro | Buscar candidatos en YouTube. |
| POST | `/stations/search` | Bearer del cuadro | Buscar emisoras en Radio Browser. |
| POST | `/imports` | Bearer del cuadro | Crear una tarea en el ámbito del cuadro. |
| GET | `/state` | Bearer del cuadro | Consultar sus huecos y tareas. |
| POST | `/jobs/{job_id}/cancel` | Bearer del cuadro | Solicitar cancelación de una tarea propia. |
| POST | `/stations` | Bearer del cuadro | Guardar una radio en un hueco propio. |
| DELETE | `/slots/{slot}` | Bearer del cuadro | Vaciar un hueco y cancelar sus tareas. |
| GET | `/media/{slot}` | Bearer del cuadro | Obtener URL de escucha e imagen del cuadro. |
| POST | `/home-image` | Bearer del cuadro | Guardar la imagen de reposo optimizada en Storage. |
| DELETE | `/home-image` | Bearer del cuadro | Restaurar la imagen predefinida y limpiar medios huérfanos. |

Documentación automática: [Swagger](http://127.0.0.1:8000/docs), [ReDoc](http://127.0.0.1:8000/redoc) y [OpenAPI](http://127.0.0.1:8000/openapi.json). Se incluye también el [esquema exportado del prototipo](openapi.prototype.json). No son endpoints de control del ESP32.

## GET /health

```bash
curl -sS "$API_BASE/health"
```

Respuesta 200 sin nube:

```json
{"ok":true,"storage_configured":false,"durable_state":false}
```

`storage_configured` indica que hay un nombre de bucket en el entorno; `durable_state` que hay una URL RTDB y se ha seleccionado ese modo. No verifican permisos, existencia de recursos, descarga ni subida. El inicio del proceso puede fallar si se configuró una nube inaccesible.

## POST /search

Busca hasta cinco resultados mediante `yt-dlp` (`ytsearch5`) a partir de artista y título. Devuelve candidatos planos con ID, título, canal, duración y miniatura; filtra IDs inválidos, emisiones en directo y duraciones superiores a 15 minutos. No descarga audio ni modifica huecos. No descarga audio ni requiere la clave RapidAPI. La extracción depende del acceso de red del backend a YouTube; fallo o timeout: 502. En Docker se instala Deno y `yt-dlp-ejs` para la extracción JavaScript. Las pruebas automatizadas sustituyen yt-dlp.

| Campo JSON | Tipo | Restricción |
|---|---|---|
| `artist` | string | Entre 1 y 120 caracteres. |
| `title` | string | Entre 1 y 160 caracteres. |

```bash
curl -sS "$API_BASE/search" \
  -H "Authorization: Bearer $FRAME_ID" \
  -H 'Content-Type: application/json' \
  -d '{"artist":"Weezer","title":"Island in the Sun"}'
```

Forma de respuesta 200 (ID y datos sintéticos, no una disponibilidad acreditada):

```json
{"results":[{"id":"abcdefghijk","title":"Título del resultado","artist":"Canal","duration":214,"image":"https://i.ytimg.com/vi/abcdefghijk/mqdefault.jpg"}]}
```

Puede haber una lista vacía o duración desconocida. 502 significa que la fuente o la búsqueda fallaron; no implica un problema de Firebase. Una búsqueda correcta no prueba que la descarga vaya a funcionar desde otro entorno de red.

## POST /stations/search

Busca hasta 12 emisoras por nombre y, opcionalmente, país. El backend consulta Radio Browser con timeout de 12 segundos, pide excluir estaciones marcadas como caídas y descarta resultados sin nombre o sin URL HTTPS válida. No abre ni prueba las URL devueltas. Radio Browser es un directorio comunitario sin garantía de disponibilidad; su respuesta no acredita que el stream siga activo o sea compatible con el navegador o el ESP32.

| Campo JSON | Tipo | Restricción |
|---|---|---|
| `name` | string | Entre 1 y 100 caracteres. |
| `country` | string o null | Opcional, máximo 100 caracteres. |

```bash
curl -sS "$API_BASE/stations/search" \
  -H "Authorization: Bearer $FRAME_ID" \
  -H 'Content-Type: application/json' \
  -d '{"name":"Radio Nacional","country":"Spain"}'
```

Respuesta 200: `{"results":[{"stationuuid":"id-radio","name":"Radio Nacional","country":"Spain","url":"https://stream.example/radio","favicon":null,"homepage":null,"codec":"MP3","bitrate":128}]}`. Los valores son ilustrativos. Puede devolver cero resultados. 401 si falta o no es válido el identificador; 422 para cuerpo no válido; 502 si Radio Browser falla o no responde. La búsqueda no modifica el estado del cuadro.

## POST /imports

Crea una tarea, sin esperar a que termine. Requiere `RAPIDAPI_KEY`, `RAPIDAPI_USERNAME` y Firebase Storage accesible en backend. Al procesarla, el backend solicita el enlace MP3 de `youtube-mp36.p.rapidapi.com` con el ID seleccionado, descarga el audio con los encabezados `X-RUN` (MD5 del username) y `User-Agent`, y valida formato MP3, duración máxima de 15 minutos y tamaño máximo de 40 MiB. La clave y username nunca se envían al navegador. La conversión puede consumir cuota según el plan RapidAPI. La búsqueda se mantiene en yt-dlp. La integración con la API de RapidAPI y Firebase real no se ha probado en esta variante.

| Campo JSON | Tipo | Restricción |
|---|---|---|
| `slot` | integer | 0, 1 o 2. |
| `source_id` | string | ID del resultado, exactamente 11 caracteres de letras, números, `_` o `-`. |
| `title` | string | Entre 1 y 200 caracteres. |
| `artist` | string | Entre 1 y 200 caracteres. |

El siguiente ID es sintético: sustituirlo por uno seleccionado realmente en `/search` antes de ejecutar una importación real.

```bash
curl -sS "$API_BASE/imports" \
  -H "Authorization: Bearer $FRAME_ID" \
  -H 'Content-Type: application/json' \
  -d '{"slot":0,"source_id":"abcdefghijk","title":"Título elegido","artist":"Artista elegido"}'
```

Forma de respuesta 202:

```json
{"slot":0,"source_id":"abcdefghijk","title":"Título elegido","artist":"Artista elegido","id":"id-de-tarea","status":"queued","percent":null,"message":"Esperando turno","created_at":1700000000.0}
```

Errores: 503 si falta `RAPIDAPI_KEY`, `RAPIDAPI_USERNAME` o Firebase Storage; 409 si el cuadro ya tiene una tarea activa, incluso en otro hueco; 422 si el cuerpo no cumple restricciones; 429 si se alcanza la frecuencia/concurrencia global. RapidAPI puede rechazar o no encontrar una conversión; en ese caso la tarea termina en error y la selección anterior se mantiene. No hay clave de idempotencia: repetir una petición después de acabar/cancelar puede crear una nueva conversión y consumir cuota.
La selección anterior se conserva hasta completar audio, imagen y publicación. Estados: `queued`, `downloading`, `processing`, `uploading`, `ready`, `error`, `cancelled`. `percent` puede ser `null` y, en descarga, `estimated` puede marcar una estimación. El porcentaje es de la etapa, no del proceso completo. `attempts` cuenta ejecuciones iniciadas; `recoveries` cuenta recuperaciones tras caída (máximo dos).

En caso de `error`, la API devuelve un mensaje general para la interfaz. Para identificar la causa técnica, consulta los logs de Uvicorn o `docker compose logs -f api` y busca `import_checkpoint`. Los detalles se redactan para omitir URLs e identificadores del cuadro. La guía del backend describe cada etapa.

## GET /state

```bash
curl -sS "$API_BASE/state" \
  -H "Authorization: Bearer $FRAME_ID"
```

Respuesta inicial 200:

```json
{"slots":{},"jobs":{},"home_image":null}
```

Los huecos se indexan por `slot-0`, `slot-1`, `slot-2`; las tareas por su `id`. Una canción lista contiene `id`, `kind: "song"`, `title`, `artist`, `source_id`, `duration`, `audio_key`, `image_key` y `created_at`. Una emisora contiene `id`, `kind: "station"`, `title`, `artist` y `url`. `home_image` es `null` mientras se use la imagen predefinida; al elegir una incluye `image_key` y `image_url` del JPEG optimizado. El estado corresponde al identificador Bearer. En Firebase, `slots` y `home_image` se leen sin autenticación; las tareas no se incluyen en esas rutas públicas.

Las tareas incluyen los datos de solicitud, estado, mensaje, porcentaje y marcas temporales que se hayan publicado. La web consulta esta ruta cada 2,5 s mientras haya una importación activa y cada 120 s en reposo; pausa en segundo plano y consulta al volver. La maqueta de solo lectura consulta cada 60 s mientras está visible. No hay SSE ni un endpoint de consulta individual de tarea implementado; usar `jobs[job_id]`. La poda actual conserva un número limitado de tareas finalizadas y aún debe revisarse.

## POST /jobs/{job_id}/cancel

En la terminal, define `JOB_ID` con el `id` devuelto por `/imports`. Para probar el caso 404 puede usarse el ID sintético siguiente:

```bash
export JOB_ID='tarea-inexistente-de-prueba'
curl -sS -X POST "$API_BASE/jobs/$JOB_ID/cancel" \
  -H "Authorization: Bearer $FRAME_ID"
```

200: `{"ok":true}` si la tarea existe; 404: `{"detail":"Tarea no encontrada."}` si no existe. Si está activa, escribe `cancelled` en el estado durable; el worker consulta ese estado antes de publicar y las actualizaciones tardías no cambian un estado terminal. Tras reiniciar, una tarea cancelada permanece cancelada. Una respuesta 200 no prueba que los objetos remotos ya se hayan eliminado; la limpieza los retira cuando no están publicados ni hay trabajo vigente. Si ya es terminal, devuelve `ok` sin revertir una canción publicada.

Para reintentar manualmente, la interfaz vuelve a llamar a `/imports` con los datos originales y obtiene un ID nuevo. No hay endpoint `/retry`. Tareas y cancelación están aisladas por cuadro. Con una instancia y un worker, una caída durante descarga, preparación o subida reencola hasta dos veces desde cero; después queda en `error` y el mensaje pide cancelar y volver a elegir. Un apagado ordenado deja el trabajo en cola sin marcarlo como cancelado.

## POST /stations

Guarda una emisora en el hueco. Acepta URL manual o los metadatos de la selección de Radio Browser; no comprueba el contenido del stream. El campo opcional `logo_data` permite enviar una imagen propia como Data URL (`data:image/png;base64,...`, JPEG, WebP, GIF o SVG), con máximo 2 MiB decodificados. Si se envía, tiene prioridad sobre `favicon`. Si se recibe `favicon` y Firebase Storage está configurado, el backend descarga el logo con validación HTTPS/destino público, límite de 2 MiB y hasta tres redirecciones; un fallo de transporte temporal se reintenta una vez. Los SVG se rasterizan en el backend con referencias externas bloqueadas. La imagen se normaliza a JPEG 480 × 480: se recortan márgenes transparentes o claramente uniformes y se estira para llenar el cuadrado, aunque se deforme si el original no es cuadrado. RTDB guarda la URL normalizada en `favicon` y su clave interna en `favicon_key`, que usa la limpieza de medios. Si no se puede normalizar, la emisora se guarda igualmente con el logo original cuando exista y la respuesta incluye `logo_normalized: false` y un `logo_warning` seguro, sin URL. Puede sustituir el registro anterior; después intenta eliminar medios sin referencias.

| Campo JSON | Tipo | Restricción |
|---|---|---|
| `slot` | integer | 0, 1 o 2. |
| `title` | string | Entre 1 y 100 caracteres. |
| `url` | string | Máximo 1000 caracteres; HTTPS con hostname y sin usuario/contraseña. |
| `stationuuid`, `country`, `homepage`, `favicon`, `codec` | string o null | Metadatos opcionales del directorio; `favicon` HTTPS, máximo 1000 caracteres. |
| `logo_data` | string o null | Opcional; Data URL base64 PNG, JPEG, WebP, GIF o SVG, máximo 2 MiB decodificados (2 800 000 caracteres). Si existe, se procesa en lugar de `favicon`. |
| `bitrate` | integer o null | Opcional, entre 0 y 100000. |

Ejemplo sintético para comprobar el contrato en **desarrollo local**; el enlace no es una emisora funcional:

```bash
curl -sS "$API_BASE/stations" \
  -H "Authorization: Bearer $FRAME_ID" \
  -H 'Content-Type: application/json' \
  -d '{"slot":2,"title":"Radio de prueba local","url":"https://example.org/stream.mp3"}'
```

200: `{"ok":true,"logo_normalized":true,"logo_warning":null,"deleted_objects":0,"cleanup_pending":false}`. Sin logo recibido, `logo_normalized` y `logo_warning` son `null`; si falla, `logo_normalized` es `false` y `logo_warning` explica el motivo sin incluir URLs. Puede incluir medios eliminados/pendientes de limpieza. 409 si el cuadro tiene una importación activa. 422 si no cumple las restricciones. El backend no obtiene ni prueba la URL de streaming; aceptar su forma no acredita reproducción. La descarga opcional del logo solo obtiene una imagen HTTPS pública; un fallo no impide guardar la emisora. La compatibilidad real del stream aún debe validarse.

## DELETE /slots/{slot}

Modifica datos. Ejecutar el siguiente ejemplo solo sobre el hueco local de prueba del apartado anterior:

```bash
curl -sS -X DELETE "$API_BASE/slots/2" \
  -H "Authorization: Bearer $FRAME_ID"
```

200: `{"ok":true,"deleted_objects":2,"cleanup_pending":false}`; el contador puede ser 0. Vaciar un hueco ya vacío también devuelve 200 y reintenta la limpieza de objetos huérfanos del cuadro. 422 para índices fuera de 0–2. Cancela durablemente las tareas relacionadas, retira la selección y elimina de Storage todo objeto del cuadro que ya no esté referenciado por otro hueco ni pertenezca a una importación activa. Si Firebase falla, `cleanup_pending` es `true`; la limpieza se reintenta al reiniciar, al vaciar otro hueco, al terminar una importación y cada cinco minutos mientras el worker está inactivo. El reproductor local se detiene al vaciar su favorito; no hay hardware ni seguimiento de reproducciones del ESP32 todavía.

## GET /media/{slot}

```bash
curl -sS "$API_BASE/media/0" \
  -H "Authorization: Bearer $FRAME_ID"
```

200 para una emisora:

```json
{"audio_url":"https://example.org/stream.mp3","image_url":null}
```

Para una canción, devuelve URLs directas estables de Storage, legibles sin sesión mientras siga vigente la regla de acceso por URL conocida. Ejemplo ficticio de la forma de `audio_url`: `https://firebasestorage.googleapis.com/v0/b/example-sonoro.firebasestorage.app/o/private%2Fframes%2F<sha256>%2F<job>%2Faudio.mp3?alt=media`. Cualquiera que conozca esta URL podrá descargar el archivo. La ruta devuelve JSON, no el MP3: abrir `audio_url` en el reproductor del navegador, que hace su petición directa. No envía comandos al ESP32. Un hueco sin contenido devuelve 404: `{"detail":"Espacio vacío."}`.

El endpoint sigue recibiendo el Bearer para seleccionar el registro del cuadro, pero construir la URL no contacta Firebase ni firma un enlace temporal. Se requiere `FIREBASE_STORAGE_BUCKET`; sin bucket responde 503. El ESP32 no depende de este endpoint durante la reproducción: obtiene `audio_key` desde RTDB y forma la URL directa descrita en [Firebase](../firebase/README.md). Un hueco sin contenido devuelve 404: `{"detail":"Espacio vacío."}`.

## POST /home-image

Guarda una imagen elegida por el usuario como imagen de reposo del cuadro. Requiere Firebase Storage accesible en el backend. Envía un Data URL base64 en JSON; se acepta PNG, JPEG, WebP, GIF o SVG hasta 8 MiB decodificados y se limita la imagen a las dimensiones máximas compartidas con logos. El servidor aplica orientación EXIF, recorta al centro para llenar la pantalla cuadrada sin deformar y genera un JPEG baseline 480 × 480 optimizado, compatible con `esp_jpeg`. Solo tras subirlo actualiza `home_image`; luego elimina de Storage objetos ya no referenciados. No altera huecos, tareas o canciones.

```bash
base64 foto.jpg | tr -d '\n' | python3 -c 'import sys; print("data:image/jpeg;base64," + sys.stdin.read())' | python3 -c 'import json,sys; print(json.dumps({"image_data":sys.stdin.read()}))' | curl -sS "$API_BASE/home-image" \
  -H "Authorization: Bearer $FRAME_ID" \\
  -H 'Content-Type: application/json' \\
  --data-binary @-
```

200: `{"ok":true,"home_image":{"image_key":"…","image_url":"https://…"},"deleted_objects":0,"cleanup_pending":false}`. 401 si falta o no es válido el identificador; 422 si el formato/contenido/dimensiones no son aceptables; 503 si Storage no está configurado o falla la subida. La URL de Storage es legible por quien la conozca según las reglas actuales.

## DELETE /home-image

Restaura la imagen decorativa predefinida al quitar `home_image` del estado; elimina los medios del cuadro que ya no estén referenciados.

```bash
curl -sS -X DELETE "$API_BASE/home-image" \
  -H "Authorization: Bearer $FRAME_ID"
```

200: `{"ok":true,"deleted_objects":1,"cleanup_pending":false}`; el contador puede ser cero. 401 si falta o no es válido el identificador. No modifica selecciones musicales.

## Qué no está implementado

El SHA-256 del identificador válido deriva el ámbito: RTDB guarda cada uno bajo `frames/{sha256}`; SQLite local usa filas independientes en `frame_states`; los objetos de cada ejecución se guardan bajo `private/frames/{sha256}/{job_id}/{execution_id}/` para impedir que una subida tardía pise el intento vigente. La publicación del hueco y `ready` comparten transacción. No hay lista de IDs ni usuarios. Los registros antiguos de `prototypes/sonoro` y la tabla local `state` no se migran porque no identifican un cuadro de forma fiable. La búsqueda de Radio Browser y la selección/guardado de imagen decorativa están implementadas en backend y web; el firmware aún no descarga ni muestra esta imagen. No existen estado de dispositivo ni comandos remotos. No añadir rutas de reproducir/detener/volumen del cuadro: no pertenecen al alcance inicial.

Consultar [PRUEBA_API.md](PRUEBA_API.md) para el orden de prueba, [ESTADO.md](ESTADO.md) para las diferencias con el producto y [VALIDACION.md](VALIDACION.md) para la evidencia ejecutada.
