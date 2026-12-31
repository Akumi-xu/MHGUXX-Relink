<p align="center">
  <img src="docs/images/app-icon.svg" alt="Icono de MHGUXX-Relink" width="128">
  &nbsp;
  <img src="docs/images/logo.webp" alt="MHGUXX-Relink" width="560">
</p>

<p align="center"><a href="README.md">简体中文</a> · <a href="README.en.md">English</a> · <a href="README.ja.md">日本語</a> · <a href="README.ko.md">한국어</a> · <b>Español</b> · <a href="README.fr.md">Français</a> · <a href="README.de.md">Deutsch</a> · <a href="README.ru.md">Русский</a></p>

<p align="center">
  <img src="https://img.shields.io/badge/builds-netdisk%20only-c58a2e?style=flat-square&labelColor=1d1e22" alt="Compilaciones distribuidas por netdisk">
  <a href="LICENSE"><img src="https://img.shields.io/github/license/MHRelink/MHGUXX-Relink?style=flat-square&labelColor=1d1e22&color=c58a2e" alt="Licencia: MulanPSL-2.0"></a>
  <a href="https://github.com/MHRelink/MHGUXX-Relink/stargazers"><img src="https://img.shields.io/github/stars/MHRelink/MHGUXX-Relink?style=flat-square&label=stars&labelColor=1d1e22&color=c58a2e" alt="Estrellas de GitHub"></a>
</p>

# MHGUXX-Relink

Runtime nativo de recompilación de **Monster Hunter** para Nintendo Switch.

La misma entrada **MHGUXX-Relink** ejecuta **Monster Hunter Generations Ultimate** (Switch 1.4.0) y **Monster Hunter XX** (Switch 1.5.1): el programa de escritorio y la app de Android muestran un selector y arrancan el runtime elegido. El código ARM de 32 bits del juego se recompila estáticamente a C; los servicios del sistema de Switch y la API gráfica NVN se reimplementan en el host con render Vulkan.

Funciona en **Windows, Linux, Android y HarmonyOS**; HarmonyOS por ahora solo ejecuta MHGU, y también se admite HarmonyOS PC (2in1 / x86_64).

> **Este proyecto no incluye archivos del juego.** Necesitas tu propia copia legal y extraer los archivos tú mismo; aquí no se explica cómo obtenerlos ni se ofrecen archivos, claves o enlaces.

Si encuentras un fallo, adjunta `log.txt` al [abrir un issue](https://github.com/MHRelink/MHGUXX-Relink/issues/new/choose). El lanzador compartido MHGU/MHXX se describe en [docs/SHARED-LAUNCHER.md](docs/SHARED-LAUNCHER.md).

## Características

<a id="juego-cruzado-con-emuladores-experimental"></a>

- **Gráficos**: resolución y supermuestreo, MSAA, FXAA, reescalado FSR 3.1, HDR, VSync, mayor distancia de dibujado, cualquier relación de aspecto panorámica y opciones de HUD para ultrapanorámicas.
- **Fotogramas**: 30–240 fps, con correcciones de fallos que el juego suele tener en emuladores a alto framerate.
- **Controles**: casi cualquier mando SDL, teclado y ratón nativos, sensores de movimiento (giroscopio), reasignación de teclas/acciones y símbolos Xbox / PlayStation / Switch / teclado.
- **Controles táctiles (Android / HarmonyOS)**: sticks en pantalla, arrastre de cámara de ángulo directo, modo pulsar/mantener por botón, botones combinados, gestos para artes y barra de objetos, fijado de monstruos, 32 juegos de iconos y editor de diseño localizado. Ver [docs/TOUCH-CONTROLS.md](docs/TOUCH-CONTROLS.md).
- **Multijugador**: hubs en línea de Comunicación local, salas con/sin mods, crossplay experimental, unión a mitad de misión (Mid-join), Late join experimental, chat de voz, compensación de latencia y servidores federados MHGF v3. Ver [docs/MIDJOIN.md](docs/MIDJOIN.md) y [docs/FEDERATION.md](docs/FEDERATION.md).
- **Guardado en la nube (MHGU CLOUD)**: copia/restauración por WebDAV de JianguoYun (Nutstore), archivos ZIP locales y conversión bidireccional de partidas MHGU ↔ 3DS MHXX. Ver [cloud/README.md](cloud/README.md).
- **Mods**: mods de datos romfs/exefs, plugins de Forge y **Runtime Mods** (Lua / WASM / nativos, con registro integrado de armas, estilos, artes, monstruos, misiones y mapas) pueden convivir. Ver [Mods](#mods).
- **Comodidades**: menú de ajustes F1 (modo streamer, paquetes de texturas HD, drivers personalizados de Android, nube), salto de cinemáticas, Discord Rich Presence, límite de FPS en segundo plano, aviso de actualizaciones y Pause/Suspend.

Comparación con el runtime MHXX incluido: [docs/XX-PORT-PARITY.md](docs/XX-PORT-PARITY.md).

## Requisitos

- **Windows**: Windows 7 de 64 bits o superior.
- **Linux**: 64 bits, glibc 2.39+ (probado en Ubuntu 24.04, Linux Mint 22, Debian 13, SteamOS 3.7, Arch, Fedora 40).
- **CPU**: compatible con SSE4.2 (Intel Core i3/i5/i7 de 1.ª generación o posterior, AMD FX/Ryzen o posterior).
- **GPU**: Vulkan 1.2, al menos 1 GB de VRAM (2016 o posterior).
- **RAM**: 4 GB.
- **Android / HarmonyOS**: ARM de 64 bits, Vulkan 1.1; Android 10+ o HarmonyOS NEXT; mando o controles táctiles.
- **Archivos del juego**: tu copia de Monster Hunter Generations Ultimate 1.4.0 (Title ID `0100770008DD8000`, build ID de `main` que empieza por `FB08F1D20FD1204F`) o Monster Hunter XX 1.5.1.

Para macOS, consulta el fork de la comunidad: [mhvuze/MHGURecomp](https://github.com/mhvuze/MHGURecomp/releases).

## Instalación

**Este repositorio solo contiene código fuente.** Las compilaciones oficiales (Windows, Linux, Android, teléfonos HarmonyOS) se distribuyen por el netdisk de la comunidad; las versiones preliminares pueden aparecer en GitHub Releases con código y artefactos (consulta los assets).

1. Descarga y descomprime una compilación (o compílala desde el código fuente).
2. Coloca las carpetas `exefs` y `romfs` extraídas de tu propio juego en `data/` (`exefs` de la actualización; `romfs` del juego base con la actualización superpuesta):

   ```
   MHGUXX-Relink/
     mhguxx-relink.exe
     mhgugame.dll
     data/
       exefs/
       romfs/
   ```

   La misma entrada también puede instalar los archivos del juego: `--install-game ...` / `--install-update ...` / `--install-keys ...` ([docs/GAME-INSTALL.md](docs/GAME-INSTALL.md)).
3. Ejecuta `mhguxx-relink.exe` (`./mhguxx-relink` en Linux). En Android instala el APK; en HarmonyOS instala el HAP.

Ubicaciones útiles:

| Elemento | Ubicación |
| --- | --- |
| Ajustes | `mhguxx-relink.ini` (se puede borrar para restablecer) |
| Partidas | `%APPDATA%\MHGUXX-Relink\save\` (Linux: `~/.local/share/MHGUXX-Relink/save/`) o la carpeta Save folder de ajustes |
| Registro | `log.txt` (adjúntalo en los informes de fallos) |
| Capturas | `shots\` (F12) |
| Mods / módulos de motor / trucos | `mods\` / `engine_modules\` / `cheats\` |

Compilación, instalación y firma para Android, HarmonyOS móvil y HarmonyOS PC: [docs/PORT-OHOS-MIGRATION.md](docs/PORT-OHOS-MIGRATION.md), [docs/PARITY-ANDROID-OHOS.md](docs/PARITY-ANDROID-OHOS.md).

## Controles y ajustes

- Los mandos funcionan al conectarlos (SDL); si hay varios, pulsa un botón del que quieras usar.
- Teclado y ratón: `WASD` mover, ratón cámara, clic izquierdo/derecho X/A, Espacio o `R`/clic central B/Y, rueda cambia objetos, `Q/E` y `Tab/T` son L/R y ZL/ZR, flechas son la cruceta.
- Teclas útiles: `F1` abre ajustes (`Plus`+`Minus` también), `F11`/`Alt+Enter` alterna ventana/pantalla completa, `F12` captura, `Pause` pausa en modo offline.
- Todos los ajustes están también en `mhguxx-relink.ini` con comentarios. Ver [docs/SETTINGS_UI.md](docs/SETTINGS_UI.md) y [docs/GAME-ACTIONS.md](docs/GAME-ACTIONS.md).

## Mods

Los mods van en `mods/` (mods de datos romfs, parches `.pchtxt`/`.ips`, módulos `subsdk` antiguos, plugins Forge `.nro`) y `runtime_mods/` (Runtime Mods, se cargan solos en todas las plataformas sin `enabled.txt`):

- **Plugins de Forge**: el cargador integrado ejecuta los `.nro` de `romfs/nativeNX/plugins/`; `Insert` abre el menú de Forge (reconfigurable en F1).
- **Runtime Mods (RM API)**: LuaJIT / Lua 5.4, WASM (WAMR) y nativos con hooks, eventos, UI/HUD, entrada, partidas, red, registro de contenido, controladores, monstruos, misiones y armas/estilos/artes personalizados. Los tres backends comparten el registro integrado y conviven con contenido antiguo de Forge/SDK.
  - Documentación: [Referencia RM API](docs/RUNTIME-MODS-API.md) · [Guía de creación](docs/RUNTIME-MODS-GUIDE.md) · [SDK y ejemplos](sdk/runtime-mod/README.md) · [Controladores de monstruos](docs/RUNTIME-MODS-MONSTERS.md)
  - Herramientas: [MHGUXX-RM-Tools](https://github.com/MHRelink/MHGUXX-RM-Tools) (plantillas, comprobaciones, empaquetado, publicación/firma y RM Workbench de escritorio)
- **Módulos de motor**: programas nativos que amplían el port (por ejemplo, un reescalador); van en `engine_modules/` y se listan en `enabled.txt`. Instala solo módulos de confianza. Ver [docs/ENGINE-MODULES.md](docs/ENGINE-MODULES.md).

Dónde conseguir y crear mods: [MHGURecomp-Mods](https://github.com/Oddity-git/MHGURecomp-mods), [MHGU GameBanana](https://gamebanana.com/mods/games/17088), [MHGU-Modding Wiki](https://github.com/RTHKKona/MHGU-Modding/wiki), [Forge](https://github.com/Fexty12573/forge).

## Compilar desde el código fuente

Necesitas Python 3.10+, Rust (`rustup target add armv7a-none-eabi`) y un compilador C/C++; en Windows usa MSYS2 UCRT64 (clang/lld/cmake, etc.); en Linux instala cabeceras/cargador de Vulkan, X11/Wayland y paquetes de desarrollo de audio. La primera compilación descarga y verifica por SHA-256 versiones fijas de SDL3, shaderc y FFmpeg.

```bash
make gen GAME=/path/to/game    # recompila el código del juego a C (generated/)
make -j4 GAME=/path/to/game    # compila en build/
```

`build/` es una carpeta ejecutable (`mhguxx-relink`, `mhgugame.dll`/`.so`, `data/` con enlaces duros). Prueba el recompilador con `make test-lift`. Dependencias y compilación/publicación en Linux/Android/HarmonyOS: [docs/WINDOWS-CI.md](docs/WINDOWS-CI.md), [docs/PORT-OHOS-MIGRATION.md](docs/PORT-OHOS-MIGRATION.md) y los scripts de cada plataforma.

## Estructura del repositorio

| Ruta | Contenido |
| --- | --- |
| `tools/` | recompilador (`lifter.py`, `neon.py`, `gen.py`, `nso.py`) y herramientas de investigación/pruebas |
| `runtime/` | host: CPU, kernel/hilos, servicios de Switch/HLE, red, NVN sobre Vulkan, ajustes, entrada, táctil, mods y panel de nube |
| `mhxx/` | runtime de MHXX dentro del lanzador compartido (de MHXXRecomp) |
| `android/`, `ohos/` | app de Android y port de HarmonyOS (OHOS), lanzadores y empaquetado |
| `server/`, `cloud/` | servidores de hub en línea (original y federado v3) y MHGU CLOUD |
| `sdk/runtime-mod/`, `docs/` | SDK/ejemplos de Runtime Mods y documentación completa ([índice](docs/README.md)) |
| `tests/`, `third_party/`, `extras/` | pruebas de host, código de terceros fijado, trucos e iconos táctiles |

## Contribuir

Se aceptan issues y pull requests: móvil, multijugador, Runtime Mods, localización y pruebas en dispositivo real. Consulta [CONTRIBUTING.md](CONTRIBUTING.md) y las tareas abiertas de la API V18 en [docs/RUNTIME-MODS-ABI-V18-HELP-WANTED.md](docs/RUNTIME-MODS-ABI-V18-HELP-WANTED.md).

## Licencia

MHGUXX-Relink (incluidos MHGU CLOUD en `cloud/` y los servidores federados en `server/federated/`) se publica bajo **Mulan Permissive Software License v2 (MulanPSL-2.0)**, ver [LICENSE](LICENSE). Es un fork de [morerokk/MHGURecomp](https://github.com/morerokk/MHGURecomp); los avisos MIT originales, licencias de terceros y atribuciones (XTH, MHXXRecomp, mhgu-mods y otros) se conservan en [THIRD_PARTY_NOTICES](THIRD_PARTY_NOTICES). Los iconos táctiles y algunos recursos extra son obras separadas bajo las licencias de sus carpetas.

## Aviso legal

Este proyecto no está afiliado ni respaldado por Capcom ni Nintendo. Monster Hunter es una marca de Capcom. El repositorio no contiene código, datos ni claves del juego; compra una copia legal para apoyar a sus desarrolladores.
