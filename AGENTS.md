# Instrucciones para trabajar en cuadro-sonoro

## Lectura inicial y referencias

Lee este archivo, `docs/PRIMER_PASO_CODEX.md`, `docs/DEFINICION.md`, `docs/ESTADO.md`, README y el plan. Consulta después arquitectura, configuración y la guía del componente afectado. La definición contiene el producto acordado; el estado y el código describen qué existe hoy. Una diferencia entre ambos es trabajo pendiente, no permiso para cambiar el producto. Las instrucciones actuales del propietario prevalecen; registra las decisiones nuevas.

## Alcance que se conserva

- Repo `cuadro-sonoro`; Sonoro es nombre provisional de interfaz. Documentación y UI en español.
- HTML/CSS/JavaScript organizado en módulos, sin framework y con prioridad móvil. Conservar el diseño aprobado de `web/`; separar módulos por responsabilidad sin rediseñar.
- Web estática en el hosting HTTPS de Carlos, `https://sonoro.zeliuk.xyz`, abierta mediante QR/NFC con `#token=<id-cuadro>`; el ESP32 no aloja la web musical. API Python/FastAPI en `https://cuadro-sonoro.onrender.com`, búsqueda yt-dlp, descargas MP3 mediante RapidAPI y preparación de medios; RTDB y Storage en Firebase. Carlos comunica que el backend funciona en Render con RapidAPI; no equivale a verificación de Codex ni del hardware. No Firebase Hosting.
- Identificador por cuadro en el enlace; no requiere alta y no es una credencial. No confundirlo con una credencial administrativa de Firebase.
- Tres selecciones, tres pulsadores iluminados y rueda física. La web configura y permite escuchar localmente; no envía órdenes de reproducción ni volumen al ESP32.
- Sin microSD ni canciones permanentes en el dispositivo. No autoplay al arrancar; una canción termina y se detiene.
- Firmware en curso para Waveshare ESP32-S3-Touch-LCD-4B con ESP-IDF, LVGL y C++17. La prueba v0.4 añade al portal Wi-Fi y lectura RTDB ya probados físicamente la descarga HTTPS y muestra de una portada JPEG de Storage para `charlie`; Carlos informó que v0.4.1 corrigió físicamente los colores RGB565. La v0.4.6 prepara las pantallas fuera de la activa y las cambia completas; mantiene doble framebuffer antidesgarro y refresco directo. Compila y está pendiente de prueba física. No es firmware de producto. La vista LVGL y recursos comunes viven en `firmware/common/`; SDL2/teclado y lectura remota multimedia siguen separados en el simulador. No presentar builds como pruebas físicas. Audio, controles externos y OTA siguen pendientes.
- Botón 1 mantenido 2 s muestra durante 20 s el QR musical sin afectar al audio; botones 2+3 mantenidos juntos 5 s restablecen solo Wi-Fi, con cuenta atrás cancelable. Pulsaciones cortas controlan los tres huecos y la rueda solo el volumen. La definición completa está en `docs/DEFINICION.md`.
- Una importación por cuadro; conservar selección anterior ante fallos. Cambiar configuración no interrumpe la reproducción activa.
- Modo demo identificado, separado y sin uso de servicios reales.

## Firmware

- Versiones fijadas para esta fase: ESP-IDF 5.5.5, LVGL 9.5.0, BSP oficial Waveshare 2.0.0 y decodificador `espressif/esp_jpeg` 1.3.2; mismo LVGL en simulador. Desarrollo VS Code/Codex, C/C++ y carga por USB; OTA solo como posibilidad posterior.
- La autorización de pruebas en placa cubre Wi-Fi/RTDB y lectura de portadas JPEG de Storage para `charlie`; no habilita Firebase Admin, escrituras, audio, portal musical, botones externos, AW9523B, encoder ni OTA. Sí permite probar selección visual de huecos 1 y 2 con BOOT/GPIO0 y PWR/TCA9554 EXIO4 integrados. Por instrucción de Carlos, durante esta fase también se permite mantener BOOT+PWR juntos 5 s para borrar solo la configuración Wi-Fi local; soltar cualquiera antes cancela y suprime las acciones individuales. Es un mapeo provisional, no cambia el gesto de producto 2+3. El identificador `charlie` solo es el valor de prueba local; no es una credencial.
- Sigue siendo obligatorio revisar `docs/HARDWARE.md`; las pruebas físicas y eléctricas no se infieren de la compilación.

## Cómo avanzar

Antes de editar, revisa `git status --short` y los cambios existentes. Trabaja por fases pequeñas, preserva trabajo ajeno y resuelve decisiones rutinarias dentro de lo autorizado. No borres, recrees ni reescribas un repositorio remoto por seguir una receta de inicio. No introduzcas un segundo framework, base de datos, autenticación para el destinatario o servicio sin justificarlo frente al alcance.

## Mensajes de commit

Usa mensajes con prefijo de tipo y dos puntos, siguiendo el estilo Conventional Commits: por ejemplo `feat:`, `fix:`, `docs:`, `test:`, `refactor:` o `chore:`. El prefijo debe describir el cambio principal.

El identificador del cuadro no es una credencial: cualquier identificador válido se puede usar sin registro previo. Se transporta como Bearer por compatibilidad, y su SHA-256 deriva ámbitos en API, Firebase, SQLite y cliente directo. La web acepta `#token=...`, lo conserva en la pestaña y limpia el fragmento. Por decisión expresa de Carlos, Firebase deja leer sin sesión la configuración/medios publicados por URL conocida, con listados y escrituras públicas cerrados en sus reglas. Las escrituras de API quedan agrupadas por identificador, sin lista de autorización ni cuentas de usuario. Lee `docs/ESTADO.md` para límites y `docs/PRUEBA_RAPIDAPI.md` para ejecutar la prueba manual. No expongas `RAPIDAPI_KEY` al frontend.

## Documentación obligatoria

Cada componente tendrá instrucciones desde cero: requisitos/versiones, carpeta de ejecución, variables de ejemplo, instalación, arranque, URL, verificación, logs, parada y despliegue. Actualiza documentación y código en el mismo cambio. Para cada endpoint documenta método/ruta, acceso, parámetros, cuerpo, ejemplos `curl`, respuesta y errores; añade seguimiento/reintentos/cancelación si corresponde. Mantén `docs/API.md` alineado con OpenAPI y actualiza `docs/PRUEBA_API.md`.

No presentar como verificados comandos no ejecutados ni como implementadas rutas o funciones solo previstas. Mantener README breve; detalles en las guías. Los comentarios explican motivos y límites, no narran cada línea.

Las instrucciones del proyecto ChatGPT también son parte del repositorio: `docs/INSTRUCCIONES_CHATGPT.md`. Si cambia una decisión de producto, alcance, stack o forma de trabajo, actualiza ese archivo junto con definición/estado y avisa al cerrar la tarea de que hay que copiarlo de nuevo a ChatGPT. Esa copia y la renovación de adjuntos son manuales; no afirmes sincronización automática.

## Secretos y datos

Versionar plantillas vacías, nunca `.env`, cuentas de servicio, tokens reales, cookies, audios privados o bases de ejecución. Admin SDK solo en el servidor, nunca en web o firmware. Un `.env` no oculta valores enviados al navegador. No imprimir secretos ni identificadores/enlaces reales de cuadros al verificar una configuración. No abrir reglas para superar una prueba. No borrar datos reales como limpieza rutinaria de tests. La política de eliminación de medios del producto debe implementarse de forma explícita y segura.

Usa pruebas aisladas sin entorno de nube heredado. No activar facturación, publicar recursos o desplegar cambios fuera del alcance autorizado. No pedir de nuevo permisos ya concedidos. Si falta una decisión material, prepara el resultado revisable y explica qué falta.

## Comprobaciones

Desde la raíz, con el entorno virtual activado:

```bash
env -u FIREBASE_DATABASE_URL -u FIREBASE_STORAGE_BUCKET -u FIREBASE_SERVICE_ACCOUNT_JSON -u GOOGLE_APPLICATION_CREDENTIALS python -m pytest backend/tests scripts/tests -q
python -m compileall -q backend scripts
node --check web/app.js
```

Después de preparar el commit:

```bash
python3 scripts/check_public_repo.py --staged
```

El control de secretos es limitado y no revisa historial. Si cambias JS a varios módulos, amplía el check. Verifica móvil si hay cambios visuales y Docker si cambias su configuración; si no puedes ejecutarlo, registra el límite. Añade pruebas de comportamientos importantes, no tests que repitan la implementación.

Al cerrar una fase informa qué cambió, qué se probó, qué sigue pendiente y el siguiente paso concreto. Actualiza `docs/ESTADO.md` y `docs/VALIDACION.md`. Distingue mocks, servicios reales y hardware real.
