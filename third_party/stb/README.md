# stb_image (v2.34)

Single-header image decoder by Sean Barrett / stb contributors: public domain (or MIT, at your option).
Vendored for Runtime Mods assets (`rm.asset_image` / `ui_texture_file`): PNG/JPEG/BMP/GIF/PSD/TGA/HDR → RGBA8.
Only `STB_IMAGE_IMPLEMENTATION` is compiled, in `runtime/runtime_mod_ui.c`; stb's static helpers stay private.
