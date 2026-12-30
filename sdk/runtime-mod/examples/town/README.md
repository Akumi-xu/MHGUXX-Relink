# Azure Terrace · 离线测试村庄

这个 [Native 示例](main.c) 注册一个可进入、可离开的独立逻辑槽位。它复用贝鲁纳村的场景类型、布局、碰撞、NPC 和任务规则，使用私有的村庄包及蓝金色室外材质。原版贝鲁纳和随从广场保持可用。示例不会增加原版场景枚举、世界地图图标或存档字段。

This [native example](main.c) registers a separate, visitable **offline town slot**. It uses Bherna's scene class, layout, collision, NPCs and quest rules with private archives and a blue and gold outdoor palette. Retail Bherna and Palico Ranch remain accessible. The example leaves the retail scene enum, world map icons and save format intact.

## 本地构建 / Build locally

使用本分支构建的 GU 1.4.0 客户端、独立数据目录和测试存档。在仓库根目录运行以下命令。`DATA` 指向测试数据根目录，`NATIVE_NX` 指向自己提供的 `romfs/nativeNX`。生成器使用 Python 3 标准库，遇到已存在的 `AzureTerrace` 目录会停止。生成的资源仅限本地使用，请勿提交或分发。

Use a GU 1.4.0 build with this API, a separate data root and a test save. Run from the repository root. Set `DATA` to the test data root and `NATIVE_NX` to your own `romfs/nativeNX`. The Python 3 generator uses the standard library and refuses to replace an existing `AzureTerrace` folder. Keep the generated game files local.

```sh
example=sdk/runtime-mod/examples/town
mod="$DATA/runtime_mods/relink-town-demo"
python3 "$example/make_terrace.py" "$NATIVE_NX" "$DATA/mods"
mkdir -p "$mod"
cp "$example/mod.ini" "$mod/"

# Windows x86-64, MSYS2 UCRT64
gcc -std=c11 -O2 -shared -static-libgcc -Iruntime "$example/main.c" -o "$mod/terrace.dll"

# Android ARM64, NDK clang
"$NDK_BIN/clang" --target=aarch64-linux-android26 -std=c11 -Oz -shared -fPIC \
    -fvisibility=hidden -Wl,-z,max-page-size=16384 -Wl,--no-undefined \
    -Iruntime "$example/main.c" -ldl -o "$mod/libterrace.so"
```

分别把 `AzureTerrace` 和 `relink-town-demo` 加到 `mods/enabled.txt` 和 `runtime_mods/enabled.txt`，保留原有行。完全重启后确认注册成功。在离线室外且未接任务时打开 **F1 → Mods → Runtime-Mod → Azure Terrace → Settings**。依次选择 **Azure Terrace → Palico Ranch → Azure Terrace → Bherna Village**，每次等场景加载并可走动。**Log location** 记录当前位置。也可以从测试村庄用原版世界地图回贝鲁纳或去随从广场。停用时关闭这两个条目并重启。

Append `AzureTerrace` to `mods/enabled.txt` and `relink-town-demo` to `runtime_mods/enabled.txt`. Preserve existing lines. Restart and check for successful registration. Outdoors and offline with no quest posted, open **F1 → Mods → Runtime-Mod → Azure Terrace → Settings**. Select **Azure Terrace → Palico Ranch → Azure Terrace → Bherna Village**, waiting for walking control after each move. **Log location** prints the current location. The stock world map also takes you from the terrace to Bherna or the ranch. Disable both entries and restart to remove the example.

## 接口 / API

```json
{"towns":[{"key":"terrace","name":"Azure Terrace","carrier":1}]}
```

- 通过现有 [`register_content`](../../../../docs/RUNTIME-MODS-API.md#538-relink-内置原生内容注册lua--native--wasm) 在初始化时提交。入队成功后仍需等待宿主完成检查。`key` 仅限 `[a-z0-9_-]`，1～31 字节。`name` 是非空 UTF-8，最多 79 字节，不能包含控制字符。`carrier` 允许 1～4。完整键由宿主用实际模组 ID 拼成 `mod_id/key`。批次内和已注册的重复键都会被拒绝。
- 资源目录为 `romfs/nativeNX/arc/rtown/<mod_id>/<key>/`。必须提供 `v.arc` 和 `a00.arc`。可选 `"npc":true` 还需要 `npc.arc`，只替换对应 NPC 资源包。注册时检查文件存在，作者须保证内容适配载体。只有切村提交后才切换资源目录，离开后恢复原版。自宅仍属于原版。
- 用 [`rm_native_lookup`](../../../../runtime/mod_native_lookup.h) 检查两个独立导出。缺少接口时跳过示例。通过游戏线程（如 `host.frame`）调用 [V1 接口](../../../../runtime/mod_native_content.h)，调用前把 `RmTownV1.size` 设为结构体大小。`rm_native_town_query_v1(api, index, &row)` 用 0 查询当前可走动的地点，用 1 到 N 枚举已注册村庄。原版位置的 `slot` 为 0，`key` 和 `name` 为空。`retail` 和 `area` 是原版地点和子区域编号。`generation` 是本次运行中的场景切换计数。跨启动只保存完整键。
- `rm_native_town_request_v1(api, slot, 0)` 请求自定义地点，`(api, 0, retail)` 请求原版 1～5，其中 1 为贝鲁纳，5 为随从广场。返回 0 表示已排队。抵达以查询结果为准。无效、同地点、忙碌、室内、已接任务或联机时请求返回 -1。查询不可用也返回 -1。原版已经发起的移动优先。

Submit `towns` at initialization via the existing [content queue](../../../../docs/RUNTIME-MODS-API.md#538-relink-内置原生内容注册lua--native--wasm). Successful submission precedes host validation. A `key` is 1–31 bytes of `[a-z0-9_-]`, `name` is nonblank UTF-8 up to 79 bytes without control characters, and `carrier` is 1–4. The host qualifies each key with the submitting mod's actual ID. Duplicate `mod_id/key` entries within or across batches fail validation.

Provide `v.arc` and `a00.arc` under `romfs/nativeNX/arc/rtown/<mod_id>/<key>/`. Optional `"npc":true` also requires `npc.arc` and redirects the matching NPC archive only. Registration checks presence. Authors are responsible for carrier-compatible contents. The route changes at move commit and clears on departure. Houses remain retail locations.

Resolve both optional [V1 exports](../../../../runtime/mod_native_content.h) with [`rm_native_lookup`](../../../../runtime/mod_native_lookup.h). Skip the demo when either is missing. Call on the game thread, e.g. `host.frame`. Set `RmTownV1.size` to the structure size before `rm_native_town_query_v1(api, index, &row)`. Index 0 reads the current walkable location. Indices 1 through N enumerate registered towns. Retail locations have slot 0 and empty strings. `retail` and `area` are the stock location and subarea. `generation` counts scene transitions in this session. Persist only the full key across launches.

`rm_native_town_request_v1(api, slot, 0)` queues a custom destination. Use `(api, 0, retail)` for stock IDs 1–5, including Bherna (1) and the ranch (5). Zero means queued. Confirm arrival by querying again. Invalid, repeated, busy, indoor, posted-quest or online requests return -1, as do unavailable queries. A pending stock move takes priority.
