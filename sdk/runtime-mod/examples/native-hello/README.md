# native-hello（B 层桌面原生示例）

```sh
cd sdk/runtime-mod/examples/native-hello
cc -O2 -fPIC -shared -I../../../../runtime native.c -o native-hello.so
mkdir -p ../../../../build/runtime_mods
cp -r . ../../../../build/runtime_mods/native-hello
printf 'native-hello\n' > ../../../../build/runtime_mods/enabled.txt
cd ../../../../build && ./mhguxx-relink
```

- 需要 `kind=native` + `native = native-hello.so`（Windows 用 `.dll`；`RM_NATIVE_DESKTOP` 仅桌面）。
- 在 F1 的 Mods 页末尾出现 `Native Hello` 标题行 + `Native hello enabled` 开关；`game.hit` BEFORE 钩子和 `host.frame` 事件由 C 回调直接注册。
- ABI 见 [`runtime/mod_native.h`](../../../../runtime/mod_native.h)；与 Lua 模组共用依赖/版本/加载顺序/F1/配置/事件/托管钩子。
- 信任模型：原生代码无沙箱、无权限门槛；启用即信任（崩溃会带走游戏进程，与 MC Java 模组类似）。
