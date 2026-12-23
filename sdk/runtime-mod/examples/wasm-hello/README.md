# wasm-hello（C-WASM 示例，Phase 2 MVP）

```sh
cd sdk/runtime-mod/examples/wasm-hello
clang --target=wasm32 -O2 -nostdlib -I../../wasm -Wl,--no-entry \
  -Wl,--export=rmod_init -Wl,--export=on_hit -Wl,--export=on_frame main.c -o wasm-hello.wasm
mkdir -p ../../../../build/runtime_mods/wasm-hello
cp mod.ini main.c wasm-hello.wasm ../../../../build/runtime_mods/wasm-hello/
printf 'wasm-hello\n' > ../../../../build/runtime_mods/enabled.txt
cd ../../../../build && ./mhguxx-relink
```

- 需要 Linux 桌面构建（WAMR 2.3.0，当前 `kind=wasm` MVP 用解释器；fast-jit 代码已链接，重实例化问题见 Phase 2 文档）；Android/OHOS/Windows 暂返回 “WASM backend not built”。
- ABI 见 [`../../wasm/rmod_wasm.h`](../../wasm/rmod_wasm.h)：import 模块 `rm`（log/notify/setting_bool/int/config_get_bool/int/hook_add/event_add/call_*/mod_loaded/point_addr）；导出 `rmod_init() -> i32`、hook `fn(i32 call_id)`、event `fn(i32 kind)`（1=host.frame，2=host.settings_save）。
- 当前 MVP 限制：F1 bool/int（无 choice/text/float/action）、无 patches/guest_call/scan/bytes、无 hook_remove/event_remove、无 fast-jit 默认；依赖/F1/钩子/事件/冲突/错误隔离与 Lua/native 共用。
