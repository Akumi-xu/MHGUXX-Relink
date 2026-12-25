<p align="center"><a href="FAQ.md">简体中文</a> · <a href="FAQ.en.md">English</a> · <a href="FAQ.ja.md">日本語</a> · <a href="FAQ.ko.md">한국어</a> · <b>Español</b> · <a href="FAQ.fr.md">Français</a> · <a href="FAQ.de.md">Deutsch</a> · <a href="FAQ.ru.md">Русский</a></p>

# Preguntas frecuentes

> Esta es una traducción de las [preguntas frecuentes en inglés](FAQ.en.md). Si no coinciden, prevalece la versión en inglés.

## ¿Dónde descargo las builds compiladas?

Las builds compiladas **no** se publican en este repositorio ni en GitHub Releases. Se distribuyen a través de nuestro
**netdisk** (los reenvíos del netdisk ayudan a mantener los costes de desarrollo); consulta el anuncio de la comunidad
o pide la dirección de descarga a los mantenedores. Este repositorio es solo de código: también puedes compilarlo tú
mismo (consulta la sección Compilar desde el código fuente del README).

## ¿Cómo paso mis partidas guardadas desde un emulador?

Inicia MHGUXX-Relink una vez para que se cree la carpeta de guardado. Deberías tener una carpeta de guardado en esta
ubicación:
- **Windows:** `%AppData%/MHGUXX-Relink/save/`
- **Linux:** `~/.local/share/MHGUXX-Relink/save/`
	- Si `$XDG_DATA_HOME` está definida, está en `$XDG_DATA_HOME/MHGUXX-Relink/save/`

Copia los archivos `system` y `system_backup` de tu emulador a esta carpeta.

Si quieres volver a jugar en un emulador, simplemente copia estas partidas de vuelta. Las partidas guardadas son
compatibles entre MHGUXX-Relink y los emuladores, y siempre lo serán.

## ¿Cómo me mantengo al día con las actualizaciones?

Las builds nuevas se publican en nuestro netdisk. Descarga el paquete nuevo y descomprímelo sobre los archivos
antiguos (Windows/Linux), o instala el APK nuevo encima de la app antigua (Android/teléfono HarmonyOS): las partidas,
mods, archivos del juego y ajustes se conservan. El actualizador automático de GitHub (`mhguxx-relink-updater`) no se
usa para esta distribución.

## ¿Cómo juego solo con amigos?

Pulsa F1 para abrir el menú de ajustes (o `Start`+`Select`/`+`+`-` en el mando). Ve a la pestaña `Red` y pon una
clave de emparejamiento. Asegúrate de que tú y tus amigos usáis la misma clave: funciona como una "contraseña", de modo
que solo os veréis entre vosotros.

También puedes hacer que un jugador sea el anfitrión abriendo un puerto. Mira los ajustes de Red.

## Estoy jugando la versión de Android, ¡pero no hay botones! ¿Cómo juego?

Las versiones de Android y de teléfonos HarmonyOS tienen controles táctiles en pantalla, activados por defecto: stick
de movimiento, arrastre de cámara, botones frontales y de hombro, atajos y seis botones combinados opcionales, con 32
juegos de iconos y editor de diseño. Si no los ves, comprueba que **Controles táctiles** esté activado en la pestaña
Táctil de los ajustes (botón de engranaje o F1). Un mando también funciona a la vez, y
[gu-native](https://github.com/khorne-hub/gu-native) es una alternativa. Detalles:
[docs/TOUCH-CONTROLS.md](docs/TOUCH-CONTROLS.md).

## ¿Funciona en teléfonos HarmonyOS? ¿Y en HarmonyOS PC?

**Los teléfonos HarmonyOS son compatibles** mediante el port OHOS de `ohos/`: el mismo runtime se compila como
`libmhgucore.so` (`make PLATFORM=ohos`) y lo inicia el lanzador HAP nativo de `ohos/mhgu-hap` (paquete
`com.mhgu.relink.ohos`). Los controles táctiles, los ajustes, el guardado en la nube (MHGU CLOUD: copia de seguridad y
restauración por WebDAV, conversión de partidas y aviso de subida tras guardar), los mods y el trabajo de interfaz del
lado Android se comparten o están alineados con Android. Pasos de compilación, firma e instalación y notas de dispositivo:
[docs/PORT-OHOS-MIGRATION.md](docs/PORT-OHOS-MIGRATION.md), [ohos/docs/PORT-VALIDATION.md](ohos/docs/PORT-VALIDATION.md),
[docs/PARITY-ANDROID-OHOS.md](docs/PARITY-ANDROID-OHOS.md). No se publican builds compiladas en este repositorio ni en
GitHub Releases: las builds para Windows, Linux, Android y teléfonos HarmonyOS se distribuyen mediante nuestro netdisk
(las de teléfonos HarmonyOS también se pueden compilar desde el código fuente con la cadena de herramientas OHOS), y
sigues necesitando tus propios archivos `exefs`/`romfs`. **HarmonyOS PC (2in1 / x86_64) es compatible**: `make PLATFORM=ohos-x86_64` (`ohos/ohos-x86_64.mk`), modo ventana 2in1 con teclado/ratón; los teléfonos siguen con `PLATFORM=ohos`.

## ¿Puedo jugar con amigos que usan un emulador?

Sí. Hay [juego cruzado con emuladores](README.es.md#juego-cruzado-con-emuladores-experimental) en el menú de ajustes
F1, que incluye servidores compatibles con emuladores ya integrados.

Haz que un jugador de MHGUXX-Relink aloje el tipo de servidor adecuado y únete a él desde el emulador. Para ello, el
anfitrión tendrá que abrir puertos (port forwarding) o usar una LAN virtual como Radmin o tailscale.

Evita jugar en servidores públicos de emuladores sin el permiso de quien aloja ese servidor.

### Cómo configurar Ryujinx para jugar con jugadores de MHGUXX-Relink

Ryujinx y Ryubing lo han puesto irritantemente difícil: no se puede configurar un servidor LDN desde la interfaz, hay
que ponerlo en el archivo config.json.

**Lo ideal es que el jugador de MHGUXX-Relink sea el anfitrión y siga estos pasos:**

- Averigua tu IP pública (por ejemplo, en whatismyip.com)
- Asegúrate de que el puerto predeterminado (30456) está redirigido a tu PC, tanto TCP como UDP
- Pasa esta dirección IP y el puerto a tus amigos
- Activa `RyuServe` en los ajustes de Red (menú F1)
- Crea una sala en el juego

**Los jugadores de Ryujinx tienen que seguir estos pasos:**

- Abre `%Appdata%\Ryujinx\Config.json`
- Busca la entrada `"ldn_server": ""`
- Cámbiala a `"ldn_server": "xxx.xxx.xxx.xxx:30456"`
- Busca salas en el juego: deberías poder encontrar la sala del jugador de la recomp y unirte

## ¿Puedo jugar con amigos que juegan en gu-native?

Sí, con la función de [juego cruzado con emuladores](README.es.md#juego-cruzado-con-emuladores-experimental).

Haz que un jugador de MHGUXX-Relink aloje RyuServe, y que los jugadores de gu-native se unan mediante el juego cruzado de
Ryujinx. Para ello, el anfitrión tendrá que abrir puertos (port forwarding) o usar una LAN virtual como Radmin o
tailscale.

Ahora mismo *no es posible* jugar con gu-native en el servidor LDN público predeterminado (el que no es de
emuladores): son dos proyectos distintos y la red funciona de otra manera. Por favor, no intentes poner la dirección
del servidor predeterminado de MHGUXX-Relink en gu-native, no funcionará.

## He oído que el juego da fallos a tasas de fotogramas altas. ¿Debería limitarlo a 30 FPS?

No. La recomp ya trae arreglos integrados para estos problemas de GU. Ponlo tan alto como quieras.

En emuladores, usa el mod [High FPS Fixes](https://gamebanana.com/mods/739130), que arregla los mismos problemas.

## ¿Funciona con Monster Hunter XX? / これはMHXXでも使えますか？

[Usa la MHXX Recomp en su lugar. / 代わりにMHXXRecompを使用してください。](https://github.com/SDK1175/MHXXRecomp)

## ¡Mi juego se cierra / he encontrado un error!

[Abre un issue.](https://github.com/MHRelink/MHGUXX-Relink/issues/new/choose) Asegúrate de incluir el archivo log.txt de
la carpeta del juego.

## ¿Dónde puedo pedir nuevas funciones?

[Abre un issue.](https://github.com/MHRelink/MHGUXX-Relink/issues/new/choose)

## ¿Dónde puedo encontrar mods?

- GameBanana: https://gamebanana.com/mods/games/17088
- El repositorio MHGURecomp-mods: https://github.com/Oddity-git/MHGURecomp-mods
- Discord de MHGU Mod Community: https://discord.gg/mdNPWfKBXf
- Otras fuentes en internet

Los mods que funcionan en emuladores también funcionan en MHGUXX-Relink. Lo mismo ocurre a la inversa: casi todos los mods
de MHGUXX-Relink funcionan también en emuladores.
