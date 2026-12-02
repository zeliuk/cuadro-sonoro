# Firmware y simulador

El firmware de placa se desarrolla con ESP-IDF; el simulador conserva SDL2. Las pantallas LVGL, QR, imágenes de diagnóstico y componentes de vista están en `firmware/common/`. El código que lee archivos, Firebase, teclado y ventana vive en `firmware/simulator/`; la inicialización del BSP y el arranque de la placa están en `firmware/esp32/`.

## Versiones fijadas

- ESP-IDF **v5.5.5**, objetivo `esp32s3` (instalación y compilación comprobadas en macOS Intel; Apple Silicon pendiente).
- CMake **3.30.5**, Ninja **1.11.1.1** para el entorno validado.
- Waveshare BSP `waveshare/esp32_s3_touch_lcd_4b` **2.0.0**.
- LVGL **9.5.0** en simulador y firmware.
- C++17 para las vistas compartidas.
- SDL2 **2.32.10 exacto** para escritorio.
- QR Code generator de Nayuki incluido con licencia MIT; `stb_image` se usa únicamente en el simulador y conserva su licencia upstream.

La placa incorpora ESP32-S3-WROOM-1-N16R8, 16 MB Flash, 8 MB PSRAM OPI, LCD RGB 480 × 480 con ST7701 y táctil GT911. El BSP oficial realiza la inicialización eléctrica y del bus; esta fase no usa el táctil. LVGL y BSP se fijan en el manifiesto de componentes, y ESP-IDF en esta guía. OTA no está configurado. El firmware diagnóstico usa una tabla de particiones de aplicación única.

La vista compartida entre simulador y placa utiliza fuentes Noto Sans de LVGL en 16 y 20 px con caracteres Latin-1 para acentos españoles. Las vistas cambian con un fundido de contenido de 280 ms sobre la pantalla activa. Las fuentes se generan sin compresión porque el LVGL del firmware no habilita `LV_USE_FONT_COMPRESSED`; el procedimiento está en [common/assets](common/assets/README.md).

## Prueba rápida de la placa por comandos

Esta secuencia compila, carga y abre el monitor del firmware diagnóstico. Se ejecuta en macOS desde una terminal Bash; la placa se conecta únicamente por el puerto **USB TO UART** con un cable de datos. No conectes AW9523B, pulsadores externos, encoder, altavoz ni alimentación externa durante esta prueba. Para seleccionar temporalmente las portadas se usan solo los botones integrados BOOT y PWR. La instalación desde cero está explicada más abajo en [ESP-IDF en macOS](#esp-idf-en-macos).

### Terminal nueva: activar ESP-IDF

No hace falta activar el entorno virtual Python del proyecto (`.venv`). Si el prompt muestra `(.venv)`, sal de él antes de instalar herramientas de ESP-IDF:

```bash
deactivate
```

Ejecuta `deactivate` solo si ves `(.venv)` en el prompt. La instalación de herramientas y del entorno Python propio de ESP-IDF se hace una vez. En una terminal sin `(.venv)`:

```bash
cd ~/esp/esp-idf
./install.sh esp32s3
```

Espera a que termine correctamente. No repitas `install.sh` en cada terminal. Cada vez que abras una terminal nueva, activa ESP-IDF así:

```bash
source "$HOME/esp/esp-idf/export.sh"
idf.py --version
```

La última orden debe mostrar `ESP-IDF v5.5.5`. Si `export.sh` indica que falta el entorno Python `idf5.5_py3.12_env`, comprueba que no ves `(.venv)`, vuelve a ejecutar `cd ~/esp/esp-idf && ./install.sh esp32s3`, espera a que acabe y luego repite `source "$HOME/esp/esp-idf/export.sh"`. No escribas `idf.py` hasta que `export.sh` termine correctamente.

### Compilar, cargar y abrir el monitor

En una primera compilación del proyecto, selecciona el objetivo ESP32-S3 y reconfigura CMake:

```bash
cd firmware/esp32
idf.py set-target esp32s3
idf.py reconfigure
```

Después, para recompilar desde una terminal nueva, activa ESP-IDF como se indica arriba y ejecuta:

```bash
cd ~/Documents/GitHub/cuadro-sonoro/firmware/esp32
idf.py build
```

Para encontrar el puerto en macOS, conecta la placa por USB TO UART y ejecuta:

```bash
ls /dev/cu.usb* /dev/cu.wchusbserial* 2>/dev/null
```

Usa el puerto que corresponda a la placa en lugar de `PORT` y carga el programa abriendo el monitor:

```bash
idf.py -p PORT flash monitor
```

Para cerrar el monitor, pulsa `Ctrl+C`. Si la transferencia no sincroniza, consulta [Si no conecta o no entra al bootloader](#5-si-no-conecta-o-no-entra-al-bootloader). No publiques el nombre del puerto: puede incluir un identificador de serie.

### Borrado completo para repetir la instalación desde cero

Para borrar toda la flash del ESP32-S3 —incluidas las credenciales Wi-Fi, la clave de la red temporal, NVS, la tabla de particiones y el firmware— y volver a cargar el diagnóstico en el mismo ciclo:

```bash
cd firmware/esp32
idf.py -p PORT erase-flash flash
```

Sustituye `PORT` por el puerto USB de la placa. El borrado no elimina el `sdkconfig` local del Mac: siguen disponibles para compilar la URL RTDB, el bucket y el identificador de prueba. Tras el reinicio, comprueba que la placa muestra el portal Wi-Fi y vuelve a configurarla desde el móvil. Este procedimiento no cambia Firebase ni sus datos. Para olvidar únicamente la Wi-Fi, usa el gesto de restablecimiento descrito en la definición del producto cuando esté implementado; en esta versión de diagnóstico, el borrado de flash es el método reproducible para limpiar también la clave persistida del punto de acceso temporal.

El firmware de prueba `0.4.47-wifi-rtdb-home-routing` inicia el asistente si no hay Wi-Fi guardada. La pantalla usa dos columnas para QR, nombre y clave, con el bloque de credenciales centrado verticalmente respecto al QR; debajo presenta en una fila independiente una sola frase con las instrucciones. Al obtener conexión IP y guardar las credenciales, cierra el portal y consulta RTDB: con selecciones publicadas prepara sus medios y muestra la home en reposo; con los tres huecos vacíos muestra el QR musical persistente. Si RTDB falla, mantiene la carga y reintenta, sin mostrar erróneamente el QR de cuadro nuevo. La placa guarda la contraseña doméstica en NVS únicamente después de obtener conexión IP; no la registra ni la envía a Firebase. Tras reiniciar, vuelve a conectarse a la red guardada; Carlos ya confirmó este comportamiento en la placa.

Con los botones integrados, mantener BOOT (hueco 1) y PWR (hueco 2) juntos durante 5 segundos borra la configuración Wi-Fi local y reinicia al portal. Soltar cualquiera antes cancela el gesto y suprime las acciones individuales de ambos botones. El borrado se limita al espacio NVS `sonoro`, que contiene SSID/contraseña domésticos y la clave temporal del AP; no borra el identificador de compilación ni cambia Firebase. Esta combinación es provisional para la placa sin controles externos; el producto mantiene el gesto definido de botones 2+3.

Al conectarse a Internet, el firmware consulta RTDB por HTTPS y precarga las portadas JPEG publicadas desde Storage. Mantiene la imagen decorativa de entrada hasta una pulsación; entonces muestra solo la portada o el logotipo del hueco; los textos superpuestos se conservan en el código, desactivados. Solo acepta rutas bajo el SHA-256 del identificador configurado; limita cada JPEG a 512 KiB y la imagen a 512 × 512 px. El decodificador `espressif/esp_jpeg` queda fijado en el manifiesto. La consulta y descarga son de solo lectura.

La URL RTDB y el bucket de Storage se guardan en el `sdkconfig` ignorado. En una instalación nueva se configuran con `idf.py menuconfig`, menú **Cuadro Sonoro**, campos **URL pública de Firebase RTDB** y **Bucket público de Firebase Storage**; el **Identificador de cuadro para la prueba** queda en `charlie` por defecto. Ninguno de esos valores es una credencial de servicio. Al arrancar, el firmware lee una instantánea RTDB y prepara en PSRAM las portadas y hasta 64 KiB iniciales de cada canción; habilita los botones al terminar los intentos de preparación. Metadatos, claves y URL de emisora se conservan en RAM. Al cambiar de hueco no consulta RTDB ni vuelve a descargar una portada: presenta el recurso local y, para canciones, inicia el MP3 desde el prefijo local y continúa por HTTP Range. Si falla la precarga de un MP3, el monitor lo indica y ese hueco usa streaming desde el inicio. No se descarga la canción completa ni se auto-reproduce. La salida es el altavoz de la placa y el volumen inicial es 70 %. No se escribe en Firebase. RTDB se vuelve a consultar periódicamente para recoger cambios publicados; esa consulta se serializa con el resto de operaciones HTTPS. Para `kind=station`, reproduce la URL de emisora directamente y no exige `audio_key`; admite streams HTTPS MP3 o AAC/AAC+ anunciados en `codec` (si falta, prueba MP3), elimina metadatos ICY y mantiene la reproducción hasta parar/cambiar de hueco o que el servidor cierre. URLs HTTP, hosts no públicos y códecs no admitidos se rechazan. Las portadas se conservan en una caché independiente por hueco en PSRAM. BOOT selecciona el hueco 1 y PWR el hueco 2 con pulsación corta; mantener BOOT 2 s muestra el QR musical 20 s. `idf.py build` pasó para v0.4.32 con ESP-IDF 5.5.5; v0.4.33 oculta las capas de texto de reproducción y compiló con ESP-IDF 5.5.5; la prueba física queda pendiente; la radio y el MP3 se probaron físicamente con v0.4.26, pero la recuperación automática añadida en v0.4.27 requiere validación en placa. Carlos confirmó los colores correctos de portada con v0.4.1.

En v0.4.39, al consultar RTDB el firmware lee `home_image.image_key` o extrae la clave de `home_image.image_url` si solo está publicada la URL. Valida bucket y ámbito antes de descargar el JPEG. Usa `esp_jpeg` para JPEG baseline y `stb_image` como alternativa para JPEG progresivo, convirtiendo a RGB565 en PSRAM. Si no existe imagen, restaura la compilada; si se cambia mientras suena una selección, la usa al regresar a reposo. El backend produce baseline para nuevas cargas. La regla RTDB de lectura para `home_image` debe estar publicada y el identificador de `menuconfig` debe coincidir con el enlace web. `idf.py build` pasó con ESP-IDF 5.5.5; pendiente prueba física.

Durante el QR musical temporal, una pulsación corta de BOOT selecciona el hueco 1 y PWR selecciona el hueco 2. Si el hueco contiene una selección, su pantalla reemplaza al QR; sin pulsación, el temporizador cierra el QR tras 20 segundos. Si el hueco está vacío se conserva la regla de mostrar el QR. BOOT mantenido cuando el QR ya está visible se toma como selección del hueco 1 al soltar, sin volver a iniciar el gesto de QR.

## Simulador SDL2

Requisitos: CMake 3.20+, Xcode Command Line Tools (macOS), compilador C/C++17 y conexión a Internet la primera vez. CMake descarga SDL2 2.32.10 y LVGL 9.5.0 desde tags fijados; no hace falta instalar SDL2 por separado. En macOS con Homebrew:

```bash
brew install cmake
cmake -S firmware/simulator -B firmware/simulator/build-lvgl95
cmake --build firmware/simulator/build-lvgl95 --target cuadro-sonoro --parallel
firmware/simulator/build-lvgl95/cuadro-sonoro
```

Usa un directorio de compilación nuevo si tienes una caché anterior configurada con otra versión de LVGL o SDL2.

Se abre una ventana 480 × 480. Las teclas `1`–`3` simulan pulsaciones; el modo local mantiene la canción de demostración en el primer hueco. No se conecta a Firebase en ese modo.

Para la lectura Firebase (usa RTDB/Storage reales configurados localmente y no escribe):

```bash
python3 firmware/simulator/scripts/launch_firebase.py
```

El programa solicita el identificador sin mostrarlo. Necesita la configuración pública local `firebase/device-config.json` y conectividad a Firebase. Para detener, cierra la ventana o pulsa Ctrl+C. Logs y errores salen por la terminal. La lectura remota de medios y el SSE son servicios reales, no mocks; se deben usar solo con un identificador elegido por el propietario. No hay variables de secretos para el modo local.

Para revisar la disposición de la pantalla de alta Wi-Fi sin placa ni servicios externos, genera una captura con credenciales ficticias:

```bash
firmware/simulator/build-run/cuadro-sonoro --capture-wifi /tmp/sonoro-wifi.bmp
```

La captura de simulador verifica composición, no legibilidad del QR ni renderizado físico en la Waveshare.

## ESP-IDF en macOS

### 1. Preparar e instalar ESP-IDF 5.5.5

Instala Xcode Command Line Tools y Git. Comprueba `xcode-select -p`, `git --version` y `python3 --version`. ESP-IDF **v5.5.5** admite el objetivo `esp32s3`; no uses herramientas de Arduino para este proyecto.

Instala CMake y Ninja. En el Mac Intel de validación, Homebrew no tenía botellas para esta arquitectura y falló al compilar ambos; se instalaron binarios precompilados con pip:

```bash
python3 -m pip install --user 'cmake==3.30.5' 'ninja==1.11.1.1'
export PATH="$(python3 -m site --user-base)/bin:$PATH"
```

Clona la etiqueta oficial fijada y solo el historial necesario para esta versión. `--depth 1` y `--shallow-submodules` reducen los datos descargados; no se necesita el historial Git completo para compilar:

```bash
mkdir -p ~/esp
git clone --depth 1 --branch v5.5.5 --recursive --shallow-submodules https://github.com/espressif/esp-idf.git ~/esp/esp-idf
cd ~/esp/esp-idf
./install.sh esp32s3
source ./export.sh
```

La instalación coloca el framework en `~/esp/esp-idf`, herramientas como compiladores y OpenOCD en `~/.espressif/tools`, y el entorno Python de IDF en `~/.espressif/python_env/`. Aunque el firmware de diagnóstico es pequeño, esos componentes de desarrollo ocupan varios GB. No se copian al repositorio.

Comprueba las versiones:

```bash
idf.py --version
xtensa-esp-elf-gcc --version
cmake --version
ninja --version
```

En Bash se puede añadir a `~/.bash_profile` el PATH de CMake/Ninja y este alias para activar ESP-IDF cuando se necesite:

```bash
export PATH="$(python3 -m site --user-base)/bin:$PATH"
alias get_idf_5_5_5='source "$HOME/esp/esp-idf/export.sh"'
```

Abre una terminal nueva y ejecuta `get_idf_5_5_5`. No actives ESP-IDF en todas las terminales automáticamente. Si ESP-IDF indica que no encuentra su entorno Python, consulta el paso [Terminal nueva: activar ESP-IDF](#terminal-nueva-activar-esp-idf) y completa la instalación una vez, fuera de `.venv`.

### 2. Configurar VS Code

1. En Extensions, instala **ESP-IDF** de Espressif Systems (identificador `espressif.esp-idf-extension`). La instalación usada en macOS Intel fue la extensión 2.3.0.
2. Abre `Preferences: Open User Settings (JSON)` y configura la instalación manual ya existente. La extensión admite `${env:HOME}` en estas rutas:

   ```json
   "idf.customExtraVars": {
     "IDF_PATH": "${env:HOME}/esp/esp-idf",
     "IDF_TOOLS_PATH": "${env:HOME}/.espressif",
     "IDF_PYTHON_ENV_PATH": "${env:HOME}/.espressif/python_env/idf5.5_py3.9_env"
   }
   ```

3. Abre `firmware/esp32/` en VS Code para que la extensión detecte el `CMakeLists.txt` del proyecto. Ejecuta `ESP-IDF: Doctor Command` desde la paleta para revisar la configuración. Para compilar también desde terminal, activa `get_idf_5_5_5` como en el paso anterior.

### 3. Compilar

Desde una terminal con ESP-IDF activado:

```bash
cd firmware/esp32
idf.py set-target esp32s3
idf.py reconfigure
idf.py build
```

La primera compilación descarga el BSP y LVGL desde el Component Registry y crea `dependencies.lock`, que fija las versiones y hashes de las dependencias transitivas; ese archivo sí se versiona. El BSP oficial se distribuye bajo Apache-2.0; no se ha copiado su código fuente al repositorio. `sdkconfig.defaults` selecciona flash QIO de 16 MB, PSRAM octal de 8 MB a 80 MHz, consola USB CDC, LVGL/FreeRTOS y partición de aplicación única. `build/`, `managed_components/`, `sdkconfig` y la configuración local de `.vscode/` no se versionan. El ELF y los binarios aparecen en `firmware/esp32/build/`.

### 4. Encontrar el puerto USB y transferir

Conecta el USB-C de datos de la placa (un cable solo de carga no funciona). Antes y después de conectarla, compara:

```bash
ls /dev/cu.usb* /dev/cu.wchusbserial* 2>/dev/null
```

En macOS los nombres comunes para esta placa son `/dev/cu.usbmodem*` o `/dev/cu.wchusbserial*`; la ruta concreta varía según el cable, el puente USB y la enumeración. También puede consultarse en **ESP-IDF: Select Port to Use** de VS Code. No publiques el identificador de serie.

Con el puerto identificado (sustituye `PORT`):

```bash
idf.py -p PORT flash
idf.py -p PORT monitor
```

O abre de una vez el monitor después de transferir:

```bash
idf.py -p PORT flash monitor
```

El monitor usa la velocidad configurada por ESP-IDF (115200 baudios por defecto). Ciérralo con `Ctrl+C`. El firmware informa el arranque, memoria y hueco seleccionado, pero no registra SSID, contraseña, identificador ni respuestas completas de Firebase.

### 5. Si no conecta o no entra al bootloader

- Comprueba que el cable USB transmita datos, prueba otro cable/puerto y cierra el monitor serie antes de volver a flashear: dos procesos no pueden abrir el mismo puerto.
- Si el puerto no aparece, desconecta/conecta la placa, revisa `System Information > USB` y prueba el conector USB de datos de la placa. No instales un driver CH340/CP210x salvo que la revisión conectada use ese puente; el USB nativo CDC no lo necesita.
- Si `idf.py flash` no sincroniza, mantén pulsado **BOOT**, pulsa y suelta **RESET**, y suelta **BOOT**; vuelve a ejecutar el flash. Si esa revisión no expone RESET separado, mantén BOOT mientras conectas USB y suéltalo al iniciar la transferencia. Waveshare indica mantener BOOT mientras se reinicia o se conecta la placa para entrar en download mode; consulta [Firmware Flashing and Erasing](https://docs.waveshare.com/ESP32-S3-Touch-LCD-4B/Firmware-Flashing). `erase-flash` borra deliberadamente toda la memoria; úsalo para un reinicio completo de fábrica, no como solución rutinaria a un problema de transferencia.
- Si la transferencia se corta, conecta directamente al Mac sin hub, vuelve a seleccionar el puerto y repite `idf.py -p PORT flash`. No borres toda la flash como primer recurso.
- Si el monitor muestra caracteres corruptos, selecciona 115200 baudios. Usa `Ctrl+]` para cerrarlo.
- Si la compilación SDL dice que no encuentra headers C++ como `algorithm` o `string`, verifica Xcode Command Line Tools con `xcode-select -p`. En el host de validación fue necesario pasar el SDK explícitamente: `SDK=$(xcrun --sdk macosx --show-sdk-path); cmake -S firmware/simulator -B firmware/simulator/build-lvgl95 -DCMAKE_OSX_SYSROOT="$SDK" -DCMAKE_CXX_FLAGS="-stdlib=libc++ -isystem $SDK/usr/include/c++/v1"`.
- La compilación no prueba pantalla, alimentación, USB ni arranque físico. No alimentar todavía accesorios externos; en esta fase solo se conecta la placa por USB.

## Primera configuración y conexión de prueba

1. Confirma el modelo de la placa y, si aparece, anota la revisión serigrafiada. Compárala con la documentación y el pinout de [HARDWARE.md](../docs/HARDWARE.md). No conectes todavía AW9523B, botones, encoder ni fuente externa. Para esta prueba se usa el altavoz integrado/conectado de fábrica; no añadas otro altavoz al conector.
2. Con USB de datos, identifica el puerto, transfiere `firmware/esp32/build/cuadro_sonoro_diagnostic.bin` mediante `idf.py -p PORT flash` y abre `idf.py -p PORT monitor`.
3. Confirma por el monitor que arranca `0.4.33-image-only-playback`, muestra resolución 480 × 480 y no registra error BSP. Confirma que QR e instrucción quedan juntos y centrados verticalmente, con el QR completo dentro de la pantalla.
4. Escanea el QR Wi-Fi de la pantalla con iPhone o Android. Confirma en el móvil que quieres conectarte a la red `Sonoro-Config-XXXX`. No cambies manualmente a otra red antes de enviar la configuración.
5. Si no aparece el portal automáticamente, abre `http://192.168.4.1`. Selecciona una Wi-Fi doméstica de **2,4 GHz** (el ESP32-S3 no admite 5 GHz), escribe su contraseña y pulsa **Conectar cuadro**. La contraseña se transmite por la red local WPA2 temporal y se almacena en NVS después de conectar; no se incluye en logs.
6. En el monitor espera `RTDB cambió; preparando datos, portadas y prefijos de audio` y después `Preparación local terminada; huecos habilitados`. La pantalla conserva la imagen decorativa mientras carga. El firmware lee únicamente `slots` de `charlie`, guarda metadatos, URL e icono de emisora, descarga las portadas y precarga hasta 64 KiB de cada MP3 antes de aceptar pulsaciones. Cada hueco con prefijo debe registrar `Prefijo MP3 del hueco ... preparado`; el resumen indica cuántos quedaron solo en streaming. Pulsa BOOT para el hueco 1 y PWR para el hueco 2: la portada de canción o logo de emisora debe aparecer desde memoria; en una canción debe hacerlo antes de que empiece el sonido, y el resto del MP3 continúa por HTTPS Range. Mientras espera al primer audio se muestra `Preparando audio...`; el indicador debe desaparecer al comenzar el sonido y, si falla la carga, debe aparecer un mensaje de error. Mantener BOOT 2 s debe mostrar el QR musical; mientras esté visible, una pulsación corta de BOOT o PWR debe cambiar a la pantalla de su hueco si tiene contenido, y sin pulsaciones el QR debe cerrarse a los 20 s; el monitor debe registrar `Enviando GET /health a Render` y después la respuesta o el error. Este ping no lleva el ID del cuadro ni credenciales y espera a que termine un audio activo para no competir con el streaming. Repetir una selección detiene y vuelve a la imagen decorativa; cambiar de hueco debe presentar enseguida la portada ya cargada y cancelar la canción anterior. Mantener BOOT 2 s muestra el QR 20 s; los logos de radio (PNG/JPEG) se descargan en la preparación inicial y se muestran al activar ese hueco; SVG, ICO, WebP y URLs no válidas quedan sin logo. Si la descarga inicial del favicon falla, el firmware vuelve a intentarla al seleccionar el hueco y registra en el monitor el motivo sin imprimir la URL. La tarea de botones dispone de 12 KiB de pila para la ruta de DNS/HTTPS/decodificación. Al repetir selección/parada del mismo hueco, cada reproducción usa un contador de solicitud para que una sesión anterior no pueda quedarse activa ni dejar el indicador sin callback. No hay auto-reproducción ni escrituras. Para una emisora, el monitor registra `Radio en directo` y `Primer bloque PCM enviado al códec`; verificar el sonido y la cancelación en la placa.
7. En la siguiente carga, la placa intenta reconectar la red guardada y vuelve a consultar Firebase; no crea de nuevo el portal mientras conserve las credenciales.
8. Apaga y desconecta antes de empezar las verificaciones eléctricas y conectar periféricos de [HARDWARE.md](../docs/HARDWARE.md).

## Límites de esta fase

La versión 0.4.33 es una prueba acotada del portal Wi-Fi, lectura RTDB y medios JPEG/MP3 de Storage, selección/reproducción provisional con BOOT/PWR, QR de BOOT (mantener 2 s, mostrar 20 s), doble framebuffer antidesgarro, refresco directo y pantallas preparadas fuera de vista. El portal guarda credenciales Wi-Fi en NVS; no hay pantalla táctil implementada. Firebase usa HTTPS y lecturas públicas por URL conocida; no se escriben datos. Al inicio se preparan en RAM metadatos de los tres huecos, portadas, logos PNG/JPEG de emisoras y prefijos MP3 de hasta 64 KiB antes de habilitar botones. Cada selección utiliza la portada y prefijo guardados; primero descodifica el prefijo y abre I2S y después inicia la cola restante por HTTPS Range para reducir la competencia de memoria entre TLS y DMA. El monitor anuncia el inicio de cada etapa (vista, red, reproductor, HTTPS y PCM) para localizar atascos. Radio y MP3 se leen ahora por bloques explícitos con `esp_http_client_read`; al cambiar de slot la tarea comprueba la generación entre bloques y cierra su propia conexión HTTP, en vez de confiar en el valor de retorno del callback de `esp_http_client_perform` para cancelar. Si la red compartida sigue ocupada tras 10 s, o no llega el primer PCM en 30 s, muestra error, cancela el downloader y permite reintentar en vez de dejar el loader permanente. También registra por separado cuándo el códec queda listo y cuándo se envía el primer bloque PCM. Si falla la apertura HTTPS, hace un reintento tras limpiar el cliente y esperar 350 ms; el log informa heap interno disponible. No reintenta errores posteriores de HTTP/audio ni una cancelación solicitada. Si una precarga no se puede obtener, ese hueco se habilita en modo streaming completo y queda indicado en logs. Para emisoras se lee el `favicon` HTTPS guardado aparte de `image_key` y se intenta descargar/mostrar su imagen en PNG o JPEG (máximo 256 KiB y 512 × 512); se capturan las cabeceras de respuesta para validar y seguir hasta tres redirecciones HTTPS a destinos públicos. Si falta o el formato no es compatible (por ejemplo SVG, ICO o WebP), se informa que el logo no está disponible. Las emisoras reproducen su URL HTTPS directamente en streaming; admite MP3 y AAC/AAC+ por separado del reproductor MP3 de Storage. RTDB se refresca periódicamente y las peticiones HTTPS se serializan. No hay descarga completa ni auto-reproducción. Al iniciar una canción o emisora, la vista conserva únicamente la portada o el logotipo. El estado de carga y los errores se registran internamente y en el monitor; sus capas visuales están desactivadas. Al mostrar el QR musical se intenta despertar Render con un `GET /health` asíncrono, sin ID ni credenciales y serializado con el audio; no garantiza que el servicio esté listo al escanear. BOOT/PWR son controles provisionales. AW9523B, encoder, reinicio Wi-Fi con botones externos y OTA siguen sin implementar. Compilar no verifica velocidad, salida audible, Range, estabilidad ni funcionamiento físico; hay que comprobarlo en la Waveshare. El modo Firebase de escritorio sigue separado.
