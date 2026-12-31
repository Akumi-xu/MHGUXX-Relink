<p align="center">
  <img src="docs/images/app-icon.svg" alt="MHGUXX-Relink app icon" width="128">
  &nbsp;
  <img src="docs/images/logo.webp" alt="MHGUXX-Relink" width="560">
</p>

<p align="center"><a href="README.md">简体中文</a> · <a href="README.en.md">English</a> · <a href="README.ja.md">日本語</a> · <a href="README.ko.md">한국어</a> · <b>Español</b> · <a href="README.fr.md">Français</a> · <a href="README.de.md">Deutsch</a> · <a href="README.ru.md">Русский</a></p>

<p align="center">
  <a href="#instalación"><img src="https://img.shields.io/badge/builds-netdisk%20only-c58a2e?style=flat-square&labelColor=1d1e22" alt="Las builds compiladas se distribuyen por netdisk, no en este repositorio"></a>
  <a href="#requisitos"><img src="https://img.shields.io/badge/plataformas-Windows%20%C2%B7%20Linux%20%C2%B7%20Android%20%C2%B7%20HarmonyOS-c58a2e?style=flat-square&labelColor=1d1e22" alt="Plataformas: Windows, Linux, Android y HarmonyOS"></a>
  <a href="LICENSE"><img src="https://img.shields.io/github/license/MHRelink/MHGUXX-Relink?style=flat-square&label=licencia&labelColor=1d1e22&color=c58a2e" alt="Licencia: MulanPSL-2.0"></a>
  <a href="https://github.com/MHRelink/MHGUXX-Relink/stargazers"><img src="https://img.shields.io/github/stars/MHRelink/MHGUXX-Relink?style=flat-square&label=estrellas&labelColor=1d1e22&color=c58a2e" alt="Estrellas en GitHub"></a>
</p>

<p align="center">
  <a href="https://discord.gg/mdNPWfKBXf"><img src="https://img.shields.io/badge/Discord-MHGU%20Mod%20Community-5865f2?style=flat-square&logo=discord&logoColor=white&labelColor=1d1e22" alt="Únete al Discord de MHGU Mod Community"></a>
  <a href="https://github.com/Oddity-git/MHGURecomp-mods"><img src="https://img.shields.io/badge/mods-lista%20de%20mods%20probados-2ea44f?style=flat-square&logo=github&labelColor=1d1e22" alt="Mods probados con MHGUXX-Relink"></a>
</p>

<p align="center">
  <a href="#instalación"><b>Descargar</b></a> ·
  <a href="#instalación">Instalar</a> ·
  <a href="#android">Android</a> ·
  <a href="#harmonyos">HarmonyOS</a> ·
  <a href="#controles">Controles</a> ·
  <a href="#ajustes">Ajustes</a> ·
  <a href="#mods">Mods</a> ·
  <a href="#compilar-desde-el-código-fuente">Compilar</a> ·
  <a href="FAQ.es.md">Preguntas frecuentes</a>
</p>

# MHGUXX-Relink

Un runtime nativo de recompilación para **Monster Hunter** en Nintendo Switch. Ahora mismo ejecuta **Monster Hunter
Generations Ultimate** (Switch, versión 1.4.0); el nombre lleva **XX** porque el runtime se está ampliando para
ejecutar también **Monster Hunter XX** (Switch). El soporte de MHXX está previsto, todavía no disponible.

El código ARM de 32 bits del juego se recompila estáticamente a C y se ejecuta sobre un runtime propio. Los servicios
del sistema de Switch y la API gráfica NVN están reimplementados en Windows, Linux, Android y teléfonos HarmonyOS,
con Vulkan para el renderizado. **HarmonyOS PC (2in1 / x86_64) es compatible**: compila con `PLATFORM=ohos-x86_64` (`ohos/ohos-x86_64.mk`), con teclado/ratón y modo ventana 2in1; consulta [HarmonyOS](#harmonyos).

> **No se incluyen archivos del juego.** Necesitas tu propia copia del juego, volcada desde tu propia Switch. Este
> proyecto no explica cómo volcarlo y no proporciona archivos del juego, claves ni enlaces a ellos.

**Estado: totalmente jugable**, en solitario y en multijugador. Puede que aún haya errores: si encuentras uno,
[abre un issue](https://github.com/MHRelink/MHGUXX-Relink/issues/new/choose) con tu `log.txt`.

> Esta es una traducción del [README en inglés](README.en.md). Si algo no coincide, el inglés es el que vale.

## Qué añade respecto a la versión de Switch

| Área | Qué obtienes |
| --- | --- |
| **Gráficos** | Resolución, resolución de render (supermuestreo), MSAA, FXAA, escalado FSR 3.1, salida HDR, VSync, mayor distancia de dibujado |
| **Pantallas** | Cualquier relación de aspecto panorámica (16:10, 16:9 o más ancha), con opciones para ajustar el HUD en ultrapanorámico |
| **Tasa de fotogramas** | Cualquier tasa entre 30 y 240 fps, con correcciones para los fallos que GU suele tener en los emuladores a fps altos |
| **Controles** | Casi cualquier mando funciona (a través de SDL), y también hay soporte nativo para teclado y ratón. |
| **Controles táctiles (Android / teléfonos HarmonyOS)** | Sticks en pantalla (el stick derecho y la cruceta empiezan ocultos y se muestran con botones de activación), arrastre de cámara, botones frontales y de hombro, seis botones combinados opcionales y atajos, con 32 juegos de iconos (113 iconos cada uno), iconos que siguen tu arma, estado completo de arma desenvainada/guardada, estilo de caza y Prowler (Felyne), toques en las Artes de caza, deslizar/tocar la barra de objetos, fijado de monstruo (tocar/mantener el icono del objetivo, R3, botón de candado) y un editor de diseño localizado. Detalles: [docs/TOUCH-CONTROLS.md](docs/TOUCH-CONTROLS.md) |
| **Guardado en la nube (Windows / Linux / Android / teléfonos HarmonyOS)** | **MHGU CLOUD**: copia de seguridad, subida, descarga y restauración de la partida mediante WebDAV de JianguoYun (Nutstore), archivos ZIP locales y conversión entre partidas de MHGU y de MHXX de 3DS en ambos sentidos. En Android y teléfonos HarmonyOS, al terminar de guardar la partida se ofrece subir enseguida una copia nueva a la nube, y las partidas descargadas se preparan y aplican de forma segura en el siguiente inicio (mejoras del guardado en la nube y aviso automático de subida adaptados de XTH). Detalles: [cloud/README.md](cloud/README.md) |
| **Multijugador** | Juego en línea a través de la función "Local Wireless". Viene con un servidor en línea ya configurado, pero también puedes alojar el tuyo o conectarte directamente con amigos abriendo el puerto 39500 |
| **Servidores hub federados** | El servidor de salas incluye la implementación original en Go y tres implementaciones federadas **MHGF v3** (Go, Python y Rust) para enlazar salas entre servidores con TLS, anuncios firmados y conexiones directas o por relé: [server/README.md](server/README.md), [docs/FEDERATION.md](docs/FEDERATION.md) |
| **Opciones multijugador** | Monstruos pequeños sincronizados entre jugadores, vida de los monstruos ajustable según el número de jugadores, misiones de la Aldea jugables en las Salas multijugador, misiones Urgentes y de Desviante que cuentan para todos. **Unirse a una misión en curso** (adaptado de XTH): los jugadores que ya están juntos en una sala pueden unirse a una misión ya en curso desde la página de ajustes de Red (ver [docs/MIDJOIN.md](docs/MIDJOIN.md)) |
| **Comodidades** | Avanzar rápido las escenas que no se pueden saltar con A, un menú de ajustes de PC dentro del juego (F1 o `Plus`+`Minus`), Discord Rich Presence |
| **Unirse tarde (Late join)** | Experimental: a las misiones de una sala se puede unir uno después de que su anfitrión haya partido, si todos los cazadores de la misión tienen la opción activada (los jugadores de emulador en una sala de juego cruzado necesitan el [plugin Late Join](https://github.com/Huss3A/MHGU-LateJoin)). El tablón de misiones indica cuáles se pueden unir. |
| **Compensación de latencia** | Correcciones de red y un netcode mejorado, parecido al de los Monster Hunter más recientes |
| **Controladores personalizados (Android)** | La pestaña Android de los ajustes ejecuta el juego con un controlador Vulkan que tú aportes (una compilación de Mesa Turnip, por ejemplo): carpeta `drivers/`, importación de `.zip` y controlador del sistema si no eliges ninguno. Detalles: [docs/CUSTOM-DRIVERS.md](docs/CUSTOM-DRIVERS.md) |
| **Mods** | Casi todos los mods que funcionan en emuladores también funcionan aquí. ¡Y admite plugins de Forge de forma nativa ([Mods](#mods))! |
| **Códigos de trucos** | Casi todos los códigos de trucos de emulador también funcionan aquí. Ver ([Trucos](#trucos)). |

**Para usar AMD FSR 4, usa este módulo: https://github.com/Huss3A/mhguxx-relink-fsr4-module**

## Requisitos

- SO: Windows 7 o superior de 64 bits, o Linux de 64 bits con glibc 2.39 o más reciente. Se sabe que estas distribuciones de Linux funcionan (se necesita Vulkan):
    - Ubuntu 24.04
    - Linux Mint 22
    - Debian 13
    - SteamOS 3.7
    - Arch
    - Fedora 40
- CPU: cualquier CPU de 2009 o posterior (necesita SSE4.2: Intel Core i3/i5/i7 de 1.ª generación o posterior, AMD FX o Ryzen o posterior)
- GPU: cualquier GPU de 2016 o posterior (necesita Vulkan 1.2), con al menos 1 GB de VRAM
- RAM: 4 GB
- Android (experimental): un dispositivo ARM de 64 bits con Android 10 o más reciente y Vulkan 1.1, con un mando o los controles táctiles en pantalla. Consulta [Android](#android) y [docs/TOUCH-CONTROLS.md](docs/TOUCH-CONTROLS.md).
- Teléfono HarmonyOS: un teléfono HarmonyOS NEXT ARM de 64 bits con soporte de Vulkan 1.1, con un mando o los controles táctiles en pantalla. El port OHOS está en `ohos/`; consulta [HarmonyOS](#harmonyos). **HarmonyOS PC (2in1 / x86_64) es compatible**: compila con `PLATFORM=ohos-x86_64` (`ohos/ohos-x86_64.mk`), con teclado/ratón y modo ventana 2in1; consulta [HarmonyOS](#harmonyos).
- Los archivos del juego de Monster Hunter Generations Ultimate, versión 1.4.0. Puedes extraerlos de tu Switch o de Ryujinx con los parches ya aplicados.
    - (Title ID `0100770008DD8000`; el build ID del ejecutable `main` empieza por `FB08F1D20FD1204F`)

**Para macOS, echa un vistazo al fork de mhvuze: https://github.com/mhvuze/MHGURecomp/releases**

## Instalación

**Este repositorio solo contiene código fuente.** No se publican programas compilados, instaladores, APK, HAP ni otros artefactos de compilación en este repositorio ni en GitHub Releases. Las builds compiladas (Windows, Linux, Android y teléfonos HarmonyOS) se distribuyen a través de nuestro **netdisk**; los reenvíos/transferencias del netdisk ayudan a mantener los costes de desarrollo. Consulta el anuncio de la comunidad o pide la dirección de descarga a los mantenedores. También puedes [compilar desde el código fuente](#compilar-desde-el-código-fuente).

Necesitas las carpetas `exefs` y `romfs` de Monster Hunter Generations Ultimate 1.4.0. Si vienes de Ryujinx, haz clic derecho en el juego (con la actualización 1.4.0 aplicada) y extrae los archivos del juego con los parches ya aplicados. Yuzu tiene una función parecida, o puedes usar otras herramientas para extraer los archivos del juego.

Puede que puedas extraerlos con otra herramienta; solo asegúrate de extraer tanto los archivos del juego base como la actualización 1.4.0. Los archivos `exefs` y `romfs` de la actualización se copian encima de los del juego base.

1. Extrae el zip de la versión donde quieras, por ejemplo en `C:\Games\MHGUXX-Relink\`.
2. Pon las carpetas `exefs` y `romfs` del juego en la subcarpeta `data`. Debería quedar así:

   ```
   MHGUXX-Relink\
     mhguxx-relink.exe
     mhgugame.dll
     (otros archivos .dll)
     data\
       exefs\
         main
         main.npdm
         rtld
         sdk
         subsdk0
       romfs\
         nativeNX\
         (el resto del romfs del juego)
   ```

   `exefs` tiene que venir de la actualización 1.4.0, y `romfs` tiene que ser el romfs del juego base con los archivos
   de la actualización combinados encima. Deberías tener unos 35 500 archivos, 12,3 GB.
3. Inicia `mhguxx-relink.exe`.

### Mantenerlo actualizado

Las builds nuevas se publican en nuestro netdisk. Para actualizar, descarga el paquete nuevo y descomprímelo sobre los archivos antiguos (Windows/Linux) o instala el APK nuevo encima de la app antigua (Android/teléfono HarmonyOS); las partidas, mods, archivos del juego y ajustes se conservan. El actualizador automático de GitHub (`mhguxx-relink-updater`) no se usa para esta distribución: no se publican recursos compilados en el repositorio ni en GitHub Releases.

### Dónde está cada cosa

| Qué | Dónde |
| --- | --- |
| Ajustes | `mhguxx-relink.ini` (puedes borrarlo sin problema si quieres restablecer los ajustes) |
| Partida guardada | `%APPDATA%\MHGUXX-Relink\save\` (Linux: `~/.local/share/MHGUXX-Relink/save/`), o la carpeta elegida como Carpeta de la partida en el menú de ajustes (pestaña Opciones del menú, `SaveLocation` en `mhguxx-relink.ini`) |
| Registro | `log.txt`; adjúntalo cuando abras un issue |
| Capturas de pantalla | `shots\` (pulsa F12) |
| Mods | `mods\`, una carpeta por mod (ver más abajo) |
| Módulos del motor | `engine_modules\` (ver más abajo) |
| Trucos | `cheats\`, archivos `.txt` con códigos de trucos (ver más abajo) |
| Caché de shaders | `cache\` |

Para importar tus partidas de la Switch, pon los archivos `system` y `system_backup` en `%APPDATA%\MHGUXX-Relink\save\save_0\` (Linux: `~/.local/share/MHGUXX-Relink/save/save_0/`).

### Android

**¡La versión de Android es experimental!** Necesitas:

- Un teléfono, tablet o dispositivo Android TV con un procesador ARM de 64 bits, Android 10 o más reciente, y un
  driver de GPU con Vulkan 1.1 (FSR necesita Vulkan 1.2). Cuenta con un dispositivo reciente de gama media o alta
  (Snapdragon 865 o mejor) con 6 GB de RAM o más; una NVIDIA Shield TV Pro 2019 (3 GB) también lo mueve, a 41-45 fps en
  una cacería.
- Un mando (Bluetooth o USB), o los controles táctiles en pantalla (activados por defecto en Android; 32 juegos de iconos, editor de diseño y menú de ajustes táctil en [docs/TOUCH-CONTROLS.md](docs/TOUCH-CONTROLS.md)).
- Unos 13 GB libres para los archivos del juego (26 GB mientras la app los copia desde otra carpeta).

1. Descarga `Android-MHGUXX-Relink.<versión>.apk` de nuestro netdisk y ábrelo en el dispositivo. La primera vez,
   Android te pide que permitas instalar apps desde tu navegador o tu gestor de archivos.
2. Pon las carpetas `exefs` y `romfs` del juego en cualquier lugar del dispositivo (por ejemplo en `Download`, o en una
   tarjeta SD), las dos en la misma carpeta. Inicia **MHGUXX-Relink**: dirá que no encontró los archivos del juego y te
   ofrecerá **Import game files** (importar archivos del juego). Elige la carpeta que contiene `exefs` y `romfs`, y la
   app los copia a su propia carpeta (unos minutos). Después puedes borrar tu copia.

   ¿No hay espacio suficiente, o los archivos están en una unidad USB o tarjeta SD? Elige **Use where they are**
   (usarlos donde están): no se copia nada y el juego los lee desde esa carpeta, así que la unidad tiene que seguir
   conectada mientras juegas. Android te pide que permitas el "Acceso a todos los archivos" para la app. Con una unidad
   USB grande, el primer inicio puede tardar un par de minutos.
3. O cópialos desde un PC: inicia la app una vez (crea su carpeta), conecta el dispositivo al PC por USB y elige
   **Transferencia de archivos** en el dispositivo. En el PC, abre el almacenamiento del dispositivo, ve a
   `Android\data\io.github.morerokk.mhguxxrelink\files\` y copia las carpetas `exefs` y `romfs` del juego en la carpeta
   `data` de ahí:

   ```
   Android/data/io.github.morerokk.mhguxxrelink/files/
     data/
       exefs/
         main
         (main.npdm, rtld, sdk, subsdk0)
       romfs/
         nativeNX/
         (el resto del romfs del juego)
   ```

   Si el PC no muestra la carpeta `files` o `data`, reinicia el dispositivo y vuelve a conectarlo (o crea `data` tú
   mismo). El gestor de archivos del propio dispositivo no puede abrir `Android/data` desde Android 11, así que usa un
   PC. Con [adb](https://developer.android.com/tools/adb) también puedes enviarlos desde una terminal:
   `adb push exefs romfs /sdcard/Android/data/io.github.morerokk.mhguxxrelink/files/data/`
4. Conecta tu mando e inicia el juego.

Las preguntas del primer inicio, los avisos de carpetas y permisos, el progreso de copia y los errores usan los
diálogos propios de la app en bronce oscuro y dorado (icono, logotipo y texto en chino en sistemas chinos o cuando el
idioma del menú es 中文); el selector de carpetas de Android sigue el idioma del sistema. Otros idiomas del sistema
muestran estos diálogos en inglés por ahora.

### HarmonyOS

**Los teléfonos HarmonyOS son compatibles** mediante el port OHOS de `ohos/`: el mismo runtime se compila como
`libmhgucore.so` (`make PLATFORM=ohos`) y lo inicia el lanzador HAP nativo de `ohos/mhgu-hap` (paquete
`com.mhgu.relink.ohos`). Los controles táctiles, el menú de ajustes, el guardado en la nube, los mods y el trabajo de
interfaz del port Android se comparten o están alineados; los pasos de compilación, firma e instalación y las notas de
validación en dispositivo están en [docs/PORT-OHOS-MIGRATION.md](docs/PORT-OHOS-MIGRATION.md),
[ohos/docs/PORT-VALIDATION.md](ohos/docs/PORT-VALIDATION.md) y
[docs/PARITY-ANDROID-OHOS.md](docs/PARITY-ANDROID-OHOS.md). No se publican builds compiladas en este repositorio ni en
GitHub Releases: las builds para Windows, Linux, Android y teléfonos HarmonyOS se distribuyen mediante nuestro netdisk
(las de teléfonos HarmonyOS también se pueden compilar desde el código fuente con la cadena de herramientas OHOS).
Sigues necesitando tus propios archivos `exefs` y `romfs`.

**HarmonyOS PC (2in1 / x86_64) es compatible**: compila `libmhgucore.so` x86_64 con `make PLATFORM=ohos-x86_64` (`ohos/ohos-x86_64.mk`); el módulo NAPI de `ohos/mhgu-hap` lo carga, la HAP incluye `2in1` en `deviceTypes` y los dispositivos 2in1/emulador de PC funcionan en ventana con teclado/ratón. Los teléfonos siguen con `PLATFORM=ohos` (arm64). Notas de compilación/firma: [docs/PORT-OHOS-MIGRATION.md](docs/PORT-OHOS-MIGRATION.md) y `ohos/ohos-x86_64.mk`; igual que con los teléfonos, no se publican binarios de PC en este repositorio ni en GitHub Releases: compila desde el código fuente.

## Controles

En Android y en teléfonos HarmonyOS, los controles táctiles en pantalla funcionan junto a un mando (y por sí solos):
consulta [docs/TOUCH-CONTROLS.md](docs/TOUCH-CONTROLS.md).

Debería funcionar casi cualquier mando que exista, siempre que SDL lo admita. Si hay más de uno conectado (una Steam
Deck con un mando enchufado, por ejemplo), pulsa un botón en el que quieras usar. Si de verdad quieres intercambiar
los botones frontales en mandos que no son de Nintendo, abre el .ini y pon `FaceButtons = Label`, aunque recomiendo
instalar un mod que adapte los iconos de los botones.

También hay soporte para teclado y ratón, y ahora mismo es sorprendentemente usable. Teclas predeterminadas:

| Tecla | Botón de Switch |
| --- | --- |
| W A S D | stick izquierdo (mantén Shift izquierdo para caminar) |
| Ratón | cámara |
| Clic izquierdo / clic derecho | X / A |
| Espacio / R o clic central | B / Y |
| Rueda del ratón | barra de objetos: arriba = el objeto de la izquierda, abajo = el de la derecha (en una cacería no hace falta mantener L) |
| Q / E | L / R |
| Tab / T | ZL / ZR |
| Enter / Retroceso | Plus / Minus |
| Flechas | cruceta |
| Ctrl / Alt | clic del stick izquierdo / derecho |

Puedes cambiarlas en el menú de ajustes (F1), Controles, Asignación de teclas. Puedes asignar hasta 2 teclas a una
misma acción.

Escape, Insert, F1 y de F7 a F12 no se pueden asignar, porque las reserva el recomp.

A veces el juego pide escribir con el teclado, por ejemplo para poner nombre a tu cazador o renombrar sets de
objetos. Usa el teclado para escribir, `ENTER` para confirmar o `ESC` para cancelar. En las salas multijugador puedes
usar la tecla `/` para chatear libremente. En el Centro de Caza o la Taberna en línea, las indicaciones de botones de
abajo a la derecha muestran esa tecla como **Chat** (una tecla del teclado, también si juegas con mando), y la
indicación ZR del propio juego, con los mensajes rápidos y el historial del chat, pasa a llamarse **Registro de chat**
(con el texto del juego en tu idioma).

Otras teclas útiles:

- F1: menú de ajustes
- Alt+Enter o F11: cambia entre ventana y pantalla completa
- F7: cambia el MSAA
- F12: captura de pantalla
- Pausa: pausa el juego, con **EN PAUSA** sobre la imagen oscurecida; Pausa, `ESC` o `ENTER` lo reanudan. Solo sin
  conexión: no hace nada en una sala, con la Búsqueda de cazadores activa o mientras el juego guarda. Su tecla es
  **Pausa/Suspender** en Controles, Asignación de teclas (`[Controls] PauseKey`)

## Ajustes

El menú de ajustes se abre con F1 en el teclado, o con `Plus`+`Minus` (`Start`+`Select`) en el mando. El menú
también está en español: Opciones del menú > Idioma (los jugadores nuevos con el sistema en español ya lo tienen así).

Todos los ajustes están también en `mhguxx-relink.ini`, con un comentario encima de cada uno que lo explica (en inglés).
Detalles: [docs/SETTINGS_UI.md](docs/SETTINGS_UI.md).

<details>
<summary><b>Todos los ajustes, por sección de <code>mhguxx-relink.ini</code></b></summary>

- `[Display]`: `Mode` (Borderless / Fullscreen / Windowed), `Resolution`, `RenderResolution` (la resolución 3D),
  `AspectRatio` (Auto sigue a la ventana: 16:10 y más ancho la llenan, más estrecho queda en 16:10 con barras), `FOV`
  (1.0 = el del juego), `UIAnchor` (Center mantiene el HUD en el 16:9 central en una pantalla ultrapanorámica, Edges
  lo extiende hacia los lados). La ventana se abre donde estaba al cerrar el juego, con ese tamaño (hasta que cambie `Resolution`) y en el mismo monitor (también en
  pantalla completa), en ventana o pantalla completa como quedó con F11 / Alt+Enter (hasta que cambie `Mode`), guardado en `window.txt` junto a `mhguxx-relink.ini` (no en Wayland, donde los programas no pueden
  ubicar sus ventanas)
- `[Anti-aliasing]`: `MSAA` (Off / 2x / 4x / 8x), `FXAA` (On / Off), `FXAAMode` (Original / 3_11: FXAA 3.11 en lugar
  del FXAA de GU, texturas más nítidas; Original por defecto)
- `[Upscaler]`: `FSR` (Off / On, Off por defecto), `Method` (FSR3 / SGSR2, FSR3 por defecto), `FSRQuality` (NativeAA / Quality / Balanced / Performance /
  UltraPerformance), `Sharpness`. FSR sustituye a MSAA y FXAA mientras está activado. SGSR 2 es el escalador móvil de Qualcomm para
  GPU Adreno. Detalles: `docs/FSR-PORT.md`, `docs/SGSR2-PORT.md`
- `[Graphics]`: `DrawDistance` (hasta qué distancia se dibuja a la gente en las aldeas y las Salas: 1 = la del juego,
  2 = el doble, 0.5 = la mitad, 0 = sin límite; hasta 10)
- `[HDR]`: `HDR` (Off / On, Off por defecto: salida HDR10 o scRGB nativa en una pantalla HDR, un port del mod HDR de
  RenoDX para este juego; activa antes el HDR en los ajustes de pantalla del sistema), `PeakBrightness`,
  `GameBrightness`, `UIBrightness` (nits), `ToneMapper` (Vanilla / None / RenoDRT), `GammaCorrection` (Off / 2.2 /
  BT.1886), `Exposure`, `Highlights`, `Shadows`, `Contrast`, `Saturation`, `HighlightSaturation`, `Flare`, `Bloom`,
  `UnclampedScene`, `HDRFormat` (solo en el ini). Úsalo con FSR desactivado. Detalles: [docs/HDR.md](docs/HDR.md)
- `[Performance]`: `FPS` (de 30 a 240), `VSync` (Off / On / Smooth. On, "Baja latencia" en el menú de ajustes: sin
  tearing y con poco retraso, pero con los FPS a la frecuencia de tu monitor puede dar tirones de vez en cuando. Smooth,
  "Fluida": muestra cada fotograma por orden, la imagen más estable a esos FPS, con un fotograma más de retraso. Por
  encima de la frecuencia de tu monitor, desactiva VSync), `ShaderPrewarm` (On / Off: traduce todos los shaders del juego en segundo plano al iniciar, para que menos
  cosas se vean negras la primera vez que aparecen; el primer inicio tarda unos 20 s en ello, durante los logos, y la
  carpeta de caché necesita unos 340 MB). `pipelines.list`, junto al exe, lista las combinaciones de shaders que usan
  las zonas habituales; con el precalentamiento activado también se preparan en segundo plano, así que al entrar en
  esas zonas por primera vez ya no se ven superficies negras un momento. Solo se hizo con MSAA desactivado; el resto
  se sigue preparando la primera vez que hace falta. Cómo grabar más: [docs/PIPELINE_LIST.md](docs/PIPELINE_LIST.md).
  `LoadingIndicator` (On / Off: el recuadro "Cargando" de la esquina inferior derecha mientras el juego arranca y
  prepara sus shaders; solo en el ini, no en el menú de ajustes)
- `[Controls]`: `FaceButtons` (Position / Label), `MenuConfirm` (el botón de confirmar del menú de ajustes),
  `BackgroundInput` (On / Off: el mando sigue funcionando con la ventana del juego en segundo plano, por ejemplo con
  una wiki delante; On por defecto), `ComboInputWindow` (Lenient / Strict: cuánto espera el juego a un segundo botón
  en entradas como el X+A de la Cornamusa; Lenient, por defecto, lo mismo que a 30 fps con cualquier tasa de
  fotogramas; Strict, un número fijo de fotogramas, más corto cuanto más altos son los fps)
- `[Mouse]`: `MouseSensitivity` (1 = por defecto, de 0.1 a 10)
- `[Multiplayer]`: `Port`, `Join` (direcciones de anfitriones fuera de tu LAN), `Server` (servidor de salas por
  internet: vacío = el predeterminado `hub.mekcck.online`, `Off` = ninguno, o `host[:puerto]`), `Key` (clave de emparejamiento: solo los
  jugadores con la misma clave ven las salas de los demás; vacío = públicas), `SyncSmallMonsters`, `ShareUrgentCredit` (On por defecto: una misión Urgente que publicó otra persona
  también cuenta para ti al completarla, si la tienes desbloqueada), `ShareDeviantCredit` (On por defecto: lo mismo
  para las misiones de permiso especial, así se te desbloquea también el siguiente nivel)
- `[Monster HP]`: factores de vida de los monstruos y de sus partes (retrocesos, roturas, cortes) para 1 a 4 cazadores en las misiones de la Sala, y excepciones por misión (por
  defecto: todos 1, como el juego original). El botón Reequilibrado del menú F1 pone 0.74, 1, 1.26 y 1.48: los 1, 1.35, 1.7 y 2 de
  Monster Hunter Rise, con 2 cazadores como la vida propia del juego. En una sala se usan los valores del jugador que la creó
- `[Village Quests]`: `VillageQuestsInHub` (On por defecto), `HubHP` (1.5 por defecto: las misiones de la Aldea
  publicadas en la Sala multiplican primero la vida de sus monstruos y de sus partes por este valor y luego por el factor de
  `[Monster HP]`)
- `[Quest Rewards]`: `HoldASend` (On por defecto: al final de una misión, mantén A en la pantalla Enviar a la caja de objetos
  de la caja de recompensas para enviar los objetos a la caja uno tras otro; lo mismo en las cajas del comerciante
  Felyne y de los Cazadores Miaunstruo)
- `[Discord]`: `RichPresence` (On por defecto: tu perfil de Discord muestra dónde estás, los monstruos que cazas y el
  mapa, y cuántos hay en tu sala o misión; Discord tiene que estar abierto en el mismo ordenador), `ShowHunter` (On
  por defecto: también el nombre de tu cazador, su RC y su tipo de arma)
- `[Bonus Content]`: `BonusContent` (On por defecto), ver más abajo
- `[Audio]`: `Volume` (de 0 a 100: todo el juego), `MuteInBackground` (On / Off, Off por defecto: sin sonido mientras
  la ventana del juego está en segundo plano), `Output` (Stereo, el predeterminado / 5.1: el juego mezcla su sonido en
  5.1, como en la salida envolvente de la Switch; 5.1 lo reproduce en un equipo envolvente, Stereo lo reduce a dos
  canales; se aplica al guardar), `Device` (Default, el predeterminado: el dispositivo predeterminado del sistema,
  también si cambia con el juego abierto / el nombre de un dispositivo como lo muestra el menú de ajustes: siempre ese
  dispositivo, sin sonido mientras está desconectado; se aplica al guardar)
- `[Application]`: `ConfirmExit` (preguntar antes de cerrar la ventana), y para el menú de ajustes `Language`
  (English / Spanish / 中文, chino simplificado / 한국어, coreano / 日本語, japonés / Français, francés / Deutsch, alemán / Русский, ruso / 繁體中文, chino tradicional / 梗体中文, chino de memes (variante humorística) / ไทย, tailandés (etiquetas traducidas; la ayuda larga en inglés); un jugador nuevo recibe el idioma del sistema si es
  uno de estos, si no, inglés, y un Language guardado siempre se mantiene. Los caracteres chinos, coreanos, japoneses y rusos salen de
  `mhguxx-relink-cjk.otf`, junto al programa, o si no de las fuentes del sistema (Android: Noto Sans
  CJK); un mod puede traer la suya como romfs `nativeNX/forge/fonts/MHGU-CJK.ttf`), `ButtonIcons` (Xbox / Switch / PlayStation), `Theme` (Hunter, el predeterminado / Gold / Blue:
  los colores del menú de ajustes) y `MenuScale` (del 50 al 200 por ciento), y `Updates` (Ask / Auto / Off: qué hace
  `mhguxx-relink-updater`, ver "Mantenerlo actualizado"). Con el ratón, arrastra la parte de arriba del menú de ajustes
  (sus pestañas) para moverlo, y el agarre de la esquina inferior derecha para cambiar su tamaño; Opciones del menú >
  Acoplar menú lo devuelve a su sitio.

</details>

## Multijugador

Por LAN o una VLAN debería funcionar sin más. Verás automáticamente las salas que estén en tu misma red.

El juego viene además con mi propio servidor LDN preconfigurado (el software del servidor para alojar el tuyo está
incluido en este repositorio). Por defecto, esto te permite ver a otros jugadores y salas en línea usando la opción
"Local Wireless" del juego.

Si solo quieres jugar con amigos o grupos ya formados, pon una clave de emparejamiento en el menú F1. Quienes tengan
la misma clave solo se verán entre sí.

Consulta [server/original/README.md](server/original/README.md) si quieres alojar tu propio servidor LDN. Si no se puede conectar con el
servidor de salas, un aviso en la parte de arriba de la pantalla te lo dirá. Intento mantener el servidor LDN activo
24/7.

### Servidores hub federados

Junto al servidor original en Go de [server/original/](server/original/) ([cómo compilarlo y ejecutarlo](server/original/README.md)), el repositorio incluye servidores hub federados en Go, Python/asyncio y Rust/tokio en [server/federated/](server/federated/). Conservan el protocolo del servidor original de cara al juego y añaden **MHGF v3**: un plano de control TLS, anuncios firmados de servidores, descubrimiento de pares (`PEERS3`) y conexiones directas o con perforación de NAT usando el relé como alternativa, para que los jugadores de distintos servidores hub puedan encontrar y unirse a las salas de los demás (y los cinco juegos compatibles comparten el puerto del juego). Consulta [server/README.md](server/README.md), [docs/FEDERATION.md](docs/FEDERATION.md), [docs/FEDERATION-V3.md](docs/FEDERATION-V3.md) y las notas de versión en [docs/RELEASE-V3.md](docs/RELEASE-V3.md). Los servidores federados fueron escritos por MEKCCK / MHRelink y están bajo la licencia MulanPSL-2.0 del repositorio; el aviso MIT del servidor hub original se conserva en `THIRD_PARTY_NOTICES`.

También puedes jugar en multijugador sin servidor LDN con tus amigos. El anfitrión tiene que abrir el puerto
correspondiente (39500 TCP/UDP por defecto), y todos los demás tienen que poner la IP del anfitrión en su archivo
.ini (`Join = xxx.xxx.xxx.xxx`).

Elige las opciones multijugador de "Local Wireless", ya que este port se hace pasar por una Switch cercana con conexión
inalámbrica. Las opciones en línea no están disponibles y no hacen falta.

### Códigos de sesión y amigos

Estos necesitan un servidor de salas que los conozca (el predeterminado lo hace). En el menú F1, página Amigos:

- **Código de sesión**: cada sala que alojas recibe un código como `ABCD-EFGH`. Compártelo y los demás lo introducen en
  **Unirse con código**: el juego se une a la sala al momento, con o sin tu clave de emparejamiento (si están en una
  misión, en cuanto vuelvan a una aldea). Si falla, la sala aparece la primera al buscar salas durante 10 minutos.
  Confirmar en la fila copia el código.
- **Amigos**: en una sala, los demás cazadores aparecen ahí: Confirmar en uno le envía una **solicitud de amistad**, que
  acepta o rechaza en la misma página (un aviso se lo indica). También puedes dar tu **código de amigo**
  (`ABCD-EFGH-JKMN-PQRS`) a cualquiera y añadir el suyo con **Añadir un amigo**. Cuando os habéis añadido mutuamente, ves
  si están en línea o en una sala; Confirmar en un amigo que está en una sala se une a ella igual que con un código, y
  el propio juego los cuenta como amigos: la contraseña de una sala para "todos menos amigos" les deja entrar. Los
  avisos pueden indicarte cuándo un amigo abre una sala (**Avisos de salas de amigos**) o se conecta
  (**Avisos de amigos en línea**); ambos están desactivados por defecto.
- **Solicitudes de amistad** (activadas por defecto): una solicitud que rechaces sigue rechazada hasta que reinicies el
  juego, salvo que añadas tú a ese jugador. Desactívalas para no recibir ninguna solicitud; entonces tu código de amigo
  tampoco se comparte en las salas, y puedes seguir añadiendo a otros por su código.
- **Eliminar amigos**: un amigo al que eliminas queda en una lista de eliminados (en `friends.txt`), así que sus
  solicitudes no vuelven hasta que lo añadas tú de nuevo, y su juego también te quita de su lista (con un servidor de
  salas actualizado).
- **Discord**: con Rich Presence activado, tus amigos de Discord pueden usar "Unirse" en tu perfil mientras estás en una
  sala con sitio libre.
- **Jugadores recientes**: `recent-players.txt` en la carpeta de partidas guardadas enumera los cazadores que conociste en las salas: la hora, su código de amigo y su nombre, con los más recientes al final. Sirve para volver a encontrar a alguien que se fue (o después de un cierre inesperado). Los jugadores en emulador y los que tienen **Solicitudes de amistad** desactivadas no aparecen. No publiques el archivo: contiene los códigos de amigo de otras personas.
- Tu código de amigo y tu lista de amigos se guardan en la carpeta de guardado (`friends-id.bin`, `friends.txt`), no en
  `mhguxx-relink.ini`, así que compartir tus ajustes nunca los comparte. Conserva `friends-id.bin` cuando muevas tus
  partidas para mantener tu código de amigo.

### Juego cruzado con emuladores (experimental)

También puedes jugar con gente en Ryujinx / Ryubing, y en suyu, yuzu, Eden, Citron y los demás forks que conservaron
sus salas multijugador. Todavía es experimental: se ha probado con el software de servidor de los emuladores, pero aún
no en cacerías reales con jugadores reales de emuladores. Si algo falla, [abre un
issue](https://github.com/MHRelink/MHGUXX-Relink/issues/new/choose) con tu `log.txt`.

Antes de nada:
- El juego cruzado se configura en el menú F1, en la página Red, bajo Juego cruzado con emuladores, o en `mhguxx-relink.ini`,
  en `[Multiplayer]` (los ajustes de abajo). Los cambios se aplican tras reiniciar.
- Todos necesitan la versión 1.4.0 del juego, también los jugadores de emuladores.
- Los extras de este port (sincronizar monstruos pequeños, escalar la vida) se desactivan en una sala con jugadores de
  emuladores: solo los jugadores de este port los entienden.

**La forma fácil: un jugador de este port lo aloja todo.** El anfitrión activa los servidores que vienen dentro del
juego:

```ini
RyuServe = On        ; para jugadores de Ryujinx / Ryubing (puerto TCP 30456)
RoomServe = On       ; para jugadores de suyu, yuzu, Eden, Citron... (puerto UDP 24872)
RoomPassword =       ; opcional: una contraseña para la sala multijugador
```

Solo funcionan mientras el juego local inalámbrico está abierto, así que el anfitrión crea una sala como siempre. Para
jugar por internet, el anfitrión abre esos puertos, o todos usan una VPN como Radmin. Después:
- **Los jugadores de Ryujinx** ponen como servidor LDN la dirección del anfitrión (puerto 30456) y buscan salas en
  Local Play.
- **Los jugadores de suyu / Eden / Citron** se conectan a una sala multijugador en la IP del anfitrión, puerto 24872
  (con la contraseña, si la hay).
- **Los demás jugadores de este port** ponen `RyuServers = <la dirección del anfitrión>`, para que la sala aparezca en
  su búsqueda de salas.

Con los dos servidores activos, los jugadores de Ryujinx y los de las salas multijugador juegan todos en la misma sala.

**Usar un servidor que ya existe:**
- `RyuServers = host[:puerto], ...`: servidores LDN de Ryujinx cuyas salas aparecen en la búsqueda de salas (puerto
  por defecto 30456).
- `RyuHost = host`: las salas que crees se hacen en ese servidor, para que los jugadores de Ryujinx que estén en él
  puedan entrar.
- `RoomServer = host[:puerto]` y `RoomHost = On`: lo mismo para una sala multijugador al estilo de suyu (puerto por
  defecto 24872). `RoomName` es tu nombre en ella, `RoomPassword` su contraseña.
- `RyuHost` y `RoomHost` a la vez crean una sola sala a la que pueden entrar tanto jugadores de Ryujinx como de salas
  multijugador.
- Por favor, no uses para esto el servidor LDN público de Ryujinx: es para usuarios de Ryujinx. Monta tu propio
  LdnServer de Ryujinx, o simplemente usa `RyuServe`.

**Conviene saber:**
- Para un grupo privado con jugadores de Ryujinx, pon en `RyuPassphrase` `Ryujinx-` seguido de exactamente 8 dígitos
  hexadecimales (por ejemplo `Ryujinx-1a2b3c4d`), y que los jugadores de Ryujinx pongan la misma. Cualquier otra cosa
  (también una errata) cuenta como sin contraseña, es decir, tu sala es **pública**. Ryujinx hace lo mismo.
- Las salas con jugadores de Ryujinx y de salas multijugador a la vez son las menos probadas. Si ahí pasa algo raro
  (jugadores que no se ven en una misión, por ejemplo), prueba con una sala solo de jugadores de Ryujinx o solo de
  salas multijugador.
- Si las cosas van raras después de que alguien saliera y volviera a entrar en una sala de juego cruzado, crea una sala
  nueva.

## Guardado en la nube (MHGU CLOUD)

La compilación incluye también **MHGU CLOUD**, un panel de guardado en la nube para Windows y Linux (dentro del menú de ajustes) y una página de guardado en la nube a pantalla completa en Android y teléfonos HarmonyOS. Permite guardar la partida en un ZIP local, subirla a WebDAV de JianguoYun (Nutstore), listar, descargar y restaurar partidas, y convertir entre partidas de MHGU y de MHXX de 3DS en ambos sentidos. Los archivos locales se guardan en `MHGUCloud/archives` (en el directorio padre de `save_0` en Windows y Linux; en la carpeta de archivos elegida en Android y teléfonos HarmonyOS). Restaurar sustituye los tres espacios de personaje y, salvo que lo desactives, hace antes una copia de la partida actual.

- Ábrelo desde el menú de ajustes: **F1** (o `Plus`+`Minus`) → **MHGU CLOUD** en la parte superior de la página Pantalla. En Windows y Linux dibuja el panel MHGU CLOUD sobre el menú; en Android y teléfonos HarmonyOS abre la pantalla MHGU CLOUD.
- En **Connection settings** (ajustes de conexión), escribe tu correo de JianguoYun y una contraseña de aplicación creada para "MHGU CLOUD" (web de Nutstore → información de la cuenta → seguridad → aplicaciones de terceros), guarda y prueba la conexión. Las credenciales se guardan en el Administrador de credenciales de Windows / Android Keystore / almacenamiento seguro de HarmonyOS (HUKS), no en `mhguxx-relink.ini`.
- En Linux no hay Administrador de credenciales de Windows: el correo, la contraseña de aplicación y la opción de copia de seguridad antes de sobrescribir se guardan en `$XDG_CONFIG_HOME/mhguxx-relink/cloud.conf` (o `~/.config/mhguxx-relink/cloud.conf` si `XDG_CONFIG_HOME` no está definido), en texto plano y con permisos `0600` (no se escriben en el registro de la aplicación). **Clear saved credentials** (borrar las credenciales guardadas) elimina ese archivo; `MHGU_CLOUD_CONFIG_DIR` permite cambiar el directorio para las pruebas.
- **Crea primero una partida de MHGU** y vuelve a la pantalla de título antes de restaurar o sobrescribir una partida; no entres en el juego ni guardes mientras se ejecuta una subida, descarga o restauración. En Windows y Linux, antes del primer uso crea la carpeta `MH存档` en la raíz de tu unidad Nutstore con las carpetas `MHGU` y `MHXX` dentro; Android y HarmonyOS crean `MHGU` en la primera subida.
- **Windows** necesita `mhgu_cloud.dll` junto a `mhguxx-relink.exe` y Cargo (Rust stable) para compilarlo; la compilación normal y el archivo de versión lo colocan ahí. **Linux** usa el mismo panel y la misma biblioteca Rust: `make` convierte `cloud/pc` en `build/libmhgu_cloud.so` (se carga desde junto a `build/mhguxx-relink`), así que también necesita Rust stable y Cargo; `make dist` incluye `libmhgu_cloud.so` y sus licencias (`MHGUCloud-ThirdParty.txt` en `licenses/`). **Android** ya incluye la pantalla y sus bibliotecas de red (`android/libs/`); **los teléfonos HarmonyOS** tienen la página de guardado en la nube y el cliente WebDAV integrados en el lanzador HAP (`ohos/mhgu-hap`, `Cloud.ets` / `WebDav.ets`), con el mismo aviso de subida tras guardar.
- El aviso automático tras guardar la partida («¿subir una copia a la nube?») solo existe en Android y teléfonos HarmonyOS; en Linux, usa la copia de seguridad y subida manual del panel.
- Todas las plataformas suben los archivos a la nube como `Relink_<carpeta>_<marca de tiempo>.zip`; al leer la lista no se filtra por prefijo, así que los archivos `OHOS_*`, `Android_*` y `PC_*` de XTH y los `.zip` antiguos sin prefijo siguen apareciendo y se pueden descargar y restaurar.
- La guía completa (convenciones de carpetas, cómo funciona cada acción, dónde van los archivos, comandos de compilación y comprobaciones sin conexión, y las pruebas de compatibilidad de listas WebDAV en móviles) está en [cloud/README.md](cloud/README.md). La función está bajo la licencia MulanPSL-2.0 del repositorio; la atribución de sus autores (MEKCCK y NovemLaurant, CLOUD integration) se conserva en `THIRD_PARTY_NOTICES`, y los avisos de sus dependencias de terceros están en [cloud/licenses/](cloud/licenses/) (se incluyen en `licenses/` como `MHGUCloud-ThirdParty.txt`). No subas nunca partidas personales ni credenciales de cuenta.

## Contenido extra

Por defecto, la subcarpeta `bonus` de las versiones contiene una partida con todo el contenido gratuito en línea
(misiones de evento, packs de objetos, felynes), que se copia a tu partida la segunda vez que se inicia el juego.

Si no lo quieres, pon `BonusContent = Off` o no incluyas una partida en la subcarpeta `bonus`. También puedes poner tu
propia partida si quieres. Ten en cuenta que este port no intentará copiar el contenido extra si ya existe.

## Mods

Para instalar un mod, pon su carpeta en `mods\`. Para desinstalarlo, quita la carpeta. Los mods se aplican sobre el
juego al iniciarlo.
- Los mods de romfs (archivos que reemplazan o añaden datos del juego) se buscan dentro de la carpeta del mod,
  incluida la estructura `atmosphere\contents\0100770008DD8000\romfs`.
- Cuando varios mods traen el mismo archivo del juego (como `resident_eng.arc`), solo se aplican las entradas que
  cada mod cambió respecto al juego, así que los mods que cambian archivos distintos dentro de él funcionan juntos. Si
  dos mods cambian la misma entrada, gana el que va después en el orden de carga, y el registro lo indica ("changes
  ..., which an earlier mod changed too"). Los mods se cargan en orden alfabético. Para elegir el orden, crea
  `mods\load_order.txt` con el nombre de una carpeta de mod por línea: entonces solo se cargan los mods de la lista,
  en ese orden. Los archivos combinados se guardan en `cache\arcmerge\`.
- Se admiten archivos `.arc` parciales (así que también funcionan los `.arc` que solo contienen una entrada que
  reemplazar). Las entradas se emparejan con las del juego por su nombre interno y su tipo, y la versión del archivo
  tiene que ser la del juego (17). Un archivo que no contiene ninguna entrada del juego lo sigue reemplazando entero.
- La pestaña **Mods** del menú de ajustes hace esto sin editar archivos: lista las carpetas de mods, activa o
  desactiva cada una, las sube o las baja, y escribe `mods\load_order.txt` al pulsar Guardar (reinicia para
  aplicarlo; los mods que añadas después también se cargan, detrás de los de la lista, hasta que los desactives; un
  mod desactivado conserva su lugar en el orden). También compara los mods y lista los que cambian los mismos
  archivos del juego (y cuál de los dos se usa), y puede aplicar un orden sugerido, con los mods que cambian más
  archivos primero.
- Se aplican los parches de exefs (`.pchtxt`, `.ips` / IPS32), tanto a datos como a código. El código del juego está
  precompilado, así que una función que cambia un parche se ejecuta en un intérprete (algo más lento, solo esa
  función). Los módulos de código propios de un mod (`exefs\subsdk1`, etc., como en el
  [MH4U Port](https://github.com/Scrimas/MH4U-port-to-MHGU)) también se cargan y se ejecutan en el intérprete. El
  registro indica qué se parcheó y qué se cargó (líneas `[mods]`).
- Se cargan los plugins de Forge (`.nro` en `romfs\nativeNX\plugins\`). El cargador propio de Forge (el
  `exefs\subsdk9` que incluyen Forge y los mods con plugins de Forge) no hace falta y se ignora: el port ejecuta los
  plugins él mismo. El menú de Forge con los ajustes de los plugins se abre con Insert, o con la tecla puesta como
  **Menú de Forge** en Controles, Asignación de teclas (`[Controls] ForgeMenuKey`; el 0 del teclado numérico con Bloq
  Num desactivado cuenta como Insert; el `config.ini` propio de Forge, si un mod lo incluye, aún puede fijar
  `[log] level`) o, solo con mando, con
  **Abrir el menú de Forge** al final de la pestaña Mods de las opciones; usa el ratón, el teclado o el mando en él.
  Si se ve demasiado pequeño, **Escala del menú de Forge**, en el mismo sitio, lo agranda (`[Application] ForgeMenuScale`,
  del 50 al 300 por ciento).
  Con mando, el botón que cancela en los menús del juego (cuando no queda nada que cancelar en la ventana de Forge) o
  Start + Back lo cierra. Mientras está abierto, el juego no recibe la entrada del mando. Las posiciones de las ventanas se
  guardan en `forge_imgui.ini`.
- Para quienes hacen mods: además de la API de Forge, el port da a los mods el ratón: `forge_input_getMouse` (el
  puntero en la pantalla de 1280x720 y los botones), `forge_input_getMouseMove` (el movimiento, también mientras lo
  tiene la cámara de la cacería) y `forge_input_setMouseFree` (sin capturarlo mientras el menú propio de un mod está
  abierto), y las asignaciones de teclas: `forge_input_setKeybind` (otras teclas para una fila de `[Keybinds]` durante
  un tiempo, sin cambiar los ajustes del jugador), `forge_input_getKeybind`, `forge_input_getModKeybind` (lo que un mod
  ha puesto para una fila, si lo hay) y `forge_input_getKeyPressed` (la tecla que se acaba de pulsar, por su nombre,
  para el menú de asignación de teclas propio de un mod). El menú de ajustes muestra qué filas tiene un mod. Ver
  `runtime/forge.c`.
- No necesitas mods de resolución, de límite de FPS ni de conexión. Este port ya incluye esas funciones.

**Dónde conseguir mods:**

- [El repositorio MHGURecomp-Mods](https://github.com/Oddity-git/MHGURecomp-mods)
- [MHGU en GameBanana](https://gamebanana.com/mods/games/17088)

**Recursos para hacer mods:**
- [Wiki MHGU-Modding](https://github.com/RTHKKona/MHGU-Modding/wiki)
- [Forge de Fexty](https://github.com/Fexty12573/forge)

### Runtime Mods (RM API: Lua / WASM / native)

Coloca los mods de confianza con su archivo `mod.ini` en `runtime_mods/<id>/` y reinicia el juego. Lua, los módulos nativos y WASM comparten el registro integrado de Relink. No hace falta `mhgu-sdk.nro`, pero puedes conservarlo junto con los complementos antiguos. No repitas identificadores en una misma tabla y haz una copia de toda la carpeta de guardado antes de combinar mods.

[Funciones disponibles (en inglés)](README.en.md#runtime-mods-rm-api-lua--wasm--native): armas, estilos, técnicas de caza, equipo, herrería, monstruos, recompensas, misiones y mapas. Los movimientos personalizados se usan sin conexión por defecto. `sync` solo reproduce la animación en los demás equipos, sin sincronizar todo el combate.

[docs/RUNTIME-MODS-API.md](docs/RUNTIME-MODS-API.md), [docs/RUNTIME-MODS-GUIDE.md](docs/RUNTIME-MODS-GUIDE.md),
[docs/RUNTIME-MODS-STATUS.md](docs/RUNTIME-MODS-STATUS.md), [docs/RUNTIME-MODS-ROADMAP.md](docs/RUNTIME-MODS-ROADMAP.md),
[docs/RUNTIME-MODS-NATIVE-ABI-POLICY.md](docs/RUNTIME-MODS-NATIVE-ABI-POLICY.md), [docs/RELEASE-P2-PREVIEW.md](docs/RELEASE-P2-PREVIEW.md), [docs/P2-HELP-WANTED.md](docs/P2-HELP-WANTED.md).

### Para autores de mods

Consulta la [guía para autores de mods](modmaker-guidance.md) (en inglés) para ver cómo desarrollar tu mod.

## Módulos del motor

Los módulos del motor (engine modules) son programas nativos que amplían el port, no el juego (por ejemplo, otro escalador).
No son mods ni plugins de Forge, y **se ejecutan con los mismos permisos que el juego, así que instala solo los que sean de
confianza**. No se carga nada si no lo pides: pon la carpeta del módulo en `engine_modules\` y añade el nombre de su carpeta en
una línea propia de `engine_modules\enabled.txt`. `log.txt` indica los que se han cargado. Detalles para quienes los programan:
[docs/ENGINE-MODULES.md](docs/ENGINE-MODULES.md).

Para quienes crean mods: los mods del juego deberían ser siempre plugins de Forge (o mods de datos), no módulos del motor. Forge
ya puede hacer casi cualquier cosa con el juego, y sus plugins también funcionan en una Switch y en emuladores. Los módulos del
motor son para lo que solo tiene sentido en el port, como otro escalador o la integración con los amigos de Steam
([más](docs/ENGINE-MODULES.md#use-forge-for-game-mods)).

Los lanzadores y gestores de mods pueden saber por el código de salida del juego si se cerró con normalidad o falló, y si
el fallo fue en el juego, en el port, en un plugin de Forge, en un mod de subsdk o en un módulo del motor:
[docs/EXIT-CODES.md](docs/EXIT-CODES.md).

## Trucos

Puedes configurar los trucos en el menú F1. También puedes configurarlos a mano poniendo archivos .txt en la
subcarpeta `cheats/`.

Todos los trucos empiezan activados, pero se pueden desactivar en el menú F1. Cualquier código de trucos para GU
debería funcionar, igual que en un emulador. Un archivo puede tener cualquier número de trucos, cada uno empezando con
su nombre entre corchetes:

```
[Skill points x2]
04000000 000DFAB4 E1A00080
```

- Activa o desactiva cada truco en el menú de ajustes (F1), en la pestaña Trucos. Se aplica en cuanto pulsas Guardar. Los
  archivos de trucos añadidos, editados o borrados cuentan la próxima vez que se abre el menú de ajustes.
- Para desactivar un archivo sin borrarlo, haz que su nombre empiece por `_`.
- Los trucos que cambian el código del juego también funcionan, pero por cada uno que uses puede que notes una
  pérdida de rendimiento *muy* pequeña. Para la gran mayoría de códigos no importará.
- `log.txt` lista los trucos que cargó, y los que no pudo leer.
- Hay algunos trucos de ejemplo en `extras\cheats\`. [Para más, mira la página de códigos de trucos de la wiki MHGU Modding.](https://github.com/RTHKKona/MHGU-Modding/wiki/Cheat-Codes)
    - El truco Valor Sheathe de este repositorio no hace nada si no tienes instalado MHGU Rebalanced.
- **Por favor**, avisa a los demás jugadores en multijugador si usas trucos, y cuáles. Sé amable.

## Compilar desde el código fuente

La compilación recompila el código del juego a partir de tu propia copia. Nada en este repositorio contiene código ni
datos del juego, así que primero necesitas los archivos del juego extraídos (ver arriba).

### 1. Herramientas (Windows)

1. Instala [MSYS2](https://www.msys2.org/) en `C:\msys64`.
2. En la terminal **MSYS2 UCRT64**, instala el compilador y las bibliotecas:

   ```bash
   pacman -S --needed make git diffutils \
     mingw-w64-ucrt-x86_64-clang mingw-w64-ucrt-x86_64-lld mingw-w64-ucrt-x86_64-pkgconf \
     mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-libusb mingw-w64-ucrt-x86_64-shaderc \
     mingw-w64-ucrt-x86_64-nasm mingw-w64-ucrt-x86_64-vulkan-headers mingw-w64-ucrt-x86_64-vulkan-loader \
     mingw-w64-ucrt-x86_64-vulkan-memory-allocator \
     mingw-w64-ucrt-x86_64-opus
   ```

   FFmpeg (para los vídeos del juego) no se instala: la primera compilación descarga su código fuente y compila dentro
   del ejecutable la pequeña parte que necesitan los vídeos (ver "FFmpeg" más abajo). SDL3 tampoco: la primera compilación
   descarga la versión de SDL y compila `SDL3.dll` con libusb, que el paquete SDL3 de MSYS2 no incluye y los mandos de
   Switch 2 necesitan (`SDL3=system` usa en su lugar el paquete de MSYS2).

3. Instala [Python](https://www.python.org/) 3.10 o más reciente para Windows. Después, en un Símbolo del sistema en
   la carpeta del repositorio, crea el entorno virtual de las herramientas (el Makefile usa `tools\venv` si existe):

   ```bat
   py -3 -m venv tools\venv
   tools\venv\Scripts\pip install -r tools\requirements.txt
   ```

4. Para el panel de guardado MHGU CLOUD de Windows y Linux, instala [Rust](https://rustup.rs/) stable (con Cargo) y
   asegúrate de que `cargo` funciona en la terminal UCRT64 y en el entorno de compilación de Linux: la compilación
   de Windows convierte `cloud/pc` en `mhgu_cloud.dll` junto a `mhguxx-relink.exe`, y la de Linux en
   `libmhgu_cloud.so` junto a `mhguxx-relink` (ver [cloud/README.md](cloud/README.md)).

### 2. Recompilar y compilar

Desde la terminal UCRT64, en la carpeta del repositorio, con tus archivos del juego en una carpeta que contenga
`exefs\` y `romfs\` (como en [Instalación](#instalación)):

```bash
make gen GAME=/c/path/to/game      # traduce el código del juego a C en generated/ (~300 MB)
make -j4 GAME=/c/path/to/game      # compila todo en build/
```

La primera compilación completa tarda un rato (unos 8 minutos en un Haswell de 4 núcleos con `-j4`; con más núcleos,
un `-j` más alto). Las siguientes solo recompilan lo que cambió.

`make` convierte `build\` en una carpeta del juego lista para jugar, y no pone nada más ahí (los archivos propios del
compilador van a `obj\`):
- `mhguxx-relink.exe`, el runtime;
- `mhgugame.dll`, el código del juego recompilado;
- las DLL de MSYS2 que necesitan;
- `mhgu_cloud.dll`, la biblioteca Rust del panel de guardado MHGU CLOUD (se carga desde junto al exe; ver [Guardado en la nube](#guardado-en-la-nube-mhgu-cloud)); en Linux la compilación genera `build/libmhgu_cloud.so`;
- `data\exefs` y `data\romfs`, enlaces duros a tus archivos del juego, así que no ocupan espacio extra.

Para jugar desde otra carpeta, copia ahí el contenido de `build\`; para actualizar esa carpeta, cópialo encima (puedes
saltarte `data\` si ya está). La compilación nunca contiene ajustes, cachés, mods ni registros, así que tu
`mhguxx-relink.ini` y lo demás se quedan como están. O inicia `run-game.bat`: ejecuta `build\mhguxx-relink.exe` con los
ajustes, cachés, `mods\` y `log.txt` en `run\` (`MHGU_HOME`), manteniendo `build\` limpio. Iniciar
`build\mhguxx-relink.exe` directamente también funciona, pero entonces escribe todo eso en `build\`.

Objetivos y opciones útiles:

- `make test-lift`: comprueba el recompilador contra el emulador de CPU Unicorn con miles de instrucciones del juego.
- `make clean`: borra los archivos compilados (`obj\` y los programas de `build\`). Conserva `build\data`.
- `GENARCH=-march=x86-64-v3`: compila el código del juego con AVX2 + FMA (Haswell o posterior) en lugar del SSE4.2
  por defecto (`-march=x86-64-v2`). En las pruebas hasta ahora no es más rápido de forma apreciable.
- `FFMPEG=system`: enlaza las bibliotecas de FFmpeg del sistema en lugar de compilarlas (ver más abajo).
- `SDL3=system`: enlaza el SDL3 del sistema (Windows: el de MSYS2, sin los mandos de Switch 2) en lugar de compilarlo.
- Linux: `SHADERC=system`: enlaza el shaderc del sistema en lugar de compilarlo (ver Linux).

### FFmpeg

Los vídeos del juego son archivos MP4 con vídeo H.264 y audio AAC. La primera compilación descarga el código fuente de
FFmpeg (`third_party/ffmpeg/`, una versión fijada y comprobada con su SHA-256), compila en `obj/` solo el lector de
MP4 y esos dos decodificadores, y los enlaza dentro del ejecutable. No hace falta instalar ni distribuir nada de
FFmpeg, y la versión de Linux funciona en cualquier distribución, tenga la versión de FFmpeg que tenga (o ninguna).
Para esto hace falta `curl` y, para el código x86 rápido de FFmpeg, `nasm` (sin él, FFmpeg usa C normal, que es
suficientemente rápido para estos vídeos). Tarda unos minutos, una sola vez. FFmpeg es LGPL 2.1; su licencia va a
`build/licenses/`.

`make FFMPEG=system` enlaza en su lugar las avformat / avcodec / avutil del sistema (FFmpeg 5.1 o más reciente), como
haría un paquete de una distribución; esa compilación solo funciona entonces con esa versión de FFmpeg.

### Publicar una versión

<details>
<summary>Para mantenedores: compilar y publicar una versión</summary>

`make dist VERSION=<la etiqueta de la versión>` compila todo con esa versión y lo empaqueta para su distribución:

```bash
git fetch --tags                          # (para que las compilaciones entre versiones conozcan la última)
make dist VERSION=0.10.4 BONUS=<ruta al archivo system de la partida extra>
```

En Windows eso escribe `dist\Windows-MHGUXX-Relink.0.10.4.zip`; en Linux (o en WSL, con `B=build-linux O=obj-linux`)
`dist/Linux-MHGUXX-Relink.0.10.4.tar.gz`, que mantiene los programas ejecutables. Cada uno contiene una carpeta con
`mhguxx-relink(.exe)`, `mhgugame.dll` / `.so`, `mhguxx-relink-updater(.exe)`, las DLL incluidas (Windows) / `libmhgu_cloud.so` (Linux), `licenses\`,
`bonus\system` (de `BONUS`, si no, vacío) y las carpetas vacías `data\`, `mods\` y `cheats\`; nunca nada del juego, ni
los ajustes, cachés o mods de la carpeta de compilación. `make dist` muestra el SHA-256 de cada archivo. Se detiene si
`tools/gen.py` u otras fuentes del traductor cambiaron desde el último `make gen`: ejecútalo antes.

En Windows, cuando el SDK de Android está instalado (ver [docs/research/android.md](docs/research/android.md)),
`make dist` escribe también `dist\Android-MHGUXX-Relink.0.10.4.apk`: solo arm64, con `pipelines.list`, `licenses`,
`touch-icons`, la pantalla MHGU CLOUD (con `android/libs/`) y la partida extra dentro, firmado con la clave de publicación.
`ANDROID_DIST=` lo deja fuera. Android solo instala una
actualización firmada con la misma clave que la app instalada, así que todas las versiones necesitan esa clave:
`%USERPROFILE%\.android\mhguxx-relink-release.keystore` y su contraseña en `mhguxx-relink-release.keystore.pass` al lado.
Guarda copias de las dos y cópialas a cada PC que publique versiones. `make dist` se detiene si la clave no está; nunca
crea una nueva por sí solo. Una clave nueva obliga a los jugadores a desinstalar primero, y desinstalar borra sus
archivos del juego y sus partidas. (`make PLATFORM=android release-key` la creó una vez.)

Sube los archivos (y el APK/HAP) a nuestro **netdisk**, no al repositorio ni a GitHub Releases: el repositorio sigue
siendo solo de código y los reenvíos del netdisk ayudan a mantener los costes de desarrollo. Mantén la versión de los
paquetes igual a la etiqueta. Estas builds no usan el flujo de release de GitHub ni el actualizador automático.

La versión sale de `git describe --tags`; una build que no coincide exactamente con una etiqueta (`0.10.3-4-gabc1234`)
es de desarrollo y no debe distribuirse como release.

`make` llena `licenses\` con todo lo que una copia tiene que llevar: el `LICENSE.txt` de este proyecto (MulanPSL-2.0),
`THIRD_PARTY_NOTICES.txt` (avisos de terceros, atribución de aguas arriba y de la contribución original, y código compilado dentro), la
licencia de FFmpeg y, en Windows, las licencias de los
paquetes de MSYS2 detrás de las DLL incluidas y de las bibliotecas enlazadas. Los avisos de dependencias de terceros de
MHGU CLOUD se distribuyen como `MHGUCloud-ThirdParty.txt` (también dentro de `assets/licenses/` del APK). `licenses\README.txt` las lista con sus
versiones y dónde está su código fuente exacto, e incluye una oferta escrita del código fuente de la DLL LGPL entre
ellas (libusb, que usa SDL3): quien publica la versión hace esa oferta, así que ten esos códigos fuente a mano
durante tres años (la dirección de MSYS2 que indica es una copia).

El exe crea las carpetas `mods` y `cheats` y el ini en el primer inicio. Después, los jugadores añaden su propio
`data\` como se describe arriba.

</details>

### Linux

Las versiones incluyen una compilación nativa para Linux (la de Windows también funciona con Proton / Wine). El
Makefile elige `runtime/platform/linux.c` cuando `uname -s` no es Windows, y todo lo demás es compartido. Además de
`make`, `git`, `clang`, `lld` y Python 3.10 o más reciente, necesita:

- Rust stable con Cargo, que compila `cloud/pc` en `build/libmhgu_cloud.so`, la biblioteca del panel MHGU CLOUD
  (`make` lo hace automáticamente; sin Rust, `make` se detiene; ver [Guardado en la nube](#guardado-en-la-nube-mhgu-cloud));
- el cargador y las cabeceras de Vulkan, más `curl` y opcionalmente `nasm` para compilar FFmpeg (ver "FFmpeg" arriba;
  no hace falta el paquete de FFmpeg);
- `cmake` y los archivos de desarrollo de lo que usa SDL en un escritorio: X11 (con Xcursor, Xext, Xfixes, Xi,
  Xrandr, Xss, Xtst), Wayland (wayland-protocols, libxkbcommon, libdecor), PipeWire, PulseAudio, ALSA, libudev, D-Bus
  y libusb (los mandos de Switch 2; SDL carga el `libusb-1.0.so.0` del sistema cuando hay uno enchufado). Igual que con FFmpeg, la primera compilación descarga versiones fijadas de SDL3 y shaderc (con glslang y
  SPIRV-Tools) a `third_party/`, comprobadas con su SHA-256, y las enlaza de forma estática, así que el juego funciona
  en distribuciones que no tienen ninguna de las dos (Ubuntu 24.04 no tiene SDL3) y la versión publicada no necesita
  nada aparte de glibc, libstdc++ y el cargador de Vulkan. SDL sigue cargando X11 / Wayland y el servidor de audio del
  sistema al ejecutarse, y cuando el sistema tiene un SDL3 de la misma versión o más reciente (mandos nuevos,
  correcciones), el juego usa ese: `log.txt` dice cuál (`[ui] SDL ...`), y `MHGU_SDL=bundled` mantiene el incluido.
  Eso tarda unos minutos, una sola vez; la compilación se detiene si SDL no encontró alguno de ellos (`SDL3_NEED`).
  `make SDL3=system SHADERC=system` enlaza en su lugar el `libSDL3.so.0` / `libshaderc_shared.so.1` del sistema, como
  haría un paquete de una distribución;
- `vk_mem_alloc.h` (3.4.0) en `third_party/vk_mem_alloc/`, que el Makefile tiene en la ruta de inclusión (un paquete
  de la distribución que instale la cabecera donde el compilador busca por defecto sirve igual);
- `zenity` o `kdialog` para el diálogo de un error fatal. Sin ninguno de los dos, el mensaje va a la terminal y a
  `log.txt` como siempre;
- para el actualizador: las cabeceras de zlib para compilarlo, y `libcurl.so.4` (curl) al ejecutarlo, que tienen
  SteamOS y las distribuciones de escritorio habituales. Carga libcurl él mismo, así que sin él el actualizador
  simplemente inicia el juego.

```bash
python3 -m venv tools/venv && tools/venv/bin/pip install -r tools/requirements.txt
make gen GAME=../mhgu/game       # como arriba: la carpeta que contiene exefs/ y romfs/
make -j8 GAME=../mhgu/game
cd build && ./mhguxx-relink
```

`build/` se convierte en la carpeta del juego igual que en Windows: `mhguxx-relink`, `mhgugame.so` con el código del
juego recompilado, `libmhgu_cloud.so` para el panel MHGU CLOUD y `data/` como enlaces duros a tus archivos del juego,
nada más; el ini, las cachés y `mods/` se escriben al lado al ejecutarlo (`MHGU_HOME=<carpeta>` los pone ahí en su
lugar). Las partidas van a
`$XDG_DATA_HOME/MHGUXX-Relink/save`, por defecto `~/.local/share/MHGUXX-Relink/save`, el equivalente de la carpeta de
`%APPDATA%` de la versión de Windows, con la misma estructura, así que pasar una partida de uno a otro es copiar
`save_0`.

Desde Windows, la versión de Linux se puede compilar en WSL con Arch Linux (`wsl --install -d archlinux`),
directamente desde la copia del repositorio de Windows, en sus propias carpetas para no tocar la compilación de
Windows:

```bash
pacman -Syu --needed make git clang lld python rust cmake vulkan-headers vulkan-icd-loader nasm vulkan-swrast \
    libx11 libxcursor libxext libxfixes libxi libxrandr libxss libxtst wayland wayland-protocols libxkbcommon \
    libdecor pipewire libpulse alsa-lib systemd-libs dbus libusb rust opus
mkdir -p /usr/local/include/vma && cp /mnt/c/msys64/ucrt64/include/vma/vk_mem_alloc.h /usr/local/include/vma/
make -j16 B=build-linux O=obj-linux     # en el repositorio, bajo /mnt/c/...
```

Arch no tiene paquete para `vk_mem_alloc.h`; el de MSYS2 (3.4.0) es el que usa la compilación de Windows.
`build-linux/data` puede contener enlaces a los archivos del juego (`ln -s /mnt/c/.../exefs build-linux/data/exefs`,
igual para `romfs`, y luego `touch build-linux/data/.complete`) en lugar de una segunda copia. También funciona ahí,
en una ventana de WSLg, lentamente: el driver Vulkan propio de WSL (dzn, Vulkan sobre Direct3D 12) no puede crear los
pipeline layouts del renderizador, así que usa el de software de Mesa con
`VK_DRIVER_FILES=/usr/share/vulkan/icd.d/lvp_icd.json`. WSLg no puede capturar el ratón (los clics siguen funcionando
como botones), y ahí las capturas de pantalla salen negras.

## Estructura del repositorio

| Carpeta | Qué contiene |
| --- | --- |
| `tools/` | el recompilador: `lifter.py` (ARM a C), `neon.py` (NEON / VFP), `gen.py` (módulos completos), `nso.py`, herramientas de prueba e investigación |
| `runtime/` | la parte del host: estado de la CPU, kernel e hilos, servicios de Switch (`services/`, `hle/`), red (`net/`), la API gráfica NVN sobre Vulkan (`nvn/`), ajustes, entrada, mods, los controles táctiles y el panel de nube de Windows y Linux |
| `updater/` | `mhguxx-relink-updater`: el actualizador de releases de GitHub; nuestras builds compiladas se distribuyen por netdisk, así que no se usa para ellas |
| `docs/` | `STATUS.md`: progreso, notas de diseño, hallazgos de ingeniería inversa, opciones de depuración; `TOUCH-CONTROLS.md`, `FEDERATION.md`, `FEDERATION-V3.md`, `RELEASE-V3.md`, `SETTINGS_UI.md` |
| `android/` | la app de Android: manifiesto, actividades Java (incluida la pantalla MHGU CLOUD y los conversores `mhsave`), JAR de nube en `android/libs/` y la compilación del APK (`apk.mk`) |
| `ohos/` | el port de HarmonyOS (OHOS): reglas de build del runtime (`ohos/ohos.mk`), el proyecto del lanzador HAP (`ohos/mhgu-hap/`), scripts de build/firma y notas de validación/paridad (`ohos/docs/`, `docs/PORT-OHOS-MIGRATION.md`, `docs/PARITY-ANDROID-OHOS.md`) |
| `server/` | los servidores de salas (LDN) para el multijugador en línea: `server/original/` (servidor original en Go, [compilar y ejecutar](server/original/README.md)) y `server/federated/` (federación MHGF v3 en Go, Python y Rust); resumen en [server/README.md](server/README.md) |
| `cloud/` | MHGU CLOUD: paquete Rust de escritorio para Windows/Linux (`cloud/pc`), conversores y pruebas Java, avisos de dependencias en `cloud/licenses/` y la guía [cloud/README.md](cloud/README.md) |
| `tests/` | pruebas que solo usan el host (ajustes, menú de ajustes, traducciones) y no necesitan archivos del juego |
| `third_party/` | código fuente fijado de las bibliotecas incluidas (SDL3, shaderc, FFmpeg, ImGui, FSR) |
| `extras/` | `cheats/`: archivos de trucos que los jugadores pueden copiar a su carpeta `cheats`; `pipelines.list`; `touch-icons/`: los 32 juegos de iconos de controles táctiles (GPL-3.0-only, ver [docs/TOUCH-CONTROLS.md](docs/TOUCH-CONTROLS.md)) |

## Licencia

El código de MHGUXX-Relink en este repositorio —incluida la función de guardado en la nube MHGU CLOUD (`cloud/`) y los
servidores hub federados (`server/federated/`)— está bajo la Licencia de Software Permisiva de Mulan, versión 2
(MulanPSL-2.0, `LICENSE`), Copyright (c) 2026 MEKCCK. Este repositorio es un fork de
[morerokk/MHGURecomp](https://github.com/morerokk/MHGURecomp), Copyright (c) 2026 Rokk (publicado originalmente bajo
la Licencia MIT); el aviso MIT original de aguas arriba se conserva en `THIRD_PARTY_NOTICES`. La función MHGU CLOUD
fue escrita por MEKCCK y NovemLaurant (CLOUD integration); los servidores federados fueron escritos por MEKCCK /
MHRelink y se basan en el servidor hub original, Copyright (c) 2026 Rokk. La función de unirse a una misión en curso,
las mejoras del guardado en la nube de Android y el aviso automático de subida se adaptaron de MHGU-Xth 0.2.6 de XTH,
con permiso, y se distribuyen bajo MulanPSL-2.0 con atribución a XTH. Todas estas atribuciones se conservan en
`THIRD_PARTY_NOTICES`, que también conserva los avisos MIT del proyecto original y del servidor hub original. El código de
terceros (LAS Recomp, Forge, cimgui, Dear ImGui, el FidelityFX SDK de AMD (FSR 3.1), FSR-Vulkan y las dependencias de
la nube) conserva su propia licencia, reproducida en `THIRD_PARTY_NOTICES` y `cloud/licenses/`. La licencia no cubre el
juego ni su código, incluido el código del juego recompilado que produce una compilación (`mhgugame.dll` / `mhgugame.so`).
Los juegos de iconos táctiles de `extras/touch-icons` son una obra aparte, Copyright (C) 2026 MEKCCK y MHRelink, bajo
GPL-3.0-only (`extras/touch-icons/LICENSE`); el arte de armas de los conjuntos `official*` pertenece a CAPCOM y no está
cubierto por esa licencia. El icono de la aplicación (`extras/icon/app-icon-h.svg` y las copias rasterizadas) es
Copyright (C) 2026 MEKCCK y MHRelink, está bajo GPL-3.0-only (`extras/icon/LICENSE`; ver `extras/icon/README.md`) y es
una obra separada del código MulanPSL-2.0.

## Aviso legal

Este proyecto no está afiliado ni respaldado por Capcom ni Nintendo. Monster Hunter es una marca registrada de Capcom.
El repositorio no contiene código, datos ni claves del juego; la compilación los lee de una copia que proporcionas tú.
Apoya a los desarrolladores comprando el juego.
