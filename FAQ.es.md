<p align="center"><a href="FAQ.md">English</a> · <b>Español</b> · <a href="FAQ.zh-CN.md">简体中文</a> · <a href="FAQ.ko.md">한국어</a></p>

# Preguntas frecuentes

> Esta es una traducción de las [preguntas frecuentes en inglés](FAQ.md). Si no coinciden, manda la versión en inglés.

## ¿Cómo paso mis partidas guardadas desde un emulador?

Inicia MHGUXX-Relink una vez para que se cree la carpeta de guardado. Deberías tener una carpeta de guardado en esta
ubicación:
- **Windows:** `%AppData%/MHGUXX-Relink/save/`
- **Linux:** `~/.local/share/MHGUXX-Relink/save/`
	- Si `$XDG_DATA_HOME` está definida, está en `$XDG_DATA_HOME/MHGUXX-Relink/save/`

Copia los archivos `system` y `system_backup` de tu emulador a esta carpeta.

Si quieres volver a jugar en un emulador, simplemente copia estas partidas de vuelta. Las partidas guardadas son
compatibles entre MHGUXX-Relink y los emuladores, y siempre lo serán.

## ¿Cómo actualizo desde la antigua app de Android?

El paquete de Android cambió de `io.github.morerokk.mhgurecomp` a `io.github.morerokk.mhguxxrelink`, así que
MHGUXX-Relink es una app aparte y no se instala encima de la antigua (la antigua queda al lado).

- Si la antigua app usaba una **carpeta de archivos** elegida (pestaña Android), instala la nueva y elige la misma
  carpeta: las partidas, mods y ajustes siguen ahí, y el antiguo `mhgurecomp.ini` pasa a `mhguxx-relink.ini` al
  primer arranque.
- Si la antigua usaba su propia carpeta de app, copia `save`, `mods`, `cheats`, `shots`, `bonus` y `mhgurecomp.ini`
  de `Android/data/io.github.morerokk.mhgurecomp/files/` a la carpeta de la nueva app
  (`Android/data/io.github.morerokk.mhguxxrelink/files/`) o a una carpeta compartida elegida, y luego inicia la
  nueva app. Usa adb o la exportación/importación de la antigua app; Android 11+ oculta `Android/data` a los gestores
  de archivos.
- Las credenciales de la nube son por app: inicia sesión otra vez en la nueva. Después puedes desinstalar la antigua.

En Windows/Linux, la antigua carpeta de datos `MHGURecomp` y `mhgurecomp.ini` se migran solos en el primer arranque.

## ¿Cómo me mantengo al día con las actualizaciones?

Puedes iniciar el juego con `mhguxx-relink-updater.exe` en Windows (o simplemente `mhguxx-relink-updater` en Linux). Si hay
una actualización disponible, el juego se actualizará; si no, se iniciará automáticamente. Puedes usarlo como acceso
directo principal para iniciar el juego, o simplemente ejecutarlo de vez en cuando.

El actualizador funciona por completo con mando, así que, por ejemplo, puedes ponerlo como forma predeterminada de
iniciar el juego en Steam Deck.

En Android, para actualizar tendrás que descargar el APK más reciente e instalarlo.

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
`com.mhgu.relink.ohos`). Los controles táctiles, ajustes, guardado en la nube, mods y el trabajo de interfaz del port
Android se comparten o están alineados. Pasos de compilación, firma e instalación y notas de dispositivo:
[docs/PORT-OHOS-MIGRATION.md](docs/PORT-OHOS-MIGRATION.md), [ohos/docs/PORT-VALIDATION.md](ohos/docs/PORT-VALIDATION.md),
[docs/PARITY-ANDROID-OHOS.md](docs/PARITY-ANDROID-OHOS.md). Las descargas de Releases incluyen por ahora Windows, Linux
y Android; las builds para teléfonos HarmonyOS se compilan desde el código fuente con la cadena de herramientas OHOS, y
sigues necesitando tus propios archivos `exefs`/`romfs`. **HarmonyOS PC está en investigación y todavía no es
compatible.**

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
