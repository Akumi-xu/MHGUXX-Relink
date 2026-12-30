# Installing game files from the existing entry

MHGUXX-Relink keeps one entry: the same `mhguxx-relink` executable that starts the game can also install the player's
own game files. No second launcher is needed.

```bash
mhguxx-relink --install-game <game.nsp|game.xci> \
              --install-update <1.4.0 update.nsp> \
              --install-keys <prod.keys> \
              [--install-patch <mod.zip>] \
              [--install-dir data] [--install-mods mods]
```

- **game**: your own copy of Monster Hunter Generations Ultimate, NSP or XCI.
- **update**: the game's 1.4.0 update NSP. The installer checks its `exefs/main` build ID
  (`FB08F1D20FD1204F`) before using it.
- **keys**: your own console's `prod.keys`.
- **patch** (optional): a mod `.zip` to unpack into `mods/` (for example a Korean patch or another mod).
- **install-dir**: where `exefs/` and `romfs/` are written; default `data`.
- **install-mods**: where the optional patch is unpacked; default `mods`.

The game and update are decrypted and merged the way the console does it: the update's ExeFS becomes the game's
ExeFS, and its RomFS patch is applied over the base RomFS. A log of what was found and written goes to `install.log`
in the current folder. The command returns 0 when it succeeds; on failure it returns 1 and prints the reason.

This is the same installer code as MHXXRecomp's launcher (`tools/launcher/nxinstall.cpp`), adapted to GU's 1.4.0
update and build ID. It only handles files you supply yourself; no game files, keys or tickets are included.
