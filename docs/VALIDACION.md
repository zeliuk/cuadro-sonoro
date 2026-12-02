## Resolución de pantalla tras configurar Wi-Fi — 2 de diciembre de 2026

Carlos aclaró que el QR musical persistente solo corresponde a un cuadro nuevo sin selecciones: después del portal, primero se debe leer RTDB. v0.4.47 elimina la transición directa al QR; al obtener IP muestra la home con carga mientras lee RTDB. Una instantánea válida con contenido prepara portadas y medios y mantiene la home en reposo; una instantánea válida vacía muestra el QR persistente. Un fallo de lectura mantiene la carga y usa los reintentos existentes, nunca se interpreta como vacío. `idf.py build` pasó con ESP-IDF 5.5.5; binario de 0x2e9e80 bytes, 81 % libre. `idf.py -p /dev/cu.usbmodem14301 flash monitor` cargó v0.4.47. En el arranque con credenciales ya guardadas, el monitor confirmó conexión, lectura RTDB y preparación de portadas/audio con los servicios reales de solo lectura autorizados. No se repitió el portal ni se comprobó visualmente la pantalla; tampoco se simuló RTDB vacío ni un error. `git diff --check` pasó.

## Restablecimiento Wi-Fi provisional con BOOT+PWR — 2 de diciembre de 2026

A petición de Carlos, el firmware de diagnóstico cambia temporalmente el gesto a BOOT/GPIO0 + PWR/TCA9554 EXIO4 mantenidos 5 s, porque la placa de prueba solo tiene esos dos botones integrados disponibles. Soltar cualquiera antes cancela; el estado de ambos botones queda suprimido hasta soltar ambos, para no activar selección ni QR. Al completar, `nvs_erase_all` se limita al namespace `sonoro` y `esp_restart()` vuelve al portal, generando una nueva clave del AP. Ese namespace contiene únicamente SSID, contraseña doméstica y clave temporal del AP; no se borran `sdkconfig`, identificador Firebase ni datos remotos. El gesto de producto 2+3 no cambia. `idf.py build` pasó con ESP-IDF 5.5.5; binario v0.4.45 de 0x2e9d10 bytes, 81 % libre. `idf.py -p /dev/cu.usbmodem14301 flash monitor` cargó el firmware; el monitor confirmó v0.4.45 y la conexión Wi-Fi. El arranque consultó servicios reales de solo lectura ya autorizados; no se ejecutó el gesto físico, por lo que su borrado/cancelación aún no están validados. `git diff --check` pasó.

## Credenciales centradas junto al QR — 2 de diciembre de 2026

A petición de Carlos, se centra verticalmente el bloque de nombre/clave respecto al QR sin mover la frase inferior. Versión v0.4.44. `idf.py build` pasó con ESP-IDF 5.5.5; binario de 0x2e9a20 bytes, 81 % libre. `cmake --build build-run --target cuadro-sonoro --parallel 2` pasó; `SDL_VIDEODRIVER=dummy build-run/cuadro-sonoro --capture-wifi /tmp/sonoro-wifi-v044.bmp` generó una captura SDL 480 × 480, revisada visualmente y alineada. Se usaron credenciales ficticias. No se ha flasheado ni probado en la Waveshare.

## Instrucción Wi-Fi bajo las dos columnas — 2 de diciembre de 2026

A petición de Carlos, la frase única pasa a una fila de ancho completo bajo las dos columnas de QR y datos de red. Así la dirección del portal y el aviso de conexión no ocupan la columna de credenciales. Versión v0.4.43. `idf.py build` pasó con ESP-IDF 5.5.5; binario de 0x2e9a20 bytes, 81 % libre. `cmake --build build-run --target cuadro-sonoro --parallel 2` pasó; `SDL_VIDEODRIVER=dummy build-run/cuadro-sonoro --capture-wifi /tmp/sonoro-wifi-v043.bmp` generó una captura SDL 480 × 480 revisada visualmente, con IP y frase legibles, sin solapes ni recortes. Se usaron credenciales ficticias. Falta comprobar la pantalla y el escaneo del QR en la Waveshare; esta versión no se ha flasheado.

## Instrucción Wi-Fi en una frase — 2 de diciembre de 2026

A petición de Carlos, la vista de dos columnas conserva el QR a la izquierda y los datos a la derecha, pero sustituye títulos de paso e instrucciones separadas por una sola frase que indica escanear, abrir la dirección local y permanecer conectado ante el aviso de falta de Internet. Versión v0.4.42. Compilación y captura pendientes; no se ha probado en hardware.

## Distribución Wi-Fi en dos columnas — 2 de diciembre de 2026

A petición de Carlos, la pantalla vuelve a QR a la izquierda y datos a la derecha. Conserva la secuencia numerada, SSID/clave legibles, el portal local y la indicación para no abandonar la red temporal si el móvil avisa que no hay Internet. Versión v0.4.41. Verificación pendiente de compilación y captura; no se ha probado en placa.

## Jerarquía de la pantalla de alta Wi-Fi — 2 de diciembre de 2026

La vista compartida ahora presenta el proceso en dos pasos, centra el QR, agrupa nombre/clave de la red temporal, destaca `http://192.168.4.1` e indica mantener la conexión al AP aunque el móvil avise que no hay Internet. El simulador añade `--capture-wifi` con datos ficticios. `idf.py build` pasó con ESP-IDF v5.5.5; binario v0.4.40 de 0x2e9b40 bytes (81 % libre). `cmake --build build-run --target cuadro-sonoro --parallel 2` pasó, y `SDL_VIDEODRIVER=dummy build-run/cuadro-sonoro --capture-wifi /tmp/sonoro-wifi-v040.bmp` generó una captura de 480 × 480 revisada visualmente. La captura confirma composición y encaje del texto, no lectura del QR ni renderizado físico. No se ha flasheado esta versión ni probado en la Waveshare; queda comprobar tamaño/contraste, escaneo desde móvil y presentación del aviso de error.

## Reinicio completo del ESP32 para repetir la instalación — 2 de diciembre de 2026

En la Waveshare ESP32-S3-Touch-LCD-4B conectada por USB TO UART se ejecutó `idf.py -p /dev/cu.usbmodem14301 erase-flash flash` con ESP-IDF v5.5.5. `erase-flash` confirmó el borrado completo; después `flash` recompiló el artefacto existente y escribió bootloader, aplicación y tabla de particiones. El monitor confirmó el arranque de v0.4.39, el modo STA + SoftAP, DHCP en `192.168.4.1` y el inicio del portal local sin credenciales guardadas. Se verificó así el arranque limpio del portal, no el envío de nuevas credenciales desde un móvil.

El borrado cubrió toda la flash del ESP32, incluida NVS con Wi-Fi y contraseña del AP temporal. Se conservó `firmware/esp32/sdkconfig` en el Mac, y no se accedió ni modificó Firebase. La guía de firmware ahora contiene el procedimiento reproducible. `git diff --check` pasó.

## Pantalla QR musical: centrado y salida por pulsación — 1 de diciembre de 2026

La vista compartida de firmware centra horizontalmente el QR según el tamaño real de la imagen generada y centra verticalmente el bloque formado por el QR y la instrucción «Escanea para elegir tu música»; elimina el rótulo «QR del cuadro». En el firmware, una pulsación corta de BOOT o PWR durante el QR ejecuta la selección del hueco correspondiente; si contiene una selección, su vista reemplaza el QR temporal. BOOT durante el QR ya visible se interpreta como selección al soltar, aunque se mantenga más de 2 segundos; BOOT conserva el gesto largo para abrir el QR cuando este no está visible. PWR actúa al pulsarlo. Los huecos vacíos conservan su comportamiento definido.

Revisión estática del diff y `git diff --check` pasaron. No se abrió el simulador ni se probó esta revisión en una Waveshare; la composición visual y la transición desde el QR quedan pendientes de comprobar en placa. Carlos indica que ya comprobó la carga de emisoras y canciones en el dispositivo; esta modificación no vuelve a validar esa reproducción.

La revisión previa se identificó como `0.4.28-qr-button-dismiss`. `source "$HOME/esp/esp-idf/export.sh" && cd firmware/esp32 && idf.py build` pasó con ESP-IDF 5.5.5. Se generó `firmware/esp32/build/cuadro_sonoro_diagnostic.bin`, de 0x2e8f00 bytes, con 81 % libre en la partición de aplicación. La compilación no valida pantalla, temporizador, lectura del QR ni botones en hardware. La revisión `0.4.30-qr-centered-dismiss` eliminó el rótulo redundante y compiló con ESP-IDF 5.5.5; binario 0x2e8ec0 bytes y 81 % libre. Carlos reportó primero que el QR seguía arriba: `start_y` se usaba solo en el texto. v0.4.31 aplicó `start_y` también a la imagen, pero la nueva foto muestra que consultar la altura del objeto LVGL no da la dimensión del código y deja el QR recortado. v0.4.32 obtiene explícitamente el tamaño generado por `addQr()` y lo usa para calcular una posición compartida del QR y la instrucción. Compiló con ESP-IDF 5.5.5: binario 0x2e8ee0 bytes, 81 % libre. Falta probar en pantalla física que el QR y la instrucción queden juntos, centrados y dentro del área visible.

## Inicio del firmware real de diagnóstico — 24 de noviembre de 2026

## ESP-IDF 5.5.5 configurado y firmware compilado — 25 de noviembre de 2026

Host macOS 15.7.7 Intel `x86_64`, Python 3.9.7. ESP-IDF v5.5.5 está instalado en `~/esp/esp-idf`, con toolchains para `esp32s3`, OpenOCD y entorno Python aislado en `~/.espressif`. El framework se obtuvo en el tag oficial con clon superficial (`--depth 1 --shallow-submodules`): ocupa 678 MB. Medición posterior: `~/.espressif/tools` 3.3 GB, caché de paquetes `~/.espressif/dist` 538 MB, Python 91 MB, componentes descargados del proyecto 183 MB y build 211 MB. Son código fuente, compiladores, depuradores, bibliotecas de BSP, herramientas y salidas generadas; no son el tamaño del código de aplicación. Quedaron 7.8 GB libres. No se copió ninguno de esos directorios al repositorio.

Homebrew no dispone de botellas para este Mac Intel y falló compilando CMake y Ninja con el `clang++` del host. Se instalaron wheels binarios de pip fijados: CMake 3.30.5 y Ninja 1.11.1.1. El alias Bash `get_idf_5_5_5` activa `export.sh`, el PATH de los wheels se añade desde `~/.bash_profile`, y la configuración de usuario de VS Code apunta a IDF, herramientas y entorno Python. La extensión oficial `espressif.esp-idf-extension` versión 2.3.0 ya estaba instalada. La compilación se invocó por terminal; no se ejecutó aún `ESP-IDF: Doctor Command` en la interfaz.

Verificación: `idf.py --version` → `ESP-IDF v5.5.5`; `xtensa-esp-elf-gcc --version` → 14.2.0; CMake 3.30.5; Ninja 1.11.1.1. `idf.py set-target esp32s3`, `idf.py reconfigure` y `idf.py build` terminaron correctamente. Se generó `firmware/esp32/build/cuadro_sonoro_diagnostic.bin`, tamaño `0x17ced0` bytes; la partición de aplicación tiene 90% libre. Una primera configuración señaló dos símbolos USB obsoletos en `sdkconfig.defaults`; se retiraron y la reconfiguración/build posterior pasó sin esos avisos Kconfig. `firmware/esp32/dependencies.lock` fija dependencias transitivas y se conserva para versionarlo. `.gitignore` cubre build, componentes gestionados, `sdkconfig`, copia de seguridad y configuración local de VS Code.

Esto verifica compilación cruzada en Mac Intel, no ejecución en una placa. No hay placa conectada: no se flasheó el binario ni se comprobaron pantalla, PSRAM, QR con cámara, USB o monitor serie físicamente. La compilación en Apple Silicon y el diagnóstico de la extensión VS Code quedan pendientes.

Se extrajo la vista LVGL y el generador QR desde el simulador a `firmware/common/`; SDL2, teclado, acceso a archivos y flujo de Firebase siguen siendo específicos de escritorio. El modo ESP-IDF de `firmware/esp32/` usa el BSP Waveshare oficial y comparte la vista y QR. Los dos JPEG de prueba se convirtieron a recursos RGB565 embebidos (480 × 480 y 320 × 320) para evitar decodificación/lectura de archivos en placa. El diagnóstico recorre Sonoro y la versión, la imagen decorativa, la carátula local con título/artista y un QR local, cambiando cada 5 s; registra heap, bloque mayor, PSRAM, estado y dimensiones del BSP. Es un arranque separado del modo normal futuro.

Versiones seleccionadas: ESP-IDF 5.5.5, BSP `waveshare/esp32_s3_touch_lcd_4b` 2.0.0, LVGL 9.5.0 compartido, SDL2 2.32.10 y C++17. ESP-IDF y el BSP vienen de la cadena oficial; CMake descarga SDL2 y LVGL desde tags fijados. El BSP conserva su licencia Apache-2.0; los avisos originales de Nayuki y stb_image se mantienen en los archivos correspondientes.

Comprobaciones del simulador: CMake 4.4.5 configuró y compiló `cuadro-sonoro` con Apple Clang 17 en macOS Intel x86_64, SDL2 2.32.10 y LVGL 9.5.0. En este host el SDK no expone automáticamente los headers libc++; se añadió `CMAKE_OSX_SYSROOT` y `-stdlib=libc++ -isystem <SDK>/usr/include/c++/v1` para la compilación. El comando interno `--verify-flow` pasó: reposo → canción → reposo; gesto largo sin acción corta; QR visible a 19,5 s, retirado a 20,5 s y retorno a canción. Se guardaron capturas de pantalla e inspeccionó la carátula; se conserva título en dos líneas y los colores aprobados. `--capture-song` pasó. Una prueba de proceso abrió el modo `--firebase-data` con URL e imagen de archivos locales sintéticos y cerró la ventana correctamente; no consultó Firebase ni red. `python3 -m py_compile firmware/simulator/scripts/launch_firebase.py` pasó.

Registro del 24 de noviembre: en ese momento `idf.py` aún no estaba instalado y no se compiló firmware. La configuración del día siguiente está documentada al comienzo de este archivo. En ninguna de estas fechas se conectó una placa, usó Firebase real, Wi-Fi, audio, servicios externos o facturación.

## Corrección del orden de canales en imágenes LVGL — 20 de noviembre de 2026

La carga JPEG de `stb_image` entregaba RGB mientras que el renderer LVGL RGB888 consume el búfer con el rojo y el azul en orden inverso. Se añadió la conversión al preparar descriptores de imagen, de modo que cubre la imagen decorativa, carátulas, favicons y el arte de reserva de emisoras. La franja de texto y el QR monocromático no se modifican.

Verificación: `make -C firmware/simulator/build-run cuadro-sonoro -j2` compiló correctamente. `cuadro-sonoro --capture-song /tmp/cuadro-sonoro-canal-corregido.bmp` generó una captura; se inspeccionó y se comprobó visualmente con tonos cálidos, sin el dominante azul anterior. No se probó con medios Firebase reales ni con la placa.

## QR y notificación de cambios de huecos — 20 de noviembre de 2026

El lanzador permite abrir el simulador aunque RTDB no tenga selecciones; con los tres huecos vacíos, muestra el QR persistente. Con estado parcial, pulsar un hueco sin contenido muestra el QR 20 segundos y luego restaura reposo o la selección activa. Se reemplazó la consulta periódica por un flujo Server-Sent Events (SSE) de Firebase RTDB sobre la ruta de los tres huecos. `put` y `patch` actualizan la copia local; al detectar un cambio se vuelven a preparar las portadas y reinicia la ventana SDL. Así, publicar la primera selección retira el QR persistente y vaciar el último hueco lo vuelve a mostrar. Si el flujo se corta o falla, el lector reconecta con espera incremental.

Verificación de esta actualización: `python3 -m py_compile scripts/device_client.py firmware/simulator/scripts/launch_firebase.py` y `git diff --check` pasaron. No se recompiló C++ en esta actualización ni se conectó a Firebase real; el protocolo y el comportamiento en vivo quedan pendientes de validación integrada. No afecta al firmware de placa, aún pendiente.

## Compatibilidad de portadas en simulador Firebase — 20 de noviembre de 2026

El lector Firebase rechazaba el nuevo formato de 480 × 480 porque el ejecutable solo aceptaba 320 × 320. Ahora permite ambos tamaños cuadrados para conservar compatibilidad con medios anteriores y mostrar portadas nuevas. Se actualizó la guía del simulador.

Verificación posterior: aunque `cmake` no estaba disponible en el PATH, se recompiló el ejecutable existente con `make -C firmware/simulator/build-run cuadro-sonoro -j2`. La compilación terminó correctamente y `git diff --check` pasó. El flujo no se volvió a abrir contra Firebase.

## Fallback de calidad para portadas — 20 de noviembre de 2026

El importador ahora busca miniaturas de YouTube en orden `maxresdefault`, `sddefault`, `hqdefault`, `mqdefault`, `default`, valida que cada respuesta sea una imagen con al menos las dimensiones esperadas y usa la primera válida. La imagen se recorta al centro y se optimiza como JPEG de 480 × 480, calidad 90. Si ninguna variante está disponible, la importación falla y conserva la selección anterior. Se actualizaron la guía del backend, la prueba RapidAPI, la definición y el estado.

No se ejecutaron pruebas automáticas ni llamadas a YouTube, RapidAPI, Firebase o Render; tampoco se desplegó el cambio. Pendiente validar variantes ausentes y disponibles con vídeos reales, revisar el recorte y desplegar por el procedimiento del propietario.

## Carga directa de Firebase en el simulador — 20 de noviembre de 2026

Se añadió `firmware/simulator/scripts/launch_firebase.py`: pide el identificador sin mostrarlo y lee una vez los tres registros desde RTDB. Para canciones descarga hasta 2 MiB por JPEG desde Storage. Para radios obtiene el favicon desde la URL HTTPS publicada, valida el host público y cada redirección y limita la respuesta a 2 MiB; el decodificador stb_image ajusta formatos rasterizados a un lienzo cuadrado y genera un icono local si falta/no puede decodificar el logo. El simulador pasa imagen, título y artista a la misma vista LVGL. Las teclas `1`, `2` y `3` activan/cambian/detienen la selección de cada hueco; los huecos vacíos no afectan a la selección activa. El QR usa el identificador consultado. La lectura no pasa por Render, no descarga audio y no modifica Firebase. `scripts/device_client.py` comparte el lector de selección con su comando anterior de descarga de medios.

Verificación: CMake compiló `cuadro-sonoro` en el MacBook Pro Intel usando la configuración existente `firmware/simulator/build-run`. La configuración pública local `firebase/device-config.json` existe, pero no se mostraron sus valores. No se ejecutó la nueva ruta con un identificador ni se consultó RTDB/Storage; quedan pendientes una canción con carátula publicada y su prueba visual. No se ejecutaron tests automáticos ni hubo acceso a Render, Firebase real o hardware en este cambio.

## Primera demo visual LVGL desktop — 20 de noviembre de 2026

Se añadió una app C++/LVGL 9.2.2/SDL2 de 480 × 480 en `firmware/simulator/`. La carátula JPEG local de 320 × 320 se ajusta a la pantalla sin deformarse; `View::showSong()` recibe por separado imagen, título y artista. Noto Sans/TinyTTF muestra las tildes. La franja oscura semitransparente contiene el título largo en dos líneas y el artista debajo. Las imágenes son recursos originales generados para esta prueba; Noto Sans está bajo SIL OFL 1.1, Nayuki QR bajo MIT y stb_image conserva su licencia en su cabecera.

`cmake --build firmware/simulator/build-run --target cuadro-sonoro --parallel 4` completó en macOS Intel `x86_64` con Apple Clang 17, CMake 4.4.5 instalado por pip y SDL2 2.32.10 compilado localmente bajo `/tmp` (no se instaló en el sistema). Homebrew no pudo construir CMake 4.5.1 en este host. El comando interno `--verify-flow /tmp/cuadro-sonoro` completó: reposo inicial; pulsación corta inicia canción; siguiente pulsación vuelve a reposo; tercera inicia de nuevo; mantener 1 durante 2 s muestra QR sin incrementar la acción corta; QR presente tras 19,5 s y expirado a 20,5 s; vuelve a canción. `SDL_RenderReadPixels` guardó capturas BMP inspeccionadas visualmente. También se abrió la ventana SDL interactiva y se capturó su contenido en reposo, canción y QR; confirmados el recorte, el título en dos líneas, las tildes y el retorno tras la expiración. No se escaneó el QR con cámara. No se probó en Apple Silicon/M2. No se usó nube, audio real, placa, red o Firebase.

## Corrección de arranque Homebrew en Apple Silicon — 20 de noviembre de 2026

El usuario reportó que `brew install cmake sdl2` falló con `/usr/local/opt/cmake not present or broken`. El prefijo `/usr/local` corresponde a Homebrew Intel/Rosetta; Apple Silicon usa `/opt/homebrew`. Se actualizó `firmware/README.md` para confirmar `uname -m` y `brew --prefix`, instalar con `/opt/homebrew/bin/brew` y usar prefijo explícito de SDL2 en CMake. Los nuevos comandos no se pudieron verificar en un Mac mini M2; se mantiene como pendiente ejecutar allí toda la secuencia.

## Selección documental de hardware del primer prototipo — 19 de noviembre de 2026

Se incorporó [HARDWARE.md](HARDWARE.md) como referencia única de materiales, esquema propuesto y comprobaciones de banco. Se seleccionaron la Waveshare ESP32-S3-Touch-LCD-4B (SKU 32052), AW9523B IO Expansion Board (SKU 22132), tres pulsadores RGB de ánodo común y 5 V, encoder DQLZV EC11, pomo, cableado, tiras de pines, termorretráctil y alimentación USB. Se enlazó desde la guía de firmware y el índice, manteniendo el croquis visual con una aclaración de que no es el esquema eléctrico. Definición, estado, arquitectura, plan e instrucciones ChatGPT distinguen la selección documental del montaje/validación pendientes.

Revisión documental: el esquema oficial de la 4B y la ficha técnica Awinic AW9523B se consultaron; la página de Waveshare para el módulo AW9523B devolvió HTTP 403 a la consulta automatizada, por lo que su pinout y posibles componentes integrados deben confirmarse directamente en la guía y módulo recibidos. Se dejó explícito que AW9523B arranca con sus puertos configurados como salidas según AD0/AD1, y se marcó la rama 5 V de los aros como pendiente de medición. No se conectó ni energizó hardware, no se ejecutó firmware, no se hicieron mediciones ni pruebas físicas; no se ejecutaron pruebas de software. El esquema es una propuesta documental, no una validación eléctrica.

## Definición documental de Wi-Fi y controles físicos — 16 de noviembre de 2026

Por instrucción de Carlos, se documentó la primera instalación offline: punto de acceso temporal identificable y protegido por contraseña propia, QR de conexión, portal cautivo con dirección local de respaldo aún por determinar, selección/actualización de redes y contraseña doméstica guardada únicamente en el ESP32. Se distinguió la conexión al router del acceso a Internet y se definió que las caídas de red no borran credenciales ni abren el asistente automáticamente. Tras configurar, el cuadro muestra el QR musical generado desde su identificador estable.

Se fijaron los gestos: botón 1 mantenido 2 segundos muestra el QR musical durante 20 segundos sin interrumpir audio; botones 2+3 mantenidos juntos 5 segundos permiten restablecer únicamente Wi-Fi con cuenta atrás cancelable. Se preservan identificador, selecciones, imagen y volumen. La rueda solo ajusta volumen. Se documentaron prioridad de la combinación, supresión de acciones cortas y ausencia de repetición al mantener.

Se actualizaron definición, decisiones, estado, plan, arquitectura, guía de firmware, README, AGENTS e instrucciones ChatGPT. Esta entrega es exclusivamente documental: no se implementó código, no se eligió hardware ni librería, no se instalaron dependencias, no hubo despliegues ni pruebas funcionales/servicios reales. Se ejecutó únicamente `git diff --check` y una revisión estática de referencias/contradicciones y enlaces relativos. Los tiempos, el comportamiento de red y la dirección del portal siguen pendientes de implementar y validar en hardware.

## Actualización documental de arquitectura — 16 de noviembre de 2026

Carlos decide alojar la web estática en `https://sonoro.zeliuk.xyz`; el ESP32 no la sirve. El QR/NFC habitual lleva `#token=<id-cuadro>`. El móvil necesita Internet, pero no la Wi-Fi del cuadro. El ESP32 tendrá un portal local separado para configurar/restablecer su Wi-Fi; la contraseña queda en el dispositivo. Hosting y backend no intervienen en la reproducción normal: el dispositivo leerá configuración/medios de Firebase y reproducirá desde Storage o los streams. Se actualizaron definición, arquitectura, estado, plan, despliegue, configuración, instrucciones ChatGPT y guías asociadas. Además, se añadió `scripts/generate_public_qr.py`, separado del generador Bonjour de desarrollo. Genera `https://sonoro.zeliuk.xyz/#token=<id>` y evita imprimir IDs asignados. Se reemplazaron los dos PNG anteriores ignorados por Git por QR con IDs ficticios que apuntan al dominio público; no corresponden a cuadros reales. Carlos comunica manualmente que el backend funciona en Render con RapidAPI; esto se registra como reporte del propietario y no como comprobación de Codex ni de hardware. El origen CORS requerido es `https://sonoro.zeliuk.xyz` mediante `ALLOWED_ORIGINS`, sin barra final; no se afirma que esté configurado en Render.

Comprobaciones realizadas por Codex en esta fase: revisión de instrucciones, estado de Git y documentación; contraste de URL API versionada y variables CORS con `web/index.html`, `backend/main.py` y `backend/.env.example`; ejecución del generador público para producir dos QR ficticios; revisión de referencias documentales. Se ejecutó `git diff --check` y revisión estática de enlaces relativos/coherencia. No se ejecutaron pruebas funcionales, pruebas Bonjour, navegador o Docker ni llamadas a Render, RapidAPI, YouTube o Firebase; no se consumió cuota ni se cambió configuración remota. El despliegue del hosting, HTTPS, CORS efectivo desde el dominio y recorrido completo quedan pendientes. Hardware y firmware no están validados.



## Sustitución de Apify por RapidAPI — 16 de noviembre de 2026

Por instrucción de Carlos, se eliminó la integración Apify y su selector de frontend. `/search` mantiene la búsqueda yt-dlp; `/imports` usa el endpoint HTTP RapidAPI YouTube MP3 con `RAPIDAPI_KEY` configurada solo en backend. Se añadieron validación HTTPS de enlaces, descarga acotada, conservación de la selección previa y documentación de instalación/operación. El MCP de Codex no se usa como runtime de la aplicación.

No se ejecutaron tests, comprobaciones de sintaxis, Docker ni pruebas del navegador. No se llamó a RapidAPI, YouTube, Firebase ni Render; no se consumió cuota. La respuesta y enlace de descarga RapidAPI, permisos/cuota del plan y funcionamiento Raspberry Pi siguen pendientes de prueba real. El código se preparó tomando como contrato `GET /dl?id=<video_id>` y respuesta JSON con `status="ok"` y `link`, descritos en el material público de la API; confirmar el contrato y los límites del plan antes de importar.

### Primer intento real reportado — enlace MP3 no disponible (antecedente)

Carlos reporta desde Render `HTTP 404` al descargar el enlace devuelto, con el host `alpha.123tokyo.xyz`. Esto indica que la API devolvió un enlace, pero el servidor de medios no encontró el archivo; el `User-Agent` ya se había cambiado antes de este intento. No se registra el enlace completo porque puede incluir datos temporales. El fallo apunta al enlace/servidor de medios del proveedor, no a la configuración de `RAPIDAPI_KEY`. No repetir conversiones hasta confirmar con el proveedor si el host o el enlace están operativos: cada solicitud de conversión puede consumir cuota. No se había validado una importación completa en la fecha de ese reporte. Esta nota es histórica; Carlos comunica después que el backend funciona en Render con RapidAPI, sin detalles de importación incluidos aquí.

Un reporte comunitario específico de `youtube-mp36` describe el mismo patrón 403/404 desde servidores cloud y atribuye el bloqueo a una verificación de usuario en el servidor del archivo; propone añadir el username RapidAPI al `User-Agent` y `X-RUN` con MD5 del username ([referencia](https://billy85276.hashnode.dev/rapidapi)). Se añadió soporte obligatorio para `RAPIDAPI_USERNAME` en el backend. Este workaround no está documentado en la página pública del proveedor ni validado todavía con una conversión real. Configurar el username en local y Render y hacer un único intento solo si se acepta el posible consumo de cuota.

### Reproducción de un MP3 RapidAPI — sonido blanco

Carlos reportó ruido blanco, pero aclaró que el sonido pertenece al inicio de «Chandelier» de Sia. No hay un fallo de audio confirmado. Una captura de la respuesta RapidAPI mostró que `filesize` puede diferir de los bytes descargados; por eso se deja como dato informativo y ya no bloquea la tarea. Se conservan la comprobación del `Content-Length` real y la comparación de duración. No se repitió la conversión ni se probó el cambio.

## Endpoint de web en Render y entorno local — 16 de noviembre de 2026

Se cambió el meta `sonoro-api-base` versionado para que el sitio estático llame a `https://cuadro-sonoro.onrender.com`; el frontend sigue separado y no se aloja desde ese servicio. Se adaptó el `.env` local ignorado por Git: se retiraron variables `APIFY_*` y se guardó `RAPIDAPI_KEY` desde el elemento existente del llavero macOS sin imprimirla. Las variables Firebase locales se conservaron. `render.prototype.yaml` ahora documenta las variables de clave RapidAPI y CORS.

No se modificó el entorno de Render ni se desplegó. Para que el servicio remoto importe, hay que configurar allí `RAPIDAPI_KEY` como secreto y permitir el origen real de la web en `ALLOWED_ORIGINS` o `ALLOWED_ORIGIN_REGEX`; el `.env` local no configura Render. No se probaron peticiones remotas.

## Proveedor inicial yt-dlp — 16 de noviembre de 2026

Tras el reporte de una solicitud que pedía `APIFY_TOKEN` sin querer usar Apify, la interfaz pasa a seleccionar yt-dlp inicialmente. Apify sigue disponible en el selector. La API conserva su valor predeterminado Apify para clientes antiguos que no envíen `provider`; la interfaz actual envía el valor elegido. No se ejecutaron pruebas ni se reinició/reconstruyó el backend en esta edición.

## API local predeterminada en la web — 16 de noviembre de 2026

Por decisión de Carlos, `web/index.html` ahora usa `http://127.0.0.1:8000` como `sonoro-api-base`, en lugar de Render. Se actualizaron README y guías de web, API, pruebas y configuración. Desde el móvil, `127.0.0.1` señala al propio teléfono; para Raspberry Pi/LAN debe configurarse la dirección alcanzable de la API en el HTML servido. La guía Render requiere cambiar temporalmente el meta en una copia local.

No se ejecutaron pruebas ni comprobaciones automáticas en esta edición. No se llamó a Render, YouTube o Firebase.

## Selector de proveedor y descarga local yt-dlp — 16 de noviembre de 2026

Se preparó un selector por importación en la web para conservar Apify y permitir yt-dlp en la máquina que ejecuta la API. El proveedor se incluye en la tarea para mantenerlo al recuperar/reintentar; ambas opciones pasan por la validación de MP3/duración, portada, Storage y publicación existentes. yt-dlp convierte a MP3 con FFmpeg y usa el runtime JavaScript instalado en el host. Se actualizaron el contrato de `/imports`, OpenAPI generado por FastAPI, guía de API, instrucciones locales, definición, estado, configuración y README.

Esta edición no se ha ejecutado ni probado todavía. No se ejecutaron tests, comprobaciones de sintaxis, build Docker ni pruebas de navegador; no hubo solicitudes a YouTube, Apify, Render o Firebase. La compatibilidad de yt-dlp en macOS/Raspberry Pi, el progreso/cancelación durante descargas y la publicación real siguen pendientes. Próximo paso: configurar una API local y Firebase de prueba, seleccionar un resultado autorizado y verificar primero `provider=yt_dlp`, preservación ante fallo y reintento; después contrastar que `provider=apify` conserva su flujo.

## Búsqueda yt-dlp y descarga Apify — 16 de noviembre de 2026

Se restauró la búsqueda plana inicial con yt-dlp (`ytsearch5`) y se mantuvo Apify únicamente en la importación del MP3 seleccionado por ID. `/search` no requiere `APIFY_TOKEN` ni crea runs de Actors. Se añadió yt-dlp/yt-dlp-ejs a dependencias y Deno a la imagen Docker; se retiraron las variables de configuración exclusivas de la antigua búsqueda Apify del ejemplo y del `.env` local sin mostrar sus valores. Se actualizaron API/OpenAPI, definición, estado, configuración y procedimiento de descarga.

Verificaciones: `pytest backend/tests scripts/tests -q` (**65 passed**); `python -m compileall -q backend scripts`; `node --check web/app.js`; `git diff --check`; `docker compose config --quiet`. La construcción de la imagen no pudo comprobarse porque el daemon Docker no está activo. La búsqueda fue verificada con mocks; no se llamó a YouTube, Apify, Render ni Firebase. La búsqueda desde Render y la descarga real siguen pendientes.

Durante la construcción remota, el instalador de Deno descargado con `curl` terminó con código 56. Se sustituyó por la copia del binario desde la imagen oficial `denoland/deno:bin-2.9.8` en una etapa multi-stage. La nueva construcción todavía debe confirmarse en Render.


## Endpoint API predeterminado local — 16 de noviembre de 2026

Por decisión de Carlos, `web/index.html` deja de apuntar a Render y usa `http://127.0.0.1:8000`, la API Docker local del Mac. Render se descarta para importaciones de YouTube por los HTTP 429/403 documentados. El worker Docker local y Render podían compartir la cola en Firebase RTDB cuando ambos tenían acceso al mismo proyecto; el worker local podía consumir tareas enviadas a Render. No se debe ejecutar esa configuración compartida como solución de alojamiento para el producto.

Se actualizaron definición, estado, decisiones, arquitectura, configuración, guías operativas e instrucciones del proyecto ChatGPT. La URL loopback se limita al navegador del mismo Mac; no sirve desde un móvil ni desde el ESP32. Elegir una API accesible desde la LAN queda pendiente.

Verificaciones de esta edición: `node --check web/app.js` y `git diff --check`. No se ejecutaron tests ni pruebas de API/Docker; el daemon Docker no estaba disponible al revisar el estado. No se hicieron llamadas a Render/YouTube/Firebase ni pruebas en móvil.

## Decisión de alojamiento web sustituida — 13 de noviembre de 2026

Decisión histórica, sustituida el 16 de noviembre de 2026: entonces se propuso que el ESP32 sirviera la web en la red doméstica mediante hostname mDNS. La decisión vigente aloja la web en `https://sonoro.zeliuk.xyz`; el ESP32 no aloja la web musical. El firmware y hardware nunca se implementaron en esa fase.

Fecha: 12 de noviembre de 2026. Entorno de comprobación: Linux, Python 3.12.14 y un entorno virtual limpio. El usuario continuará en macOS; no se ha ejecutado la instalación en su Mac.

| Comprobación | Resultado |
|---|---|
| Instalar `backend/requirements-dev.txt` | Correcto en entorno virtual limpio; incluye dependencias de ejecución. |
| Tests de backend y control de repositorio | 10 superados, con proveedores simulados y datos temporales. |
| Arranque y parada Uvicorn con `.env` local | Correctos, sin configurar Firebase. |
| HTTP local | 17 comprobaciones: health, autorización, estado, documentación, metadatos de radio sintética, vaciado y errores esperados. |
| Catálogo API frente a OpenAPI real | Coinciden las ocho operaciones; exportación en `openapi.prototype.json`. |
| `node --check web/app.js` | Correcto. |
| Diseño conservado | HTML, CSS y JS idénticos al ZIP original recuperado. |
| Firebase Hosting | Retirado de `firebase.json`. La intención histórica de servir la web desde el ESP32 fue sustituida el 16 de noviembre de 2026 por el hosting HTTPS público de Carlos. |
| Enlaces internos de documentación | Comprobados. |
| Control básico de publicación | 56 archivos preparados sin hallazgos de sus patrones; no es una auditoría del historial. |

La radio sintética utiliza `example.org` y solo verifica el contrato y los registros, no reproduce una emisora real. La búsqueda se probó únicamente con entrada inválida para verificar 422. La importación se probó sin Storage para verificar 503; la ejecución completa se cubre solo con mocks existentes.

El conjunto de dependencias resuelto produce un aviso de deprecación de Starlette/TestClient sobre HTTPX. Las pruebas pasan; fijar y revisar compatibilidad de dependencias al preparar la base reproducible de despliegue.

## Revisión local en macOS — 12 de noviembre de 2026

Se preparó `.venv` con `uv` y CPython 3.12.15, instalando `backend/requirements-dev.txt`. La revisión se ejecutó sin variables ni credenciales de Firebase; `backend/.env` fue generado localmente y no se mostró ni versionó.

| Comprobación | Resultado |
|---|---|
| `env -u FIREBASE_DATABASE_URL -u FIREBASE_STORAGE_BUCKET -u FIREBASE_SERVICE_ACCOUNT_JSON -u GOOGLE_APPLICATION_CREDENTIALS .venv/bin/python -m pytest backend/tests scripts/tests -q` | 10 pasaron. Aviso de deprecación de Starlette/TestClient con HTTPX. |
| `.venv/bin/python -m compileall -q backend scripts` | Correcto. |
| `node --check web/app.js` | Correcto. |
| `python scripts/check_project.py` | Python 3.12 y dependencias disponibles; FFmpeg, ffprobe y Deno ausentes; Docker y Node disponibles. |
| Demo en `127.0.0.1:5173` | HTML, JS y CSS respondieron 200. No se hizo comprobación interactiva en un navegador. |
| API local en `127.0.0.1:8000` | Health 200; `/state` 401 sin token y 200 con token local; estación sintética 200, media 200, vaciado 200 y media 404; importación sin Storage 503. Procesos detenidos al terminar. |

La radio era una URL sintética `example.org`; no se descargó contenido. No se validaron Firebase, YouTube, Render, Docker Compose ni hardware. FFmpeg y Deno faltan, por lo que no se puede ejecutar aquí una importación real. La navegación manual y la validación móvil siguen pendientes.

La guía de endpoints se contrastó con las ocho rutas implementadas y sus respuestas locales. Estas comprobaciones son la revisión de fase 0, anterior al cambio de fase 1 que se registra a continuación.

## Checkpoints de diagnóstico para importaciones — 13 de noviembre de 2026

Se añadieron mensajes `import_checkpoint` al worker para marcar búsqueda y validación de metadatos, descarga, conversión, preparación de portada, subida a Firebase, publicación y limpieza. El fallo registra etapa, clase de excepción y detalle redactado; se sustituyen URLs, identificadores del cuadro/tarea y rutas temporales. La guía del backend y el catálogo API indican cómo localizar estos mensajes en la terminal local o en **Logs** de Render.

No se ejecutó la suite de pruebas para esta revisión. El código de checkpoints sí se desplegó en Render; los nuevos logs se documentan en las dos pruebas siguientes.

## Prueba local con yt-dlp prerelease — 13 de noviembre de 2026

Para comprobar si había una corrección posterior al estable, la imagen Docker instaló `yt-dlp 2026.11.4.232659.dev0` y mantuvo `yt-dlp-ejs 0.8.0` con Deno 2.9.8. La consulta de metadatos de la misma selección que fallaba en Render terminó correctamente dentro de esa imagen (`duration` presente). No se descargó audio, no se subieron archivos ni se accedió a Firebase. El contenedor Compose habitual no se recreó; solo se construyó la imagen y se ejecutó un contenedor efímero sin dependencias.

El resultado local indica que el prerelease puede corregir la extracción desde esta red, pero no desde Render. La versión prerelease fue una prueba y no queda aprobada como versión definitiva.

## Prueba de yt-dlp prerelease en Render — 13 de noviembre de 2026

Tras desplegar el prerelease, el intento volvió a fallar en `source_lookup`: yt-dlp registró HTTP 429 al pedir la página y varios HTTP 403 al consultar la API del reproductor. Los logs confirman que cargó `nightly@2026.11.04.232659`, EJS 0.8.0 y Deno 2.9.8. El POST de importación fue aceptado, pero no se alcanzó la descarga, conversión ni subida de medios; la limpieza terminó correctamente.

La comparación local/Render demuestra que actualizar yt-dlp no basta: local obtuvo los metadatos con esa misma prerelease y Render recibió límites/prohibiciones de YouTube. Esto apunta a una restricción o limitación de solicitudes desde la red/IP de salida de Render; el log no establece su causa administrativa exacta. Se retiró la instalación automática de prereleases del Dockerfile y se conserva la versión estable indicada por `requirements.txt`.

## Límites de la evidencia

- Docker y Deno no estaban disponibles en este entorno: no se ha construido la imagen ni ejecutado Compose.
- No se ha accedido a servicios Firebase reales ni descargado contenido de YouTube en esta comprobación.
- No se ha desplegado en Render, Firebase ni el servidor de Carlos.
- En esta revisión de fase 0 todavía no se había implementado aislamiento por cuadro. Radio Browser, imagen decorativa y firmware siguen pendientes.
- No se ha hecho una nueva revisión visual en navegador; se conservan los archivos visuales originales sin cambios. La validación móvil del producto final corresponde a su fase.

Las guías de Docker, Firebase CLI y despliegue son recetas para ejecutar/validar en el entorno correspondiente, no pruebas de despliegue realizadas. Actualizar este documento con cada hito real y registrar errores de forma redactada.

## Primer cambio de fase 1 — 12 de noviembre de 2026

Se implementó el contrato Bearer por cuadro: el backend usa SHA-256 para derivar el ámbito de RTDB/SQLite, tareas y rutas nuevas de Storage; no guarda el token original ni migra los registros del prototipo global. La web conserva su estructura visual y ahora identifica la credencial como token del cuadro. Su incorporación automática a QR/NFC todavía no existe.

| Comprobación | Resultado |
|---|---|
| Tests backend/scripts con variables Firebase retiradas | 13 pasaron, incluidos identificadores previos y separación entre cuadros, límite de una tarea activa por cuadro, aislamiento de SQLite heredado; la allowlist usada entonces fue retirada en la actualización descrita al final de este documento. Un aviso de deprecación de Starlette/TestClient con HTTPX. |
| `compileall` y `node --check web/app.js` | Correctos. |
| Web estática tras cambiar la etiqueta del token | HTML, JS y CSS respondieron 200. No se hizo revisión visual móvil; CSS y estructura no cambiaron. |
| API local y Bearer | En esa revisión, la versión anterior aceptaba solo los identificadores entonces configurados y rechazaba otros. La política actual permite cualquier identificador que cumpla el formato documentado en la actualización final. |
| Importación sin Storage | 503 esperado, sin crear tarea. |
| OpenAPI exportado | Ocho rutas y esquemas actualizados en `openapi.prototype.json`; los endpoints privados documentan seguridad y errores principales. |

Estas pruebas usan SQLite temporal y URLs sintéticas. No prueban Firebase RTDB/Storage reales, descargas de YouTube, Docker, Render, acceso ESP32 ni enlaces QR/NFC. No se validó visualmente el cambio de texto en distintos tamaños de pantalla; no se modificaron CSS ni estructura.

## Enlace de acceso por cuadro — 12 de noviembre de 2026

La web acepta `https://dominio/#token=<identificador>`. El valor se recoge en el navegador, se conserva en `sessionStorage` de la pestaña y se quita de la barra sin navegar de nuevo. Las operaciones lo transportan mediante `Authorization: Bearer`. Cambiar de enlace aborta solicitudes del contexto anterior y vacía el estado visible. Identificador ausente queda bloqueado; la demo continúa siendo una elección explícita. El límite de 32 caracteres mencionado en estas comprobaciones históricas fue retirado después.

| Comprobación | Resultado |
|---|---|
| `node --check web/app.js` | Correcto. |
| Tests locales backend/scripts, Firebase env retiradas | 13 pasaron; un aviso conocido de deprecación Starlette/TestClient con HTTPX. |
| `python -m compileall -q backend scripts` | Correcto. |
| Navegador Chrome headless, web estática y FastAPI local con SQLite temporal | Bloqueo inicial sin identificador; guardar URL sin identificador no abrió demo; fragmento eliminado sin navegación; la petición `/state` incluyó Bearer; recarga conservó acceso; el cambio entre dos IDs aisló el estado; la demo permaneció explícita. La prueba de rechazo a IDs no registrados correspondía a una política anterior, sustituida por la decisión documentada al final. |
| Interfaz móvil a 390 × 844 CSS px | `innerWidth` 390 y `scrollWidth` 390, sin desbordamiento horizontal. No se probó en un móvil físico. |

Los dos cuadros y el token rechazado eran datos ficticios en una base SQLite temporal. No se usaron credenciales ni servicios Firebase reales. El endpoint local se permitió mediante CORS solo para el origen temporal de la prueba. La prueba no valida QR impreso, NFC, hosting ni una integración real con Firebase/Render. No se comprobó visualmente en un dispositivo físico.

## Reproducir los checks

Desde la raíz, con `.venv` activado:

```bash
env -u FIREBASE_DATABASE_URL -u FIREBASE_STORAGE_BUCKET -u FIREBASE_SERVICE_ACCOUNT_JSON -u GOOGLE_APPLICATION_CREDENTIALS python -m pytest backend/tests scripts/tests -q
python -m compileall -q backend scripts
node --check web/app.js
```

El recorrido HTTP manual está en [PRUEBA_API.md](PRUEBA_API.md). El esquema se puede actualizar desde una API local arrancada con `curl -sS http://127.0.0.1:8000/openapi.json -o docs/openapi.prototype.json`, revisando el diff junto a `API.md` antes de commit.

## Lectura pública por URL conocida — 12 de noviembre de 2026

Carlos decidió que la configuración publicada y los medios sean legibles sin sesión si se conocen sus URLs. El identificador sigue siendo Bearer de la API y SHA-256 separa registros/rutas, pero no se considera autorización de lectura Firebase. RTDB limita el GET público a `frames/{sha256}/slots`; raíz, listado de cuadros, `jobs` y escrituras quedan denegados. Storage permite GET de objeto bajo `private/frames/{sha256}/`, sin sesión ni URL firmada temporal; listar y escribir siguen denegados. Los cambios e importaciones pasan por API usando el identificador solo para seleccionar ámbito; no hay autenticación de usuario.

Desde la raíz, en macOS con `.venv`, Node 22 y Java 17, se ejecutó Firebase CLI 14.22.0 vía `npx`:

```bash
npx --yes firebase-tools@14.22.0 emulators:exec --only database,storage --project demo-sonoro-device --log-verbosity=QUIET 'source .venv/bin/activate && python scripts/test_device_access.py'
```

Resultado `PASS`: lectura directa RTDB/Storage sin sesión; configuración y medios separados en dos identificadores; rechazo de listado raíz, `jobs`, listados Storage y escrituras públicas; el cliente descargó ambos medios con la API detenida. Datos aleatorios/temporales en emuladores `demo-*`; no se usaron credenciales reales.

También pasó `env -u FIREBASE_DATABASE_URL -u FIREBASE_STORAGE_BUCKET -u FIREBASE_SERVICE_ACCOUNT_JSON -u GOOGLE_APPLICATION_CREDENTIALS .venv/bin/python -m pytest backend/tests scripts/tests -q`: 16 tests, con el aviso conocido de deprecación Starlette/TestClient con HTTPX. `compileall`, `node --check web/app.js` y `git diff --check` pasaron. Tests de API y transacción simulada confirman que un primer GET autorizado crea estado y los siguientes reutilizan el registro; `/media` forma URLs Storage directas.

No se desplegaron reglas, no se modificó Firebase real, no se activó facturación ni se ejecutó una importación real. Los emuladores verifican las reglas locales, no su publicación ni la disponibilidad de medios cargados en un proyecto real. El firmware no existe; la validación de audio en hardware queda pendiente.

Referencias oficiales consultadas: [GET RTDB por REST y reglas públicas](https://firebase.google.com/docs/database/rest/retrieve-data), [métodos get/list de Security Rules Storage](https://firebase.google.com/docs/storage/security/core-syntax) y [autenticación requerida solo cuando la regla la exige](https://firebase.google.com/docs/reference/rest/database). Comandos completos y URLs ficticias están en [firebase/README.md](../firebase/README.md).

## Conexión local al proyecto Firebase real — 12 de noviembre de 2026

Se actualizó el `backend/.env` ignorado por Git sin reemplazar el resto de sus variables. Se configuró Application Default Credentials mediante un archivo de cuenta de servicio; `FIREBASE_SERVICE_ACCOUNT_JSON` quedó vacío. El JSON local existe, es válido y su `project_id` coincide con el proyecto esperado. No se imprimió ni copió al repositorio. `firebase/device-config.json` también se completó con la URL RTDB y el bucket públicos, y su forma coincide con la que consume `scripts/device_client.py`.

| Comprobación contra servicios reales | Resultado |
|---|---|
| FastAPI `/state` con autorización temporal generada solo en memoria, usando el Admin SDK del archivo local | RTDB respondió con estado vacío; el registro temporal se eliminó y se confirmó su ausencia. No se consultaron ni modificaron selecciones existentes. |
| Primeras consultas de metadatos y subida temporal a Storage | Respondieron con HTTP 404. No se concluyó que faltara configurar el producto y no se creó ningún recurso. |
| Comprobación repetida de configuración, metadatos, subida, descarga y eliminación | Correcta: el proceso cargó el bucket previsto; el JSON de credencial y el proyecto de Admin coinciden. La lectura de metadatos y el ciclo de objeto temporal pasaron; después de borrar se confirmó que el objeto ya no existe. No se cambió el bucket, reglas ni facturación. |
| Reglas públicas y cliente de dispositivo | Pendiente: no se desplegaron reglas; la lectura directa sin sesión no se probó contra el proyecto real. |

La primera respuesta 404 no se reproduce en la comprobación repetida; no se atribuye una causa sin evidencia. Los emuladores verificaron anteriormente lectura pública, rechazo de listados/escrituras y separación entre cuadros. Eso no sustituye la validación de reglas contra Firebase real. En esa fase se había configurado una lista de IDs para las operaciones de API; la decisión actual elimina ese requisito y permite que cualquier identificador válido cree o recupere su ámbito.

La prueba real utilizó un registro aleatorio temporal fuera de selecciones y verificó su limpieza. No se ejecutaron importaciones de YouTube, no se tocaron reglas ni otros recursos Firebase y no se incluyeron rutas personales o credenciales en esta documentación.

## Preparación y validación de reglas del cuadro de prueba — 12 de noviembre de 2026

Se reutilizó el identificador existente, sin imprimirlo, en `secrets/frame-test-token.txt` (ignorado por Git). En esa etapa se configuró su hash como alta previa; esa configuración ya no se usa y se eliminó. Antes de llamar a la API se confirmó que RTDB no tenía cuadros ni tareas previas.

| Comprobación | Resultado |
|---|---|
| Reglas locales con emuladores Database y Storage | `PASS`: leer `frames/{sha256}/slots` y descargar objetos individuales; listar `/frames`, leer `jobs`, listar Storage y escribir públicamente fueron rechazados. El cliente descargó medios separados de dos cuadros. Emuladores detenidos al terminar. |
| API local contra RTDB real | `GET /state` con el identificador previamente configurado: 200 y estado vacío. Entonces, un ID sin alta respondía 401. El cambio actual elimina esa restricción; no se requiere alta para leer o crear estado. |
| Despliegue real de reglas | Firebase CLI no pudo publicarlas por problemas de autenticación/permisos. Carlos aplicó manualmente las reglas locales de RTDB y Storage en Firebase Console. La comprobación de abajo confirma el comportamiento efectivo de las reglas aplicadas. |
| Configuración pública directa desde ordenador contra Firebase real | Correcta: el cliente leyó `slots` y descargó el archivo de Storage en un proceso separado sin credenciales ni sesión; la API local estaba detenida. |

Desde la raíz del repositorio, el comando completo intentado para desplegar solo estos dos servicios fue:

```bash
npx --yes firebase-tools@14.22.0 deploy --only database,storage --project cuadro-sonoro --non-interactive
```

Este es el comando CLI que se intentó desde la raíz, aunque el propietario aplicó después las reglas manualmente. No se seleccionaron Firestore, Hosting, Auth ni Functions. El CLI falló antes de publicar: primero por credenciales OAuth caducadas y luego, usando ADC aislado, por falta de permisos como `serviceusage.services.get`, `firebase.projects.get`, `firebasedatabase.instances.update`, `firebaserules.rulesets.create`, `firebaserules.releases.create` y `firebaserules.releases.update`. No hubo despliegue por CLI. La referencia oficial explica que `--only` limita los servicios y que el despliegue reemplaza las reglas existentes de cada servicio seleccionado: [Firebase CLI](https://firebase.google.com/docs/cli#deploy-specific-firebase-services).

Tras la aplicación manual, se volvió a preparar solo el cuadro de prueba con un registro `slots`, una tarea interna ficticia y un objeto mínimo bajo el prefijo de ese cuadro. Con la API detenida, un proceso independiente sin variables de cuenta ni cabeceras de sesión leyó la configuración, descargó el archivo exacto mediante `scripts/device_client.py` y comprobó los rechazos:

| Petición pública | Resultado real |
|---|---|
| RTDB `frames/{sha256}/slots.json` | 200, configuración de prueba leída. |
| Descarga de un objeto individual de Storage | 200, bytes coincidentes con el fixture. |
| RTDB `/frames.json`, `frames/{sha256}/jobs.json` y escritura de prueba | 401. |
| Listado y escritura de prueba en Storage | 403. |

El contenido de audio era solo un fixture de bytes, no un MP3 reproducible. El estado del cuadro y los objetos bajo el prefijo temporal se eliminaron; la comprobación administrativa final confirmó que el registro no existe y el prefijo está vacío. Un intento de borrado del objeto de escritura denegada respondió 404 porque no se llegó a crear; se confirmó después que no quedó ningún archivo.

La API se probó desde la raíz con:

```bash
source .venv/bin/activate
python -m uvicorn backend.main:app --env-file backend/.env --host 127.0.0.1 --port 8000 --workers 1
```

La credencial permite al Admin SDK usar RTDB y Storage, pero no da a Firebase CLI los permisos de publicación necesarios. El identificador de prueba permanece en `secrets/frame-test-token.txt`, ignorado por Git. Para abrirlo localmente sin imprimir el enlace, sigue el procedimiento de portapapeles descrito en [PRUEBA_API.md](PRUEBA_API.md). En esta validación histórica no se hicieron importaciones de YouTube ni se dejaron registros u objetos remotos de prueba; la prueba de descarga no validaba un MP3 ni la reproducción en navegador.

## Ajuste de contexto compartido

Las instrucciones de ChatGPT se trasladaron al archivo versionado `docs/INSTRUCCIONES_CHATGPT.md`. Se actualizaron las referencias, la definición y la regla de mantenimiento en AGENTS.md. Cambio documental; comprobados enlaces y contenido del ZIP, sin modificar lógica ni repetir pruebas de ejecución.

## Primera importación real y reproducción web — 12 de noviembre de 2026

Trabajo ejecutado desde la raíz `cuadro-sonoro/` en macOS. El árbol partió limpio en `8252c0a`. Docker Desktop estaba activo: Docker 28.0.4 y Docker Compose 2.34.0-desktop.1. No se usaron Firebase CLI, emuladores, proveedores simulados ni Render en esta fase; tampoco se desplegaron reglas ni se cambió facturación.

### Imagen y credencial

Se comprobó la configuración y construyó la API:

```bash
docker --version
docker compose version
docker compose config --quiet
docker compose build api
docker compose run --rm --no-deps api sh -lc 'ffmpeg -version | head -n 1; ffprobe -version | head -n 1; deno --version; yt-dlp --version; test -r "$GOOGLE_APPLICATION_CREDENTIALS" && echo credencial_montada_legible'
```

Resultado dentro del contenedor: FFmpeg 7.1.5, ffprobe 7.1.5, Deno 2.9.8 y yt-dlp 2026.10.26. La credencial se mantuvo en la ruta nativa existente de macOS en `backend/.env`; se creó su copia privada `secrets/firebase.json` con permisos locales restringidos. `compose.yaml` monta `secrets/` de solo lectura y establece únicamente dentro del servicio `GOOGLE_APPLICATION_CREDENTIALS=/run/secrets/firebase.json`. No se imprimió ni versionó el JSON. La alternativa `FIREBASE_SERVICE_ACCOUNT_JSON` permaneció vacía.

### API, búsqueda e importación

Los puertos 8000 y 5173 estaban libres; no había procesos locales previos en escucha. Desde la raíz:

```bash
docker compose up -d
docker compose ps
curl -fsS http://127.0.0.1:8000/health
```

La API y la web quedaron arriba en `127.0.0.1:8000` y `127.0.0.1:5173`. `/health` devolvió `ok=true`, `storage_configured=true` y `durable_state=true`; esas banderas por sí solas no prueban permisos. Se leyó primero `/state` con el token privado del cuadro: HTTP 200, cero selecciones y cero tareas previas.

La búsqueda real `Kevin MacLeod` + `Carefree` devolvió cinco resultados. Se eligió expresamente el tercer resultado, «Carefree» (canal Kevin MacLeod, 206 s; identificador de YouTube `qapK8Gx6ZTo`), no el primer candidato. El POST real a `/imports` para el hueco 0 respondió 202. El estado persistido informó `downloading`, `processing`, `uploading` con contadores reales de subida (7, 31, 55, 79) y finalmente `ready`, 100, `estimated=false`. Los contadores corresponden a bytes de la subida reanudable, no a una estimación global. La selección previa estaba vacía y solo se publicó tras completar audio e imagen. No hay logs de progreso inventado.

### Firebase y archivos publicados

Se consultó el `slots` público de RTDB sin sesión y se comparó con el estado autenticado de la API: `id`, `audio_key` e `image_key` de `slot-0` coincidieron. `/media/0` devolvió 200. Los GET directos de Storage se hicieron sin cabecera de autorización:

| Objeto | Resultado | Verificación |
|---|---|---|
| Audio | HTTP 200, `audio/mpeg`, 3.283.244 bytes | ffprobe: MP3, 48 kHz, estéreo, 205,176 s. |
| Imagen | HTTP 200, `image/jpeg`, 12.027 bytes | Pillow decodificó JPEG correctamente. |

En la validación inicial los medios permanecieron bajo la selección publicada para que Carlos los escuchara; se eliminaron después al retirar ese favorito. No se copiaron URLs de Storage ni el identificador del cuadro a esta documentación.

### Reproductor web

En la versión anterior de la interfaz, la web local se abrió en Chrome Headless 157 y se configuró desde el diálogo de conexión con el endpoint local antes de entrar mediante el token de prueba en el fragmento. Ese diálogo se retiró después: la reproducción técnica previamente observada sigue siendo evidencia de ese commit de UI, no una nueva prueba del flujo actual sin popup. Se activó el botón de prueba del hueco 0. El elemento de audio alcanzó `readyState=4`, detectó 205,14 s, quedó reproduciendo con `currentTime=1,12 s`, mostró el reproductor y no registró error multimedia ni error de consola. El avance se observó después del clic, sin usar autoplay al arrancar la página. Esto demuestra decodificación y avance en el navegador; **no demuestra que una persona haya oído el sonido**. Hardware y altavoz no existen todavía.

Durante la primera pasada apareció un 404 de `/favicon.ico`; `web/index.html` ahora declara un icono de datos vacío para que la consola local no reporte esa petición fallida. Repetida la reproducción tras ese ajuste: consola y multimedia sin errores. El ajuste no cambia la estética.

### Revisión posterior y acceso local de Carlos

Para revisar estado sin imprimir el token, desde la raíz se puede ejecutar:

```bash
source .venv/bin/activate
python - <<'PY'
from pathlib import Path
import requests

token = Path('secrets/frame-test-token.txt').read_text(encoding='utf-8').strip()
headers = {'Authorization': 'Bearer ' + token}
state = requests.get('http://127.0.0.1:8000/state', headers=headers, timeout=30).json()
slot = state['slots']['slot-0']
job = state['jobs'][slot['id']]
print('selección:', slot['title'], '—', slot['artist'])
print('tarea:', job['status'], 'duración:', slot['duration'], 's')
PY
```

En el entorno donde se ejecutó esta fase, `docker compose up -d` sigue dejando API y web disponibles. Para abrirlo desde el mismo Mac sin publicar el identificador: visitar `http://127.0.0.1:5173`, guardar `http://127.0.0.1:8000` como «Servicio real» sin token y luego copiar el enlace mediante la receta `pbcopy` de [PRUEBA_API.md](PRUEBA_API.md). Pegar el contenido del portapapeles en la barra local del navegador; el fragmento se consume y se elimina. Pulsa el control «Probar en el móvil». No compartas el enlace, capturas con él ni las URLs directas de Storage.

### Límites y próximos pasos

- Comprobado con servicios reales: búsqueda/descarga de YouTube, Docker, RTDB, Storage, publicación y lectura sin sesión según las reglas existentes, además del reproductor Chrome Headless.
- No probado con servicios reales de alojamiento: Render, continuidad al cerrar/reiniciar procesos y rendimiento desde su red. El worker sigue dentro de un único proceso y no ofrece garantía de recuperación fiable.
- No probado con persona: escucha audible subjetiva. No probado con hardware: firmware, ESP32, streaming al dispositivo, botones, pantalla o altavoz.
- No se provocó un fallo de importación sobre la selección real ni se borraron medios. La limpieza de reemplazos/huérfanos sigue sin implementar; borrar el hueco por API no es limpieza de Storage.
- En la fase de importación se conservó el hueco 0 para escucha. Después, a petición de Carlos, ese favorito se retiró junto con audio e imagen en Storage. Compose queda arriba en este Mac.

### Checks finales del repositorio

Desde la raíz, con `.venv` activado y retirando explícitamente el entorno Firebase de los tests aislados:

```bash
env -u FIREBASE_DATABASE_URL -u FIREBASE_STORAGE_BUCKET -u FIREBASE_SERVICE_ACCOUNT_JSON -u GOOGLE_APPLICATION_CREDENTIALS .venv/bin/python -m pytest backend/tests scripts/tests -q
.venv/bin/python -m compileall -q backend scripts
node --check web/app.js
docker compose config --quiet
git diff --check
```

Resultado: 16 tests pasaron; `compileall`, comprobación JS, Compose y diff pasaron. Pytest conserva un aviso conocido de deprecación de Starlette/TestClient con HTTPX. `scripts/check_public_repo.py --staged` no se ejecutó porque no se preparó ningún commit ni se añadieron cambios al índice. El JSON privado, `.env` y token permanecen ignorados por Git.

## Identificador sin alta previa — 12 de noviembre de 2026

Se aplicó la nueva intención de Carlos: el valor de `#token` es un identificador, no una credencial. No hay usuarios, Firebase Auth ni lista de IDs permitidos. Se conserva `Authorization: Bearer` para transportar el identificador sin reescribir las llamadas; cualquier cliente que lo conozca puede operar en ese ámbito mediante API. Se validan de 1 a 128 caracteres ASCII: letra o número inicial, seguidos de letras, números, guion o guion bajo. API y lector directo importan una sola función que calcula SHA-256 de los bytes UTF-8; las rutas Firebase existentes no cambian.

Desde la raíz se reconstruyeron y arrancaron únicamente los servicios locales:

```bash
docker compose config --quiet
docker compose up --build -d
docker compose ps
curl -fsS http://127.0.0.1:8000/health
```

Antes de la primera llamada, la consulta administrativa de RTDB confirmó que `mi-cuadro-prueba` y `otro-cuadro-prueba` no tenían registros. No se imprimió el identificador antiguo ni ninguna ruta/hash real.

| Comprobación | Resultado |
|---|---|
| API aislada con SQLite temporal | `mi-cuadro-prueba` pasó de ausente a `GET /state` 200 con `slots`/`jobs` vacíos; una segunda llamada recuperó el mismo estado. Un registro sintético se recuperó después por el mismo ID; el segundo ID obtuvo un estado aparte. Se retiró solo el registro sintético creado durante la prueba y el primer ID volvió a quedar vacío. |
| Firebase real | La API creó ambos IDs cortos sin alta previa. El cliente directo leyó el slot de prueba bajo el mismo SHA-256; después de retirar el registro sintético, la lectura pública quedó vacía. En aquella comprobación el identificador existente seguía devolviendo «Carefree» y sus referencias `audio_key`/`image_key`; se retiraron después en la validación de limpieza definitiva. |
| Enlace directo en Chrome Headless | Se abrió `http://127.0.0.1:5173/#token=mi-cuadro-prueba` sin tocar ajustes. La descripción histórica atribuía la respuesta a API local, pero el HTML versionado apunta a Render; por ello no se conserva esa atribución como verificada. Se observaron tres huecos vacíos, limpieza del fragmento, ID en `sessionStorage`, demo oculta y consola sin errores. |

### Sin conexión manual en la web — 12 de noviembre de 2026

Se retiraron el engranaje y el diálogo que pedían elegir modo, URL de API o identificador. Para cuadros reales, el enlace es el único dato que recibe el usuario; el navegador utiliza `https://cuadro-sonoro.onrender.com` desde `meta[name="sonoro-api-base"]`. La demo sigue disponible como modo explícito con el botón «Probar demostración» cuando no hay un cuadro activo. `node --check web/app.js`, `git diff --check` y `GET /health` pasaron. Los contenedores API y web responden en `127.0.0.1:8000` y `127.0.0.1:5173`. No se repitió Chrome en esta edición: no hay un ejecutable Chrome/Chromium en el PATH de este entorno; la reproducción anterior queda registrada arriba como validación previa.

### Eliminación definitiva de medios sin referencias — 12 de noviembre de 2026

Se actualizó el `DELETE /slots/{slot}`: retira la selección, detiene el reproductor local si está usando esa canción y elimina de Storage los objetos del cuadro que no sigan referenciados por otro hueco ni correspondan a una importación activa. El arranque de API limpia huérfanos; sustituciones por importación o emisora y fallos/cancelaciones de importación también ejecutan limpieza. Un fallo de Storage informa `cleanup_pending` y se vuelve a intentar en otro borrado o reinicio. Las reglas Firebase no cambiaron; el backend usa su Admin SDK.

Validación automatizada: `env -u FIREBASE_DATABASE_URL -u FIREBASE_STORAGE_BUCKET -u FIREBASE_SERVICE_ACCOUNT_JSON -u GOOGLE_APPLICATION_CREDENTIALS .venv/bin/python -m pytest backend/tests scripts/tests -q` dio **29 passed** con un aviso de deprecación de Starlette/TestClient y HTTPX; compileall, `node --check web/app.js` y `git diff --check` pasaron. La prueba usa un Storage falso para comprobar que se preservan objetos referenciados y cargas activas y se borra un huérfano.

En Firebase real, antes de borrar, inspeccioné conteos sin imprimir identificadores ni nombres: había un cuadro con una canción y dos referencias de medios. El enlace privado almacenado para la importación correspondía a esa única selección. Desde la raíz del repositorio ejecuté el borrado dirigido sin imprimir el identificador ni las URLs:

```bash
python3 - <<'PY'
import json
from pathlib import Path
from urllib.request import Request, urlopen

frame_id = Path('secrets/frame-test-token.txt').read_text(encoding='utf-8').strip()
headers = {'Authorization': 'Bearer ' + frame_id}
base = 'http://127.0.0.1:8000'
with urlopen(Request(base + '/state', headers=headers), timeout=20) as response:
    state = json.loads(response.read())
assert len(state['slots']) == 1
slot_key = next(iter(state['slots']))
slot = int(slot_key.removeprefix('slot-'))
with urlopen(Request(base + f'/slots/{slot}', headers=headers, method='DELETE'), timeout=20) as response:
    result = json.loads(response.read())
assert result['cleanup_pending'] is False
assert result['deleted_objects'] == 2
PY
```

Resultado real: selección retirada, `deleted_objects=2`, `cleanup_pending=false`; los GET anónimos a las dos URLs de Storage obtenidas antes del borrado devolvieron 404 y `/state` quedó sin selección. El identificador ficticio `mi-cuadro-prueba` se conservó intacto. Las reglas de Firebase no cambiaron y no se desplegó ningún servicio externo.

Compose sigue activo: `api` en `127.0.0.1:8000` y `web` en `127.0.0.1:5173`. Para abrir el cuadro de prueba vacío usa [http://127.0.0.1:5173/#token=mi-cuadro-prueba](http://127.0.0.1:5173/#token=mi-cuadro-prueba). No se modificaron ni redesplegaron reglas Firebase; no se desplegó Render ni se tocó facturación. No se validaron móviles físicos, hardware, firmware ni escucha humana.

### Play/stop en la portada — 12 de noviembre de 2026

Se quitó el panel de reproductor que aparecía debajo de las tarjetas. Ahora el control de play queda superpuesto a la portada y cambia a stop durante la reproducción; se detiene al pulsarlo, al terminar el audio, al cambiar/eliminar la selección o al salir de la página. `node --check web/app.js` y `git diff --check` pasaron y el servidor estático local entrega el HTML/JS actualizado. No se hizo validación visual interactiva en esta edición: no hay Chrome/Chromium en el PATH y el cuadro Firebase quedó vacío tras eliminar su selección. La prueba anterior de reproducción real en Chrome sigue documentada arriba.


## Búsqueda e integración de emisoras — 12 de noviembre de 2026

Se añadió `POST /stations/search` como proxy acotado a Radio Browser: nombre obligatorio, país opcional, máximo 12 resultados, timeout de 12 segundos, filtro del proveedor para emisoras marcadas caídas y filtrado local de URL HTTPS. La web permite elegir un resultado, guarda URL resuelta, UUID y metadatos disponibles, y mantiene la entrada manual. La búsqueda no solicita el audio ni verifica que el stream siga activo; la compatibilidad real requiere escucha en navegador y validación posterior en ESP32.

Comprobación aislada ejecutada: `env -u FIREBASE_DATABASE_URL -u FIREBASE_STORAGE_BUCKET -u FIREBASE_SERVICE_ACCOUNT_JSON -u GOOGLE_APPLICATION_CREDENTIALS .venv/bin/python -m pytest backend/tests scripts/tests -q` dio **30 passed**; Radio Browser se simuló y se comprobaron parámetros, User-Agent y filtrado de URL insegura. `compileall`, `node --check web/app.js` y `git diff --check` pasaron. La consulta de solo lectura al proveedor y la función de la API devolvieron resultados reales para «Radio Nacional» en España; todos los cinco resultados expuestos por la API tenían URL HTTPS. No se abrió ningún stream ni se hizo prueba visual/móvil o escucha de una emisora.


## Logo de emisora en portada — 12 de noviembre de 2026

La tarjeta de emisora muestra centrado el `favicon` HTTPS recibido de Radio Browser. Si no hay URL válida o la imagen falla al cargar, se retira el logo y queda la tarjeta con el nombre. La canción mantiene su imagen actual. Comprobaciones: 30 tests backend/scripts, `compileall`, `node --check web/app.js` y `git diff --check` correctos. No se pudo hacer revisión visual en navegador/móvil porque no hay Chromium disponible en el entorno.

## Recuperación durable de importaciones — 12 de noviembre de 2026

El worker guarda reclamación y generación de ejecución en el estado. Cancelar o vaciar el hueco marca la tarea terminal de forma durable. Las actualizaciones de progreso exigen la ejecución vigente; el hueco y `ready` se escriben en la misma transacción. Cada reintento de recuperación vuelve a descargar y convertir desde el principio, hasta dos recuperaciones; después comunica que hay que cancelar y crear una importación nueva. Las subidas usan rutas por ejecución para que una solicitud antigua no pueda pisar los objetos de un reintento. Un apagado ordenado reencola sin cancelar. La limpieza conserva objetos publicados y tareas activas, y reintenta restos al inicio, al terminar trabajos y cada cinco minutos.

SQLite usa transacciones `BEGIN IMMEDIATE`, WAL y timeout de bloqueo. Compose lo monta en el volumen `sonoro-state`; recrear API conserva el archivo, mientras `down -v` lo elimina. Se añadió `compose.recovery.yaml` con nombre de proyecto y volumen separados, sin `.env`, secretos ni Firebase.

| Comprobación | Resultado |
|---|---|
| Tests backend/scripts en contenedor Python 3.12, Firebase env retiradas | 40 pasaron; un aviso conocido de Starlette/TestClient con HTTPX. Incluye reinicios sintéticos en descarga/preparación/subida, cancelación persistente, vaciado de hueco, subida tardía, límite de recuperación, rollback de publicación, recuperación en lifespan y lectura desde un proceso separado. |
| `python -m compileall -q backend scripts` | Correcto en contenedor; `PYTHONPYCACHEPREFIX=/tmp/sonoro-pycache` evitó escribir en el montaje de scripts de solo lectura. |
| `node --check web/app.js` | Correcto; JS/UI no cambiaron. |
| `docker compose config --quiet` y build de API | Correctos. |
| `docker compose -f compose.recovery.yaml config --quiet` | Correcto. |
| Recorrido Docker aislado | Sembró estado sintético `uploading`, mató API, ejecutó recuperación en otro contenedor y leyó `queued` con `recoveries: 1` desde el mismo volumen; luego eliminó el volumen aislado. No llamó Firebase ni YouTube. |
| `git diff --check` | Correcto. |

El anfitrión solo tenía Python 3.9 sin pytest; la suite se ejecutó dentro de la imagen Docker Python 3.12 e instaló Git y dependencias de desarrollo en un contenedor temporal. No se hicieron pruebas funcionales contra Firebase, YouTube, Render, ni se aceptaron importaciones reales. Para restaurar el API Compose habitual tras la prueba aislada se recreó su contenedor con el `.env` local existente; al arrancar, el ciclo de vida ejecutó la limpieza normal de huérfanos configurada para ese entorno. No se consultaron ni imprimieron sus datos, por lo que no se registra aquí el resultado de esa limpieza. Tampoco se probaron escucha, hardware ni garantías de almacenamiento/proceso en Render. El Compose habitual quedó levantado.

## Entorno de prueba web local desde Mac — 13 de noviembre de 2026

Se añadió `scripts/serve_local_preview.py`: con un comando genera el QR ficticio y, en macOS, sirve exclusivamente `web/` desde Python HTTP en puerto 80 y publica el nombre/servicio con Bonjour mediante `/usr/bin/dns-sd -P`. Sufijo estable, interfaz o IP y puerto se pueden configurar. La terminación con Ctrl+C detiene únicamente esos dos hijos. `scripts/generate_local_qr.py` crea QR PNG local con `qrcode[pil]` y valores ficticios por defecto; `artifacts/local-preview/` y `.venv-qr/` quedan ignorados.

La API lee opcionalmente `ALLOWED_ORIGIN_REGEX` y pasa su valor (o `None`) a `CORSMiddleware.allow_origin_regex`, conservando `ALLOWED_ORIGINS`, métodos y cabeceras previos. Se documentó la variable para Render, la prueba por IP/puerto y el recorrido desde móvil. `web/index.html` ya tenía `meta[name="sonoro-api-base"]` en `https://cuadro-sonoro.onrender.com`; se mantuvo y se corrigieron guías que indicaban por error el backend local.

| Verificación | Resultado |
|---|---|
| Suite aislada backend/scripts, sin entorno Firebase heredado | 44 pasaron, incluido CORS: dos hostnames admitidos, preflight Authorization/Content-Type, origen externo y sufijo engañoso rechazados, exactos conservados, y comportamiento previo sin regex. Aviso conocido de deprecación Starlette/TestClient con HTTPX. |
| `python -m compileall -q backend scripts` con `.venv` | Correcto. |
| `node --check web/app.js` | Correcto. |
| Servidor/anuncio real en macOS, puerto 80 | `dns-sd -P` registró servicio y hostname; `dns-sd -G v4 cuadro-sonoro-dev001.local` resolvió a la IP LAN. GET por IP local y por hostname resolvieron HTTP 200 y el HTML servido contenía la base de Render. |
| QR local | Instalado `qrcode[pil]` en `.venv-qr`; PNG de prueba generado y reconocido como PNG 410×410. Archivo ignorado por Git. |
| Ctrl+C/limpieza | Terminal mostró salida ordenada del servidor; el lanzador termina Bonjour y HTTP. |
| Prueba física móvil/Render/hardware | Pendiente. No se modificó ni desplegó Render; no se hicieron llamadas de importación, cambios Firebase ni pruebas de hardware. |

Siguiente paso que correspondía al experimento local de esa fecha; queda como antecedente, no como procedimiento de producción. La guía de herramientas Bonjour se conserva en [PRUEBA_WEB_LOCAL.md](PRUEBA_WEB_LOCAL.md). La arquitectura vigente requiere CORS para `https://sonoro.zeliuk.xyz`; publicación, HTTPS y CORS efectivos siguen pendientes de verificación.
# Integración Apify simulada — 16 de noviembre de 2026

Implementación local de búsqueda con `streamers/youtube-scraper` y descarga con `lurkapi/youtube-to-mp3-audio-downloader`. Se revisaron las páginas actuales de esquemas de entrada/salida y la API de runs de Apify. Las pruebas ejecutadas usan mocks y SQLite temporal: cubren búsqueda con resultados/vacía/fallo y configuración ausente; normalización/filtros; importación y conservación del contenido anterior; resultado individual fallido con run exitoso; duración no permitida, transferencia excesiva, formato incorrecto; run ID durable tras recuperación; seguimiento reencolado sin duplicar el Actor; creación ambigua sin repetir POST; cancelación remota con reintento, carrera de cancelación/creación y protección ante publicación tardía; límite global/frecuencia; CORS preflight para Authorization desde ambos orígenes localhost; diagnóstico redactado del resultado individual fallido del Actor. No se usaron credenciales ni servicios reales y no se desplegó ni generó consumo.

Comprobaciones locales previas: `python -m pytest backend/tests scripts/tests -q` (63 passed), `python -m compileall -q backend scripts`, `node --check web/app.js`, `git diff --check`; `docker compose config --quiet` pasó. La construcción de imagen se inició, pero el comando no entregó progreso ni finalizó dentro de la ventana de observación; no se declara Docker build validado. Registro histórico del flujo Apify, ya retirado. No constituye instrucción para el proveedor vigente.

### Descarga autenticada de medios Apify

La captura del run mostró `Success` y un `audioFileUrl` bajo `api.apify.com/v2/key-value-stores/...`; ese registro privado requiere autorización. `open_media` ahora adjunta `APIFY_TOKEN` como cabecera Bearer únicamente para el host exacto `api.apify.com`, eliminando cabeceras de autorización recibidas para no reenviarlas a otros hosts. Una prueba simulada comprueba ambos casos y que el token original no se modifica.

El catálogo de Apify marcaba como obsoleto `lurkapi/youtube-video-downloader`, por lo que no se recomienda configurarlo. Se añadió en local un adaptador optativo para `johnvc/youtube-download-api`: traduce la entrada/salida de su esquema publicado y conserva los límites locales. El 16 de noviembre el propietario ejecutó ese Actor en Apify Console con un vídeo público; un run devolvió `YOUTUBE_BLOCKED` tras seis rutas, con 0 archivos y `$0.000020` total; otro entregó 1 archivo MP3 de 2.7 MB tras cinco intentos, 4 minutos de audio y `$0.000064` total. Un run posterior, iniciado desde el backend con límite remoto de 240 s, fue abortado por timeout después de cuatro rutas bloqueadas; no completó la recuperación. El límite remoto predeterminado del código y la plantilla pasa a 600 s; una variable explícita de Render prevalece y debe actualizarse allí. Añadida prueba del timeout predeterminado y del override. Suite aislada: **66 passed**; `compileall`, `node --check web/app.js` y `git diff --check` correctos. No se ha validado una importación completa a Firebase desde Render.

## Maqueta interactiva del objeto — 16 de noviembre de 2026

Se añadió una página aislada en `web/maqueta/` que presenta el objeto a partir de la imagen facilitada, acepta un identificador de cuadro y consulta `GET /state` y `GET /media/{slot}` usando la API configurada en el HTML. Los pulsadores seleccionan un hueco y reproducen el audio en el navegador. El botón 1 mantenido durante 2 s muestra en la pantalla un QR real del enlace del cuadro durante 20 s sin detener el audio; el generador local está distribuido con licencia MIT. La portada se superpone a la pantalla de la referencia. El control de volumen afecta al audio del navegador, y el restablecimiento Wi-Fi solo simula el gesto. No se envían órdenes al dispositivo ni escrituras al backend.

Comprobaciones: `node --check web/maqueta/maqueta.js`, `node --check web/maqueta/qrcode.mjs`, `node --check web/app.js` y `git diff --check` correctos. El generador creó SVG QR de 33×33 y 53×53 módulos para IDs de 11 y 128 caracteres. El servidor estático local respondió HTTP 200 y entregó HTML, CSS, JavaScript y WebP completos en el puerto 5174; el puerto 5173 ya estaba ocupado. La imagen de referencia se convirtió de PNG de 2,0 MB a WebP de 91,6 kB. El halo base del segundo pulsador se atenúa mediante CSS para separar el estado inactivo del activo; pendiente revisión visual en navegador/móvil. No se llamó a la API, Firebase, servicios remotos o hardware. La prueba integrada requiere una API disponible, CORS para el origen de la página y Firebase configurado en el backend si se quieren leer datos reales de RTDB/Storage. No se incluyen credenciales Firebase en frontend.

## Ajuste de interacción de la maqueta — 17 de noviembre de 2026

Los tres pulsadores del objeto activan la pista y la escucha local. El QR ahora ocupa el área de pantalla del cuadro, se genera con el ID indicado y tiene cuenta atrás de 20 s; el audio conserva el estado durante el QR. El botón central recibe una capa CSS para bajar su brillo cuando está inactivo. Se comprobaron sintaxis JS y carga HTTP local; sigue pendiente validar reproducción desde API/Firebase y revisión visual en navegador móvil.

## Retirada del panel lateral — 17 de noviembre de 2026

Se quitó de la maqueta el panel de estado/lista/volumen señalado por el usuario. El audio se activa desde los pulsadores del objeto y el volumen desde la rueda interactiva. El identificador se recibe desde la URL y no aparece un formulario selector.

Comprobaciones: `node --check web/maqueta/maqueta.js`, recuento de referencias DOM sin IDs faltantes y GET HTTP 200 para HTML, CSS, JS, módulo QR e imagen WebP en el servidor estático local. No se comprobó visualmente en navegador/móvil ni se accedió a Firebase.

## Token por URL en la maqueta — 17 de noviembre de 2026

Se eliminó el formulario selector del ID. La maqueta carga el token desde `#token=` o `?token=`, lo valida, lo guarda en `sessionStorage` y limpia el fragmento, siguiendo el acceso habitual del producto. Sin token, muestra una instrucción para abrir la URL correcta.

Comprobaciones: `node --check` para `maqueta.js` y `qrcode.mjs`; HTML, CSS, JS y módulo QR respondieron HTTP 200 en local; no hay IDs DOM referenciados que falten ni elementos del formulario token. `git diff --check` correcto.

## Imagen de botones con tono igual — 17 de noviembre de 2026

Se sustituyó la imagen de referencia por la versión facilitada con los tres anillos ámbar iguales, optimizada a WebP de 74 kB. Se quitó el ajuste CSS exclusivo del botón 2; los tres conservan la misma base y el estado activo usa el mismo halo programado. No se verificó visualmente en navegador/móvil.

Comprobaciones: sintaxis de `maqueta.js` y `qrcode.mjs`, `git diff --check` y carga HTTP 200 de la página, CSS e imagen WebP en servidor local. La imagen nueva ocupa 76.172 bytes.

## Escala del objeto según la ventana — 17 de noviembre de 2026

El ancho de la imagen se calcula con `90vw` y un máximo de `90vh` (o `90dvh` donde está disponible), por lo que usa el 90 % de la dimensión menor tanto en portrait como en landscape. La sección ocupa el ancho de la ventana independientemente del ancho del encabezado. La regla CSS se comprobó estáticamente; pendiente revisar el encuadre final en un navegador móvil.

## QR persistente e identidad de la maqueta — 17 de noviembre de 2026

La pantalla mantiene el QR del ID cuando una respuesta correcta de `/state` confirma que los tres huecos están vacíos. En cuanto existe al menos una selección, vuelve a la portada decorativa o al contenido que corresponda. Mantener el pulsador 1 sigue mostrando el QR durante 20 s. Se alinearon color de fondo, paleta, logotipo y dimensiones del encabezado con los estilos de `web/`; no se cambió `web/index.html`, `web/style.css` ni `web/app.js`.

Comprobaciones: `node --check` para `maqueta.js`, `qrcode.mjs` y `web/app.js`; `git diff --check`; referencias de IDs DOM; carga HTTP local de HTML, CSS, JS, módulo QR e imagen. No se abrió un navegador para verificar visualmente la disposición y no se consultaron API, Firebase ni hardware. La comprobación del QR persistente al recibir estados vacíos/publicados queda pendiente en una sesión integrada.

## Inicio de audio desde Firebase en producción — 17 de noviembre de 2026

Para diagnosticar la falta de música se consultó el sitio publicado y el backend configurado por la maqueta. La página y sus recursos devolvieron HTTP 200. La API devolvió `/health`, `/state` y `/media/{slot}` con HTTP 200 para el ID indicado por el usuario; CORS permitió `https://sonoro.zeliuk.xyz` y el preflight de `Authorization`. Las URLs de Storage respondieron con contenido de audio e imagen; el enlace de emisora respondió como audio AAC. No se imprimieron títulos, identificadores internos ni URLs de medios.

La maqueta ahora resuelve anticipadamente los datos de `/media/{slot}` al cargar el estado, para reducir la espera tras el toque y conservar el gesto del usuario para iniciar audio. `node --check web/maqueta/maqueta.js`, `node --check web/maqueta/qrcode.mjs` y `git diff --check` pasaron. No se automatizó la reproducción audible en navegador. Esta corrección requiere publicar `web/maqueta/maqueta.js`; no se desplegó ningún servicio.

## Error de carga del token en hosting — 17 de noviembre de 2026

La página pública, `maqueta.js`, `maqueta.css` y los datos de la API estaban disponibles. La API devolvió el estado y las URLs de medios; CORS permitió el origen y Storage respondió al solicitar audio. La diferencia encontrada fue que Nginx servía `qrcode.mjs` sin `Content-Type`; los navegadores bloquean ese módulo por MIME estricto, impidiendo que el script principal se ejecute y procese `#token`.

Se renombró el módulo a `qrcode.js` y se versionaron las URLs de módulo en HTML/JS para invalidar posibles cachés largas. La maqueta local pasó sintaxis JavaScript y `git diff --check`. Falta publicar el nuevo contenido y confirmar en navegador de producción que desaparece el fragmento y carga el estado; no se desplegó el hosting.
## Sondeo adaptativo de estado — 17 de noviembre de 2026

La web principal dejó de consultar `/state` cada 1,5 s de forma permanente: sondea cada 2,5 s mientras detecta una tarea activa y cada 120 s cuando está en reposo. Pausa el temporizador con la pestaña oculta y consulta al volver; tras aceptar una canción reanuda el sondeo de progreso. La maqueta de solo lectura consulta cada 60 s y pausa en segundo plano. Esto reduce llamadas, aunque las consultas visibles en reposo siguen pudiendo mantener despierto el servicio gratuito de Render.

Comprobaciones: `node --check web/app.js`, `node --check web/maqueta/maqueta.js` y `git diff --check`. No se ejecutaron pruebas automatizadas ni se consultaron Render, API, Firebase o hardware. Los intervalos se han comprobado en el código, no mediante una medición de red en navegador.

## Vista de cuadro para tablet — 17 de noviembre de 2026

Se creó `web/tablet/` para servir una vista inmersiva del cuadro. La implementación comparte la lógica `maqueta.js` y el generador QR. Dibuja un fondo cálido y una pantalla centrada; no presenta el marco de la fotografía. Las imágenes individuales del pulsador y del mando de volumen facilitadas por el usuario se convirtieron a WebP con transparencia. La solicitud de pantalla completa se vincula a una pulsación directa sobre el fondo para respetar el requisito de gesto del navegador.

No se ejecutaron comprobaciones de sintaxis ni se abrió la página en un navegador durante esta fase. Quedan pendientes la comprobación visual en tablet portrait/landscape, el modo fullscreen según navegador, la carga desde API/Firebase y la publicación de `/tablet/`. No se consultaron servicios remotos ni hardware.

El ajuste posterior igualó grosor, halo y estados inactivo/activo con las reglas de `/maqueta`. Se dejó quieta la imagen del mando de volumen y se conectó el giro de su indicador al valor local. Este ajuste visual no se ha revisado en navegador.

El anillo superpuesto se redujo para alinearlo con el aro de luz del pulsador individual (aproximadamente 64 % del ancho de su imagen). Pendiente comprobar el encaje visual en navegador; no se ejecutaron pruebas.

Se aumentó ligeramente el tamaño adaptable de los tres pulsadores. La revisión de encaje en tablet sigue pendiente.

Se cambiaron pulsadores y rueda a tamaños porcentuales de la fila de controles, en lugar de límites en píxeles o unidades de ventana. Se ajustaron al 22 % y 24 % y se amplió la fila. Pendiente revisar su proporción en formatos de tablet distintos.

Se quitó el temporizador de consulta de `/maqueta` y `/tablet`: hacen una lectura inicial y solicitan estado de nuevo ante pulsaciones cortas. Las URLs de medios se conservan en memoria por selección para mantener el inicio del audio desde el toque. No se ejecutaron pruebas ni mediciones de red; queda pendiente comprobar la cadencia real en navegador.

## Check backend de GitHub Actions — 17 de noviembre de 2026

El log aportado por Carlos mostraba dos fallos: `test_late_upload_completion_cannot_publish_after_cancel` y `test_progress_pipeline_only_commits_after_upload`. Ambas pruebas usaban respuestas HTTP simuladas con `audio.example`; al añadir la validación DNS contra destinos no públicos, el importador rechazaba el hostname de prueba antes de alcanzar la cancelación/publicación que esas pruebas cubren.

Las dos pruebas aíslan ahora la resolución DNS mediante un mock del validador. Se añadieron pruebas del validador que simulan una IP pública y direcciones loopback/privadas, sin consultar DNS real. Esta validación local no usa RapidAPI, Firebase ni hardware. Verificación local en Python 3.12.15, con las variables Firebase heredadas retiradas: `49 passed, 1 warning` en `backend/tests` y `scripts/tests`; `compileall` y `git diff --check` también pasaron. La advertencia es la deprecación de Starlette/httpx indicada por FastAPI. No se ha vuelto a ejecutar GitHub Actions; la ejecución local usa los mismos pasos de backend.

## Dependencia externa de miniaturas en pruebas de importación — 20 de noviembre de 2026

Un nuevo log de CI mostró que ambas pruebas fallaban en `cover_processing`: los mocks descargaban el MP3, pero `_download_cover` intentaba obtener miniaturas reales de YouTube. Las pruebas ahora sustituyen esa función por una portada ficticia ya preparada; siguen cubriendo cancelación tardía y publicación tras subida sin red externa. En el entorno virtual local, con variables Firebase heredadas retiradas, `env -u FIREBASE_DATABASE_URL -u FIREBASE_STORAGE_BUCKET -u FIREBASE_SERVICE_ACCOUNT_JSON -u GOOGLE_APPLICATION_CREDENTIALS .venv/bin/python -m pytest backend/tests scripts/tests -q` terminó con **49 passed, 1 warning**. La advertencia corresponde a la deprecación Starlette/httpx. No se usaron RapidAPI, Firebase ni hardware y no se ejecutó GitHub Actions; el siguiente paso es subir el cambio y revisar el nuevo run.
## Referencias visuales del objeto — 17 de noviembre de 2026

Se incorporaron en `docs/imagenes/` dos ilustraciones WebP optimizadas: una representación exterior orientativa del resultado y una vista conceptual del montaje interno. Se enlazaron desde la definición y la guía de firmware, indicando que la segunda no es un esquema de conexiones comprobado. Las fuentes PNG proporcionadas se convirtieron localmente; no se validó ningún componente ni cableado físico.

Comprobación: las dos imágenes se abren y se convirtieron desde los adjuntos locales. No se ejecutaron pruebas de software ni se revisó un montaje real.

## Primera prueba física de Waveshare ESP32-S3-Touch-LCD-4B — 28 de noviembre de 2026

Carlos conectó la placa recibida por USB TO UART, compiló el firmware de diagnóstico v0.1 con ESP-IDF v5.5.5 (`idf.py set-target esp32s3`, `idf.py reconfigure`, `idf.py build`) y ejecutó `idf.py -p PORT flash monitor`. Confirmó que las vistas de diagnóstico, imagen decorativa, carátula de prueba y QR se muestran en pantalla y que el ciclo funcionó durante 10 minutos sin fallos visibles. El QR usa el valor ficticio `cuadro-demo`.

Esta es una comprobación física reportada por el propietario: valida el arranque básico de esta unidad y la pantalla con el firmware de diagnóstico. No se conectaron AW9523B, pulsadores, encoder, altavoz ni alimentación externa; tampoco se probaron táctil, Wi-Fi, audio o controles. El modo de diagnóstico no es el arranque normal del producto. La guía reproducible por comandos está en [firmware/README.md](../firmware/README.md#prueba-rápida-de-la-placa-por-comandos). No se ejecutaron pruebas adicionales de software en esta actualización documental.

### Diagnóstico provisional con botones integrados

Se modificó el diagnóstico para detener el pase automático y permitir probar visualmente los huecos 1 y 2 con los botones integrados: BOOT/GPIO0 activa o detiene el hueco 1; PWR/TCA9554 EXIO4 activa o detiene el hueco 2. Mantener BOOT durante 2 s muestra el QR ficticio durante 20 s y no genera una acción corta al soltar. Se añadió antirrebote de 40 ms. Ambos huecos usan la carátula local de muestra, con metadatos distintos; no hay reproducción de audio. PWR solo debe pulsarse brevemente por su función de energía.

La lectura PWR usa el TCA9554 integrado en la placa; no se conecta ni inicializa el AW9523 externo. GPIO0 y EXIO4 se revisaron contra el esquema oficial de Waveshare enlazado en [HARDWARE.md](HARDWARE.md). ESP-IDF v5.5.5 `idf.py build` terminó correctamente y generó el binario diagnóstico v0.2. Aún no se ha cargado esta versión ni comprobado la respuesta de botones en hardware; el siguiente paso es flashear y probar pulsaciones cortas de ambos botones y la pulsación larga de BOOT.

### Tipografía y transiciones de pantalla

Carlos cargó la v0.2.1 en la placa y comunicó que al arrancar veía la pantalla en blanco, habían desaparecido los textos y la transición no se había suavizado. La revisión del código encontró que `lv_font_conv` había generado mapas de glifos comprimidos (`bitmap_format = 1`) mientras `CONFIG_LV_USE_FONT_COMPRESSED` está desactivado en el firmware. Se regeneran las fuentes Noto Sans de 16/20 px con `--no-compress`, manteniendo ASCII y Latin-1.

También se sustituyó la carga animada de pantallas nuevas por un fundido de entrada de 280 ms del contenido dentro de la pantalla activa. Esto evita borrar/cargar raíces de pantalla en LVGL durante el inicio y deja la resolución, el fondo y el ciclo de pantalla del BSP intactos. El firmware se identifica como `0.2.2-diagnostico-botones`. `idf.py build` completó con ESP-IDF 5.5.5; el simulador también compiló y `git diff --check` pasó. Carlos cargó v0.2.2 y confirmó que las tildes aparecen. La nueva transición y el arranque no se registraron por separado en esa comprobación; la siguiente v0.3 los reemplaza con las pantallas de red.

### Portal Wi-Fi y lectura Firebase de placa

Por instrucción de Carlos, la siguiente prueba de pantalla implementa el flujo Wi-Fi ya definido: AP temporal WPA2 con QR, portal HTTP local, listado de redes y envío local de credenciales. Se guardan en NVS solo después de obtener una dirección IP; no se imprimen en el log. Al conectarse, el firmware consulta `frames/{SHA-256(charlie)}/slots.json` mediante HTTPS y el certificado bundle de ESP-IDF. La consulta es de solo lectura y no usa Admin SDK, token Firebase, Storage ni Render. La URL RTDB local está en el `sdkconfig` ignorado por Git; el identificador es una configuración de compilación para esta prueba.

Verificación de software: `idf.py build` terminó con ESP-IDF 5.5.5 y generó el binario `0.3.0-prueba-wifi-rtdb` (0x23ab90 bytes; 85 % de la partición de aplicación libre). La primera compilación encontró el nombre de función SHA256 distinto en Mbed TLS 3; se corrigió y la compilación final pasó. Por separado, se ejecutó un GET público y de solo lectura a RTDB desde el Mac con `charlie`: respondió correctamente con tres huecos publicados; no se imprimieron URL ni títulos.

Carlos cargó v0.3 y confirmó desde un móvil que pudo configurar la conexión Wi-Fi y que la placa cargó los datos de Firebase. Tras reiniciar la placa, confirmó que conserva la configuración de conexión. Esta es una comprobación física reportada por el propietario. No se indicó el sistema operativo del móvil, así que no se atribuye esta prueba por separado a iPhone o Android. No se probaron portadas, audio, AW9523B ni controles externos; el firmware no registra la contraseña ni respuestas completas de Firebase.

## Activación de ESP-IDF desde una terminal nueva — 28 de noviembre de 2026

Se aclaró en la guía de firmware que `./install.sh esp32s3` instala una vez las herramientas y el entorno Python propio de ESP-IDF, y que debe ejecutarse fuera del `.venv` del proyecto. En cada terminal nueva basta con `source ~/esp/esp-idf/export.sh`; se comprueba con `idf.py --version` antes de compilar. Se documentó la recuperación si falta `idf5.5_py3.12_env` y se quitó el alias que fijaba una ruta Python 3.9. `git diff --check` pasó. No se ejecutó de nuevo la compilación porque solo cambió documentación; la compilación v0.3 ya está registrada arriba y el flasheo físico sigue pendiente.

## Portada JPEG de Firebase en la placa — 28 de noviembre de 2026

La prueba v0.4 añade lectura de `image_key` en RTDB y descarga HTTPS de un solo JPEG de Storage para mostrar portada, título y artista. La ruta debe pertenecer al SHA-256 del identificador de prueba; se limitan el archivo a 512 KiB y cada dimensión a 512 px. Se añadió `espressif/esp_jpeg` 1.3.2 fijado en el manifiesto. El bucket se configura en `menuconfig` y queda local en `sdkconfig`, ignorado por Git.

Verificación: `idf.py build` completó en ESP-IDF 5.5.5; el binario v0.4 fue de 0x23c180 bytes, con 85 % de la partición libre. El simulador C++/LVGL compiló. Desde el Mac, un GET de solo lectura con `charlie` descargó una portada JPEG válida de 480 × 480 y 54 690 bytes; no se imprimieron URL, ruta ni título. Carlos cargó la v0.4: confirmó que aparecen la portada y los textos, pero informó que los colores de la imagen salen rotos. La compilación y GET desde Mac no verifican el renderizado físico. La v0.3 de portal Wi-Fi, lectura RTDB y reconexión tras reiniciar sí está probada en la placa por reporte de Carlos.

### Corrección de bytes RGB565 de la portada — 28 de noviembre de 2026

El decodificador de la portada se había configurado con `swap_color_bytes=1`. Eso intercambiaba los dos bytes de cada píxel, aunque la imagen LVGL `RGB565` de la vista espera los bytes en orden little-endian, igual que los recursos RGB565 ya generados para el firmware. Se cambió la opción a `0` y se identificó el build como `0.4.1-prueba-portada-rgb565`.

Verificación de software: `idf.py build` pasó con ESP-IDF 5.5.5; binario v0.4.1 de 0x23c170 bytes, con 85 % de la partición libre. El renderizado de esta corrección no se ha probado aún en la placa. Siguiente: cargar v0.4.1 y comprobar colores, imagen, textos y estabilidad. No se cambiaron datos ni reglas de Firebase.


### Colores confirmados y selección provisional de huecos — 28 de noviembre de 2026

Carlos cargó v0.4.1 y confirmó que los colores de la portada ya se ven correctamente en la Waveshare. Queda registrada como comprobación visual física reportada por el propietario.

La v0.4.2 añade selección visual de huecos 1 y 2 con los botones de la propia placa: BOOT/GPIO0 selecciona el hueco 1 y PWR lee EXIO4 mediante el TCA9554 integrado para seleccionar el hueco 2. Se usa antirrebote de 40 ms; PWR se pulsa brevemente por su función de energía. No se conecta ni se usa el AW9523B externo. Se muestra el número del hueco junto a los metadatos. El audio y los controles de producto no están implementados.

Verificación de software: `source "$HOME/esp/esp-idf/export.sh"` e `idf.py build` completaron con ESP-IDF v5.5.5. El binario `0.4.2-prueba-seleccion-slots` mide 0x23cd10 bytes y deja 85 % de la partición de aplicación libre. El primer intento detectó una declaración global ausente, que se corrigió antes de la compilación final. No se ha flasheado ni probado físicamente la selección de botones; es el siguiente paso. `git diff --check` pasó. Se intentó compilar el simulador compartido, pero CMake tiene configurado `FETCHCONTENT_SOURCE_DIR_SDL2=/tmp/cuadro-sdl2` y esa carpeta ya no existe; no se reconstruyó el simulador en esta fase.


### Loader de selección de hueco — 28 de noviembre de 2026

La v0.4.3 muestra inmediatamente un spinner y el número del hueco tras detectar una pulsación corta de BOOT/PWR. La descarga de la portada ocurre después de presentar el loader; al completarse, aparece la portada con título y artista. Si falla o el hueco está vacío, se muestra el estado correspondiente. Si durante una descarga se pulsa el otro botón, se descarta el resultado anterior y se procesa la selección más reciente.

Verificación de software: `idf.py build` completó con ESP-IDF v5.5.5; el binario v0.4.3 mide 0x23d000 bytes y deja 85 % de la partición libre. `git diff --check` pasó. No se ha comprobado todavía la animación del loader en pantalla real.


### Diagnóstico de imagen descolocada y doble framebuffer — 28 de noviembre de 2026

La foto aportada por Carlos muestra regiones de fotogramas y elementos de pantalla mezclados. La configuración efectiva del BSP era `CONFIG_BSP_LCD_RGB_BUFFER_NUMS=1` con `CONFIG_BSP_DISPLAY_LVGL_AVOID_TEAR` desactivado. Esto es consistente con tearing: LVGL actualiza el único framebuffer mientras el panel RGB lo lee para refrescar la pantalla.

La v0.4.4 activa dos framebuffers RGB, `BSP_DISPLAY_LVGL_AVOID_TEAR` y el modo `FULL_REFRESH` que ofrece Waveshare BSP 2.0.0. El segundo framebuffer requiere unos 450 KiB adicionales de PSRAM a 480 × 480 RGB565. Se añadió esta configuración a `sdkconfig.defaults`; la compilación local usa también opciones equivalentes en el `sdkconfig` ignorado por Git.

Verificación: `idf.py reconfigure` generó la configuración con los tres flags activos; `idf.py build` completó con ESP-IDF v5.5.5 y generó el binario `0.4.4-doble-buffer` de 0x23d010 bytes, con 85 % de la partición de aplicación libre. `git diff --check` pasó. El diagnóstico concuerda con la configuración y la imagen, pero solo la carga de v0.4.4 permitirá confirmar físicamente que desaparece el efecto.


### Reducción de parpadeo del loader — 28 de noviembre de 2026

Carlos confirmó que el parpadeo persistía en v0.4.4, especialmente al cargar. Esa versión usaba `FULL_REFRESH`: el spinner animado provocaba invalidaciones repetidas y el fundido de entrada variaba la opacidad de toda la pantalla. La revisión local confirmó que el BSP admite `DIRECT_MODE` junto con doble framebuffer y antidesgarro.

La v0.4.5 conserva doble framebuffer y sincronización antidesgarro, cambia de `FULL_REFRESH` a `DIRECT_MODE` para refrescar las áreas modificadas y omite el fundido de entrada del loader. El spinner se conserva.

Verificación: el `sdkconfig` efectivo y `build/config/sdkconfig.h` confirman `CONFIG_BSP_LCD_RGB_BUFFER_NUMS=2`, `CONFIG_BSP_DISPLAY_LVGL_AVOID_TEAR=y` y `CONFIG_BSP_DISPLAY_LVGL_DIRECT_MODE=y`; `FULL_REFRESH` está desactivado. `idf.py reconfigure` y la compilación completa con ESP-IDF v5.5.5 pasaron. Binario v0.4.5 de 0x23d010 bytes; queda 85 % de la partición de aplicación libre. `git diff --check` pasó. No se ha probado físicamente esta versión; falta comprobar el parpadeo en la Waveshare.


### Cambio a pantallas preparadas fuera de la vista — 28 de noviembre de 2026

Tras confirmar que el parpadeo era un artefacto de renderizado, se cambió la vista compartida: en vez de limpiar y construir contenido sobre la raíz activa, `View` crea una pantalla LVGL nueva, la prepara completa y solo después ejecuta un cambio inmediato con `lv_screen_load_anim(..., LV_SCREEN_LOAD_ANIM_NONE, 0, 0, true)`. LVGL elimina la pantalla anterior al completar el cambio. Así el loader se conserva visible mientras se prepara la carátula y no se presenta el montaje progresivo de sus objetos.

La v0.4.6 incluye este cambio junto con el doble framebuffer antidesgarro y el modo directo de v0.4.5. Verificación: `idf.py build` completó con ESP-IDF v5.5.5; binario v0.4.6 de 0x23d580 bytes, 85 % de la partición de aplicación libre. `git diff --check` pasó. La transición preparada se compiló, pero falta comprobar su aspecto y estabilidad física en la Waveshare.

### QR musical con pulsación larga de BOOT — 29 de noviembre de 2026

La prueba de placa v0.4.7 añade al botón integrado BOOT el gesto ya acordado para el botón 1: una pulsación corta selecciona el hueco 1 al soltar antes de 2 s; mantenerlo 2 s muestra el QR musical durante 20 s y suprimir la acción corta. Mientras se ve el QR se ignoran nuevas selecciones de los botones integrados. Al expirar el temporizador, la vista restaura la portada, loader o estado Firebase que se mostraba previamente. PWR conserva la selección corta del hueco 2. No se conecta ni utiliza el AW9523B externo y no hay reproducción de audio.

Verificación: `source "$HOME/esp/esp-idf/export.sh"` e `idf.py build` pasaron con ESP-IDF v5.5.5; binario v0.4.7 de 0x23dba0 bytes, 85 % de la partición de aplicación libre. `git diff --check` pasó. Carlos cargó v0.4.7 en la Waveshare y confirmó que el QR aparece al mantener BOOT. Queda comprobar por separado la pulsación corta, duración visible de 20 s, retorno a la vista previa y que soltar tras el gesto largo no selecciona el hueco 1. También queda revisar loader y estabilidad visual, que aún no se han confirmado en las versiones posteriores a v0.4.1.

### Reproducción MP3 con precarga inicial y caché de portadas — 29 de noviembre de 2026

La versión v0.4.9 añade reproducción MP3 bajo demanda por el códec/altavoz de la Waveshare. Al recibir las selecciones de RTDB, una tarea de fondo intenta precargar los primeros 64 KiB de cada MP3 a PSRAM. Al pulsar un hueco, el decodificador consume ese prefijo y la petición HTTPS continúa con `Range: bytes=<prefijo>-`; si no hay prefijo válido, intenta la descarga secuencial completa sin almacenarla. No hay reproducción automática ni escritura Firebase. Los tres huecos tienen caché de portada JPEG independiente en PSRAM para evitar descargas al alternar si `image_key` no cambió.

Verificación local: `source "$HOME/esp/esp-idf/export.sh" && cd firmware/esp32 && idf.py reconfigure && idf.py build` completó con ESP-IDF v5.5.5. Binario v0.4.9 de 0x2dc1a0 bytes; queda 81 % de la partición de aplicación libre. `git diff --check` pasó. No se ha flasheado ni probado audio, compatibilidad de Range de Firebase Storage, latencia de inicio, detención/cambio de canción ni caché en la Waveshare. La compilación no acredita funcionamiento físico. No intervienen AW9523B ni pulsadores externos.


### Buffer de reproducción y recuperación temporal de RTDB — 30 de noviembre de 2026

La v0.4.10 separa recepción HTTPS y decodificación/salida I2S con una cola de streaming de 128 KiB en PSRAM, para que las pausas de red no detengan inmediatamente la escritura de PCM. Al arrancar conserva la imagen decorativa y no elige por defecto el primer slot; tras leer RTDB prepara portadas y prefijos y espera la pulsación del usuario. El prefijo precargado se pone en la cola antes de iniciar el consumidor y la descarga del resto arranca en una tarea concurrente. El monitor registra que RTDB se leyó y cuándo termina la precarga de portadas, sin escribir identificadores ni respuestas remotas. Las selecciones cortas no vuelven a consultar RTDB; solo el sondeo periódico refresca el snapshot. Las lecturas periódicas esperan a que termine el audio y la precarga inicial no corre a la vez que la descarga de portadas. Ante un fallo temporal de RTDB se conserva la vista/selección anterior y se reintenta con espera incremental. Se añade log técnico con resultado HTTP y error ESP-IDF sin imprimir datos de Firebase.

Verificación local: `source "$HOME/esp/esp-idf/export.sh" && cd firmware/esp32 && idf.py build` pasó con ESP-IDF 5.5.5. Binario v0.4.10 de 0x2dd880 bytes; 81 % de la partición de aplicación libre. `git diff --check` pasó. No se ha flasheado ni validado en la Waveshare: faltan calidad audible, continuidad del buffer, Range, cancelación/cambio de hueco y recuperación tras caída RTDB. No se ejecutaron suites de tests.

### Corrección de reinicio durante la cancelación de audio — 30 de noviembre de 2026

Carlos reportó un reinicio al parar el hueco 2: `tlsf_free` detectó un bloque ya liberado durante `vStreamBufferDeleteWithCaps`, después de fallar una conexión TLS RTDB. Se cambió el almacenamiento del stream buffer para alojar su estructura de control FreeRTOS en RAM interna y únicamente los 128 KiB de datos en PSRAM. La limpieza ahora usa la API de eliminación de buffers estáticos y libera explícitamente ambos bloques. Se eliminó el semáforo de terminación del HTTP: la tarea publica una marca atómica después de limpiar el cliente, y el consumidor espera esa marca antes de liberar el buffer. Se añadió además una validación de que el decodificador no reporte más bytes consumidos de los disponibles.

En esta misma compilación se subió el volumen inicial del altavoz integrado del 12 % al 50 % a petición de Carlos.

Verificación local: `source "$HOME/esp/esp-idf/export.sh" && cd firmware/esp32 && idf.py build` completó con ESP-IDF 5.5.5; binario 0x2dd7c0 bytes y 81 % libre. `git diff --check` pasó. No se conectó ni flasheó la placa; la causa se trata como hipótesis basada en la ruta de destrucción observada, pendiente de confirmar con repetidas pruebas físicas de reproducir, parar y cambiar de hueco, incluyendo una desconexión de red. El volumen real y la posible distorsión a 50 % también requieren escuchar la salida física.

### Coordinación de vista, audio y peticiones de red — 30 de noviembre de 2026

Carlos informó que la portada aparecía antes de oír el audio en algunos casos y que otras veces el sonido empezaba mientras seguía visible el loader. Se añadió una condición: la tarea de audio espera a que el hueco seleccionado tenga portada o un estado de error ya presentado. RTDB, descargas de portada, precarga MP3 y reproducción usan un mutex común para no ejecutar conexiones HTTPS/TLS a la vez. Se movió la espera de RTDB antes de comenzar una lectura de sondeo durante audio. Logs diferenciados muestran si existe prefijo MP3 precargado o se usa streaming completo.

Verificación local: `source "$HOME/esp/esp-idf/export.sh" && cd firmware/esp32 && idf.py build` completó con ESP-IDF 5.5.5; binario 0x2ddc80 bytes, 81 % libre. `git diff --check` pasó. No hay validación física todavía. Esta fase queda pendiente de probar en la Waveshare: portada/error visible antes de que empiece el sonido, ausencia de loader retenido, tiempo hasta el primer audio con y sin prefijo, parada/cambio repetidos, heap estable y que no haya RTDB concurrente durante reproducción. No se añaden más funciones hasta revisar esos resultados.

Después de esa compilación, Carlos pidió aumentar el volumen inicial al 70 %. Se cambió la constante y la guía. `idf.py build` volvió a pasar con ESP-IDF 5.5.5; binario 0x2ddc80 bytes, 81 % libre. `git diff --check` pasó. Queda pendiente escuchar la salida real para revisar distorsión.

### Preparación local de huecos antes de habilitar selección — 30 de noviembre de 2026

La v0.4.13 cambia la preparación de medios a una fase previa a habilitar los botones: lee la instantánea RTDB, guarda en RAM tipo/título/artista/claves de medios y URL de emisoras, descarga las portadas de todos los huecos y precarga hasta 64 KiB de cada canción en PSRAM. Una selección presenta la portada desde caché y comienza audio desde el prefijo; el resto sigue por HTTPS Range. La pulsación no provoca descarga de portada ni lectura RTDB. Se elimina la tarea de precarga tardía, y la preparación de nuevos snapshots vuelve a bloquear brevemente selecciones hasta terminar. Los huecos cuya precarga falla quedan registrados y usan streaming completo; no se detiene el arranque por un fallo parcial. La radio queda limitada a guardar sus metadatos/URL; reproducción pendiente.

Verificación local: `source "$HOME/esp/esp-idf/export.sh" && cd firmware/esp32 && idf.py build` completó con ESP-IDF 5.5.5; binario 0x2de670 bytes y 81 % de partición libre. `git diff --check` pasó. No se ha flasheado ni probado en la Waveshare. Comprobar físicamente cuánto tarda la preparación al arrancar, que el log confirme prefijo para cada canción, que cambiar de hueco muestre al instante la portada local e inicie desde el prefijo, que las estaciones reporten URL guardada, y repetir parada/cambio revisando reinicios y errores de heap/TLS. No añadir el reproductor de radio hasta cerrar estos puntos.


### Indicador de audio y ping al mostrar QR — 30 de noviembre de 2026

La vista de una canción muestra «Preparando audio...» hasta que la primera escritura PCM al códec tiene éxito. Si falla la reproducción, muestra un error en vez de dejar el loader indefinidamente. Al aparecer el QR musical se agenda `GET /health` a Render, sin ID ni credenciales; se limita a una petición por minuto, no bloquea la pantalla y comparte el mutex HTTPS con el streaming. Si ya hay audio, espera a que termine antes de abrir TLS.

Verificación local: `source "$HOME/esp/esp-idf/export.sh" && cd firmware/esp32 && idf.py build` pasó con ESP-IDF 5.5.5; binario 0x2df460 bytes, 81 % libre. `git diff --check` pasó. Prueba física pendiente: observar loader hasta primer sonido, confirmar error tras fallo de stream, mantener BOOT para abrir el QR y revisar en monitor `Enviando GET /health a Render` seguido de respuesta/error; comprobar que el ping no corte ni degrade el audio. HTTP 200 solo confirma la respuesta del endpoint en ese instante.


### Reinicio de reproducción del mismo slot — 30 de noviembre de 2026

La sesión de audio ahora comprueba una generación de solicitud además del índice del slot. Detener y seleccionar de nuevo el mismo índice invalida la descarga/decodificador anterior, evitando que una sesión vieja se confunda con la nueva y deje la vista esperando el callback de primer audio. El callback y la limpieza final solo afectan a la generación que inició esa reproducción.

Verificación local: `source "$HOME/esp/esp-idf/export.sh" && cd firmware/esp32 && idf.py build` pasó con ESP-IDF 5.5.5; binario 0x2df5b0 bytes, 81 % libre. `git diff --check` pasó. Prueba física pendiente: seleccionar un slot, parar con el mismo botón, volver a seleccionarlo enseguida; confirmar que el loader desaparece al empezar el audio. Repetir varias veces y probar también el cambio a otro slot durante la cancelación.


### Favicon de emisoras en el firmware — 30 de noviembre de 2026

El firmware ahora lee el campo `favicon` de RTDB para `kind=station`, descarga el recurso bajo límites y reutiliza la caché de imágenes por slot; no trata `favicon` como `image_key` de Storage. El decodificador compartido del simulador se movió a `firmware/common/third_party`; la compilación ESP32 incluye solo JPEG y PNG y reserva su memoria temporal/salida en PSRAM. Se exige HTTPS y DNS IPv4 público, se limitan bytes/dimensiones y se bloquean redirecciones a destinos no HTTPS/públicos. Formatos no soportados y errores mantienen una vista informativa sin logo.

Verificación firmware local: `source "$HOME/esp/esp-idf/export.sh" && cd firmware/esp32 && idf.py build` pasó con ESP-IDF 5.5.5; binario 0x2e6a70 bytes, 81 % libre. `git diff --check` pasó en esa revisión. Al reconstruir el simulador para verificar la ruta compartida, CMake lo configuró, pero la compilación se detuvo porque Apple Clang no encontró cabeceras C++ estándar (`<string>`, `<algorithm>`, `<cstdint>`); no es una prueba del simulador. Validación física pendiente con logos JPEG/PNG reales y URL ausente/formatos no compatibles. Audio de emisoras sigue sin implementación.


### Reintento del favicon de radio y diagnóstico — 30 de noviembre de 2026

Cuando la precarga no deja imagen en la caché, seleccionar una emisora muestra un loader y repite la descarga HTTPS. Los fallos informan en el monitor solo una categoría y el número de hueco, sin URL. Así se diferencia una URL rechazada por protocolo/DNS, un error de transporte/HTTP, tamaño, formato/dimensiones o memoria.

Verificación local: `source "$HOME/esp/esp-idf/export.sh" && cd firmware/esp32 && idf.py build` pasó con ESP-IDF 5.5.5; binario 0x2e6f10 bytes, 81 % libre. `git diff --check` pasó. Validación física pendiente: flashear, seleccionar una emisora con favicon y revisar si se carga; si falla, copiar el log categorizado sin credenciales.


### Stack overflow de sonoro_buttons al reintentar logo — 30 de noviembre de 2026

El backtrace del log adjunto identifica el hook `vApplicationStackOverflowHook` y nombra la tarea `sonoro_buttons`. La precarga del favicon del slot 1 ya había fallado con `ESP_FAIL`; al seleccionar, esa tarea reintentaba DNS/HTTPS y la decodificación de la imagen con una pila de 3072 bytes. Se aumentó a 12288 bytes.

Verificación local: `source "$HOME/esp/esp-idf/export.sh" && cd firmware/esp32 && idf.py build` pasó con ESP-IDF 5.5.5; binario 0x2e6f10 bytes, 81 % libre. `git diff --check` pasó. Prueba física pendiente: flashear, probar dos veces el slot 1 y comprobar que no hay reinicio; confirmar si el favicon carga o leer el nuevo motivo de error en monitor.


### Redirección del favicon de radio — 30 de noviembre de 2026

El log físico de v0.4.18 registra `ESP_FAIL` tanto al precargar como al volver a intentar el favicon del slot 1; TLS valida el host y RTDB termina correctamente. La lectura previa de `Location` usaba `esp_http_client_get_header`, que obtiene cabeceras de petición. v0.4.19 captura la cabecera de respuesta mediante `HTTP_EVENT_ON_HEADER`, conserva la comprobación HTTPS/DNS público y limita las redirecciones. Compilación ESP-IDF 5.5.5 pasada: binario 0x2e6f10 bytes, 81 % libre. `git diff --check` pasó. Prueba física pendiente.


### Overflow de sonoro_firebase en v0.4.19 — 30 de noviembre de 2026

El log adjunto muestra `A stack overflow in task sonoro_firebase` poco después de comenzar la precarga de medios, sin interacción. Después aparece un `StoreProhibited` en el procesamiento Wi-Fi. La hipótesis principal es que el segundo panic es consecuencia de la pila corrompida; no se puede confirmarlo solo con ese backtrace. Firebase comparte en una tarea la lectura RTDB y la decodificación PNG/JPEG; se aumenta la pila de 8192 a 24576 bytes en v0.4.20. `idf.py build` pasó con ESP-IDF 5.5.5: binario 0x2e6f00 bytes, 81 % libre; nueva prueba física pendiente.


### Inicialización I2S compitiendo con TLS — 30 de noviembre de 2026

En el primer intento de slot 2 con v0.4.20, el log registra fallo de reserva DMA (`allocate DMA buffer failed`) durante la apertura del códec, después de iniciar la solicitud HTTPS Range; el SDK cae en `LoadProhibited` al continuar esa apertura incompleta. Un arranque posterior llega a `Reproducción iniciada`, pero el log adjunto termina inmediatamente después y no confirma sonido ni fin del stream. v0.4.21 retiene el HTTPS Range hasta haber consumido el prefijo local y abierto/sacado PCM por I2S. Sin prefijo, descarga desde el comienzo. `idf.py build` pasó con ESP-IDF 5.5.5: binario 0x2e70c0 bytes, 81 % libre. `git diff --check` pasó; prueba física pendiente.


### Confirmación del primer PCM — 30 de noviembre de 2026

El log de v0.4.20 termina tras el mensaje de apertura del códec y no permite afirmar que se haya escrito PCM. v0.4.22 renombra ese hito a `Códec listo` y añade `Primer bloque PCM enviado al códec` únicamente después de un `esp_codec_dev_write` exitoso. El slot 1 contiene radio, cuyo audio está pendiente; el slot 2 contiene el MP3. `idf.py build` pasó con ESP-IDF 5.5.5: binario 0x2e7140 bytes, 81 % libre. `git diff --check` pasó; prueba física pendiente.


### Regresión de audio `HTTP 0, ESP_OK` — 30 de noviembre de 2026

Carlos reportó que v0.4.22 no reproduce la canción. El log muestra `Falló la reproducción ... (HTTP 0, ESP_OK)`: no se hizo una petición HTTP ni se recibió estado. El cambio de orden había aplazado el downloader hasta consumir el prefijo, pero el bucle terminaba en ese punto y no alcanzaba el bloque que inicia la tarea. v0.4.23 mantiene el bucle activo mientras el Range pendiente no haya arrancado. La radio sigue sin reproductor; no interpretar su vista/logo como reproducción implementada. `idf.py build` pasó con ESP-IDF 5.5.5: binario 0x2e7160 bytes, 81 % libre. `git diff --check` pasó; prueba física pendiente.


### Reproducción directa de emisoras — 30 de noviembre de 2026

El mensaje «El hueco 1 no contiene una canción MP3 reproducible» procedía de enviar cualquier selección sin `audio_key` al camino de canción. v0.4.24 clasifica `kind=station` y usa por separado la URL `url` y el códec `codec` guardados en RTDB. El reproductor abre streams HTTPS MP3 o AAC/AAC+, solicita no recibir metadatos ICY y los filtra si el servidor los envía. Hace una conexión breve para preparar 32 KiB y libera TLS antes de inicializar salida I2S; tras el primer PCM reconecta para mantener la emisora en vivo. Cambios de slot o parada cancelan la solicitud activa. MP3 de canciones sigue usando Storage y HTTP Range.

Verificación local: `source "$HOME/esp/esp-idf/export.sh" && cd firmware/esp32 && idf.py build` pasó con ESP-IDF 5.5.5; binario 0x2e7ff0 bytes, 81 % libre. `git diff --check` pasó. No se ejecutó una prueba física ni se puede afirmar que la emisora de Carlos suene hasta cargar v0.4.24; validar slot 1, logs `Primer bloque PCM enviado al códec` y cambios/parada sin reinicios. Las URLs de stream requieren HTTPS y DNS IPv4 público; códecs no soportados dan error explícito.


### Diagnóstico de loader al repetir emisora/canción — 30 de noviembre de 2026

Carlos informa que la radio suena al primer intento, pero al volver a seleccionarla queda el loader; también reporta que el slot de canción no llega a sonar. Los logs aportados solo incluyen la parada del slot 2 y la siguiente solicitud, por lo que no muestran si la tarea de audio llega a arrancar, espera el mutex de red o inicia HTTPS. v0.4.25 añade logs de esas etapas, un límite de 10 s para esperar el mutex de red, otro de 30 s hasta el primer PCM y cancelación del downloader por fallo para que el loader no quede infinito y se pueda reintentar.

En el Mac había un `idf.py -p /dev/cu.usbmodem14201 flash monitor` abierto mientras se compilaba. Ese monitor lee el puerto serie y no mantiene una tarea de reproducción en el ESP32; sí ocupa el puerto e impide abrir otro monitor o flashear hasta cerrarlo con Ctrl+C. La compilación ESP-IDF 5.5.5 pasó para v0.4.25; binario 0x2e8740 bytes, 81 % libre. `git diff --check` pasó. Falta flashear, probar canción y detener/reiniciar radio varias veces; recoger los nuevos logs de etapa si vuelve a fallar.


### Cancelación real al cambiar de slot — 30 de noviembre de 2026

El log de v0.4.25 demuestra la causa: la radio del hueco 1 envió su primer PCM, pero al seleccionar el hueco 2 no aparece «Reproductor ... finalizó» ni respuesta/cierre del downloader; la tarea de audio queda ocupada, y las solicitudes siguientes solo cambian la selección pendiente. En ESP-IDF, `esp_http_client_perform()` procesa el cuerpo completo de forma bloqueante; el callback `HTTP_EVENT_ON_DATA` no propaga su valor de retorno al lector HTTP, por lo que retornar `ESP_FAIL` desde ahí no cancela el stream. La documentación oficial ofrece el flujo explícito `open` → `fetch_headers` → `read` → `close`, que permite que la aplicación controle la lectura. v0.4.26 aplica ese flujo al MP3 y la radio, procesa bloques de 4096 bytes, comprueba cambio de generación/cancelación entre bloques y usa lecturas con timeout de 6 s. Al alcanzar la precarga de radio de 32 KiB, cierra la conexión antes de inicializar I2S; luego vuelve a abrir el stream en vivo.

Verificación local: `source "$HOME/esp/esp-idf/export.sh" && cd firmware/esp32 && idf.py build` pasó con ESP-IDF 5.5.5; binario 0x2e8d70 bytes, 81 % libre. La prueba física posterior de Carlos con v0.4.26 confirmó radio, canción, primer PCM y alternancia repetida sin reinicio ni assert de heap. La v0.4.27 añade reintento de apertura TLS; su recuperación automática aún requiere validación física.


### Reintento de fallo transitorio TLS al iniciar audio — 30 de noviembre de 2026

El log físico de v0.4.26 muestra que radio y canción alternan varias veces y producen PCM, sin reinicio ni assert de heap. Una conexión de radio falla con `mbedtls_ssl_setup returned -0x7F00` (`MBEDTLS_ERR_SSL_ALLOC_FAILED`), que ESP-IDF presenta como `ESP_ERR_HTTP_CONNECT`; la siguiente pulsación conecta correctamente. La v0.4.27 añade un reintento de conexión por sesión, una vez que `esp_http_client_cleanup` libera los recursos del intento anterior, espera 350 ms y registra heap interno libre y bloque mayor. El reintento solo aplica a fallo de apertura; no oculta ni repite errores de estado HTTP, lectura, decodificación o cancelación. Los mensajes `i2s_channel_disable ... has not been enabled yet` y `Failed to decode aac frame, error:30` también aparecen en el log aunque el códec recibe PCM; quedan como observaciones secundarias. La imagen 512 × 512 del hueco 3 supera el límite actual de imagen.

Verificación local: `env -u VIRTUAL_ENV -u PYTHONHOME -u PYTHONPATH bash -lc 'source "$HOME/esp/esp-idf/export.sh" && cd firmware/esp32 && idf.py build'` pasó con ESP-IDF 5.5.5; binario 0x2e8ec0 bytes, 81 % libre. `git diff --check` pasó. Verificación física pendiente solo para esta revisión: comprobar que el reintento TLS automático recupera una apertura fallida sin otra pulsación; la alternancia radio/canción, el primer PCM y la cancelación quedaron confirmados físicamente con v0.4.26.


### Normalización de logotipos de emisoras al guardar — 30 de noviembre de 2026

Al seleccionar una emisora de Radio Browser, la web envía su `favicon` a `POST /stations`. El backend descarga solo ese recurso de imagen (nunca la URL del stream), valida HTTPS y destinos públicos también en redirecciones, limita descarga a 2 MiB y dimensiones a 4096 por lado y 4 194 304 píxeles, recorta márgenes detectables y estira el primer fotograma a JPEG 480 × 480 antes de publicarlo en Storage. RTDB conserva la URL pública normalizada en `favicon` y `favicon_key` para que la limpieza retire el objeto al reemplazar la selección. Ante fallo de imagen/Storage guarda la emisora con el favicon de origen y devuelve `logo_normalized: false`; la web lo comunica. `favicon` ausente devuelve `null`. Se agregó el modelo de respuesta OpenAPI y se actualizaron guías API, web y API paso a paso.

Pendiente validar con tests aislados de descarga/normalización/limpieza, comprobar compilación Python y sintaxis JS, y probar selección real con Storage y Waveshare. No se usaron Firebase ni URL externas durante esta implementación; no se desplegó la API ni los estáticos. Para producción deben desplegarse ambos componentes.


### Vista previa, carga propia y recorte de logotipos — 30 de noviembre de 2026

La web muestra una vista previa del logo de Radio Browser antes de guardar y permite cargar una imagen propia PNG/JPEG/WebP/GIF/SVG (máximo 2 MiB). La API recibe la imagen como Data URL acotada; si se elige un archivo propio tiene prioridad sobre `favicon`. CairoSVG rasteriza vectores con referencias externas bloqueadas; Pillow recorta margen transparente y fondos exteriores uniformes, luego estira el contenido a JPEG 480 × 480 para llenar el cuadrado aunque se deforme si no es cuadrado. Las descargas externas reintentan una vez errores HTTP 429/5xx y fallos de transporte; la API incluye `logo_warning` sin URL y la interfaz comunica el motivo. La emisora se guarda aunque la imagen no pueda normalizarse.

Verificación local: compilar módulos Python, comprobar sintaxis de `web/app.js` y ejecutar `git diff --check`. No se ejecutan suites de tests ni servicios reales en esta fase. Pendiente comprobar la vista previa y selección de archivo en móvil, pruebas aisladas de bordes/transparencias/formatos, Firebase Storage y resultado físico en Waveshare. No desplegado.

### Relleno completo del cuadrado del logo — 1 de diciembre de 2026

Tras detectar y recortar márgenes, el conversor redimensiona la imagen directamente a 480 × 480 sin conservar proporción, con lo que ocupa el área completa de pantalla. Se acepta la posible deformación para ampliar el logo. Pendiente validación visual con imágenes de emisoras y prueba en la placa; no desplegado.

### Conversión segura de SVG de emisoras — 1 de diciembre de 2026

Se añadió CairoSVG para convertir SVG a PNG en memoria, salida limitada a 480 × 480, antes de la normalización JPEG. `unsafe=False`; se rechazan DTD/entidades, scripts, `foreignObject` y referencias externas para evitar carga de recursos remotos. Docker instala `libcairo2`; para desarrollo nativo macOS requiere Cairo instalado con Homebrew. Pendiente verificar build Docker y casos SVG válidos/no válidos; no se ejecutaron tests ni se probó servicio real.


### Reproducción con solo imagen — 1 de diciembre de 2026

Se desactivaron por constante las capas de texto y los indicadores de audio sobre la portada/logo en la vista compartida, conservando el código para futura reactivación. Los estados de carga y error siguen registrados internamente. Compilación ESP-IDF 5.5.5 completada: binario 0x2e87a0 bytes, 81 % de partición libre. Revisión visual en simulador y prueba física pendientes; no se usaron servicios ni se cargó en hardware.

### Indicadores de carga sobre las imágenes — 1 de diciembre de 2026

Se añadió un spinner pequeño sobre la imagen decorativa desde el inicio. En el primer ciclo se conserva mientras falla RTDB y se oculta cuando termina la preparación local de los huecos; las pulsaciones continúan filtradas hasta `SLOTS_READY`. También se reactivó el overlay breve «Preparando audio…» sobre la carátula/logo durante el inicio de canción o emisora, sin reactivar título, artista ni badge. El indicador se retira al primer PCM y muestra error si falla la reproducción. Se actualiza la pantalla activa mediante objetos LVGL, sin sustituir la imagen para cambiar el estado del loader.

Verificación local: `env -u VIRTUAL_ENV -u PYTHONHOME -u PYTHONPATH bash -lc 'source "$HOME/esp/esp-idf/export.sh" && cd firmware/esp32 && idf.py build'` completó con ESP-IDF 5.5.5; binario 0x2e8c00 bytes, 81 % de partición libre. `git diff --check` pasó. No se cargó en hardware ni se revisó visualmente en simulador; quedan por confirmar tamaño/posición, retirada tras preparación y retirada al iniciar audio en Waveshare.

En v0.4.35 el spinner de audio adopta los mismos 32 × 32 px, anclaje inferior derecho, margen de 22 px y colores del loader de home. Se elimina el panel/texto durante la carga; los errores siguen usando su banda informativa. `idf.py build` completó con ESP-IDF 5.5.5; binario 0x2e8b90 bytes, 81 % de partición libre. `git diff --check` pasó. La similitud visual exacta aún requiere inspección del simulador/placa; no se cargó hardware.

En v0.4.36, el fin `Completed` de un MP3 vuelve a la imagen decorativa. El cierre se coordina con la generación de reproducción y el bloqueo de selección para evitar que una finalización antigua oculte una nueva selección. Los streams de radio no usan este retorno; fallos y cancelaciones tampoco cuentan como finalización normal. `idf.py build` completó con ESP-IDF 5.5.5; binario 0x2e8c90 bytes, 81 % de partición libre. `git diff --check` pasó. Quedan la prueba física de fin de canción, cambio de slot cerca del final y permanencia de radio; no se ha cargado en hardware.

## Imagen decorativa de reposo — 1 de diciembre de 2026

Se implementó el selector en la web y API separada para guardar/restaurar la imagen. El procesamiento produce JPEG 480 × 480 con recorte centrado a partir del encuadre elegido en navegador; Storage guarda un objeto versionado por cuadro y la limpieza preserva referencias activas. La regla RTDB permite leer `home_image` sin abrir lecturas de `jobs` o listados.

No se ejecutaron pruebas automatizadas ni verificaciones de sintaxis por instrucción de no ejecutar tests/verificaciones sin petición del usuario. No se llamó a Firebase/Render, no se desplegaron reglas o servicios y no se probó en navegador/móvil ni ESP32. Requiere revisión y validación integrada posterior; la pantalla del firmware todavía no carga esta imagen dinámica.

### Recompilación ESP32 v0.4.36 — 1 de diciembre de 2026

`source "$HOME/esp/esp-idf/export.sh" && cd firmware/esp32 && idf.py build` completó en macOS con ESP-IDF 5.5.5, LVGL 9.5.0 y BSP Waveshare 2.0.0. Binario `cuadro_sonoro_diagnostic.bin`: 0x2e8c90 bytes; 81 % libre en la partición de aplicación. No se cargó a la placa ni se ejecutaron pruebas físicas. La compilación no integra la imagen de reposo dinámica; esa función aún requiere cambios de firmware.

### Imagen de reposo desde Firebase en firmware v0.4.37 — 1 de diciembre de 2026

El firmware consulta `frames/{sha256}/home_image`, valida que `image_key` esté dentro del prefijo Storage del mismo cuadro y que termine en `.jpg`, descarga una sola vez cuando cambia, decodifica JPEG a RGB565 en PSRAM y utiliza esos píxeles en la pantalla Idle. Si no hay selección o se elimina, vuelve a la imagen compilada; si falla la lectura/descarga conserva la imagen actual. Al cambiar la imagen mientras suena una selección, no interrumpe esa vista y usa la nueva al volver a reposo. No modifica la ruta de audio.

Compilación `source "$HOME/esp/esp-idf/export.sh" && cd firmware/esp32 && idf.py build`: completada con ESP-IDF 5.5.5, BSP Waveshare 2.0.0 y LVGL 9.5.0. Binario `cuadro_sonoro_diagnostic.bin`, 0x2e92f0 bytes, 81 % libre. No se cargó en placa ni se consultó Firebase durante esta comprobación; queda pendiente confirmar el ID de firmware coincide con el cuadro de la web, lectura pública del nodo `home_image`, visualización, sustitución y restauración en la Waveshare.

### Compatibilidad con `home_image.image_url` — firmware v0.4.38, 1 de diciembre de 2026

El registro existente en RTDB publica `image_url` dentro de `home_image`. El lector inicial de v0.4.37 buscaba únicamente `image_key`, así que no encontraba una imagen aunque el objeto estuviera guardado correctamente. v0.4.38 acepta `image_key` o extrae la ruta del enlace `image_url`, después valida el bucket configurado, el prefijo SHA-256 del cuadro y la extensión JPEG antes de reutilizar la descarga segura de Storage.

`idf.py build` completó con ESP-IDF 5.5.5; binario `cuadro_sonoro_diagnostic.bin` de 0x2e9790 bytes, 81 % libre. No se cargó a la placa ni se volvió a consultar Firebase; confirmar lectura y visualización al flashear v0.4.38. El identificador de `menuconfig` debe ser el mismo al que pertenece `home_image`.

### Compatibilidad JPEG de imagen de reposo — firmware v0.4.39, 2 de diciembre de 2026

La causa del fallback fue una incompatibilidad de formatos: `backend/home_media.py` generaba JPEG progresivo, mientras el decodificador fijado `espressif/esp_jpeg` reconoce JPEG baseline/SOF0. El monitor indicó que la descarga no terminó en una imagen utilizable. v0.4.39 añade fallback `stb_image` para decodificar el JPEG progresivo que ya existe en Storage y lo convierte a RGB565 en PSRAM. Además, futuras imágenes se generarán baseline para el decodificador principal. Así, la imagen actual no requiere re-subida ni espera a desplegar la API para probar el firmware nuevo.

La compilación `source "$HOME/esp/esp-idf/export.sh" && cd firmware/esp32 && idf.py build` completó con ESP-IDF 5.5.5. Binario `cuadro_sonoro_diagnostic.bin`: 0x2e9a20 bytes, 81 % libre. No se cargó a la placa; falta flashear v0.4.39 y comprobar la visualización física.
