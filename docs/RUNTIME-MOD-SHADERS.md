# Runtime Mods shader stages

A loaded Runtime Mod can supply Vulkan GLSL for the game's vertex, fragment and compute stages. It works with the existing Lua, WASM and native kinds. The shader source is independent of the mod entry language and platform architecture.

## Find a stage

1. Run the Vulkan backend with `MHGU_SAVE_GLSL=1`. The game writes its translated GLSL under `build/glsl/` in the run directory. Filenames such as `0123456789abcdef.frag.fs.glsl` use a shader ID derived from the game's shader binary. The original address-based files are also available for debugger users.
2. At the scene of interest, send `dump` with `MHGU_CONTROL`. The pass log gives the vertex and fragment IDs as `shader-id VERTEX/FRAGMENT`. A pass can contain more than one program. The log reports its last draw. Inspect the generated source for attributes, varyings, outputs and bound resources.
3. Choose the stage and one mode. Example layout:

```text
runtime_mods/scene-color/
  mod.ini
  main.lua
  shaders/
    0123456789abcdef.frag.after.glsl
```

Replace the example ID with the ID from your run. A shader ID follows the bytecode, so a different GU shader build can require different files. Several draws and fixed-function state variants can share an ID.

## Add or replace logic

The file defines `void relink_shader()`. Relink makes the stock code available as `relink_stock_main()` and preserves access to its declarations. Write GLSL functions and expressions using the compiled stage's interface.

```glsl
// For a fragment stage that exports a float vec4 at location 0.
void relink_shader() {
    c0.rgb = mix(c0.rgb, vec3(c0.g, c0.b, c0.r), 0.2);
}
```

| Mode suffix | Entry point behavior |
| --- | --- |
| `.vert.after.glsl`, `.frag.after.glsl`, `.comp.after.glsl` | Runs the original stage first, then calls `relink_shader()`. Fragment discard terminates the invocation. |
| `.vert.replace.glsl`, `.frag.replace.glsl`, `.comp.replace.glsl` | Runs `relink_shader()` as the stage entry. It can call `relink_stock_main()` itself. Set the outputs used by the pass, including position or alpha where applicable. |

Do not repeat `#version` or add another `main`. The edited entry runs before Relink's HDR output wrapper. Preserve the stock varying and output contract and use the stock descriptors. A compute replacement works with the game's dispatched workgroup and existing resources. A vertex replacement that changes motion uses Relink's camera motion fallback for FSR capture.

You can sample a cubemap that the selected shader already receives. Providing a new texture binding, allocating a render target, and scheduling a separate pass are outside this stage API. See the binding layout in `runtime/nvn/maxwell/shader.h`.

## Loading and recovery

- Shader files are read from successfully initialized Runtime Mods in resolved mod load order at launch. Restart to reload changes. If multiple mods target the same stage, the later mod wins. Within a single mod `replace` takes precedence over `after`.
- The renderer attempts the modified source for every matched stage variant. If compilation or the descriptor binding check fails it logs the rule and uses the stock stage. Translation metadata, layout semantics, and resource ownership stay with the game.
- The cached translated program source stays reusable between mods. The shader compiler caches compiled code using its final source, so the edited and stock shaders use different cache entries. Existing address-based development overrides retain priority for fragment shaders on the draws they match.
- To troubleshoot an effect, compare the same scene with the rule on and off, look for `[shader-mod] … applied`, and verify all draw variants that share the ID. Test resolution, alpha-tested materials, HDR and the particular graphics backends you intend to support.
