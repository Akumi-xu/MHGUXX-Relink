local mhgu = assert(load(rm.asset_read('lib/mhgu.lua')))()
mhgu.style("onhitreal:valor", {name="OnHit Real", base="guild", apply=false, kinds={14},
  on_damage=function(ctx, call)
    local raw = rm.call_arg(call, 2)
    local nv = math.max(1, math.floor(raw / 2))
    rm.call_set_arg(call, 2, nv)
    rm.log("info", string.format("onhitreal: on_damage raw=%s -> %d part=%s kind=%s", tostring(raw), nv, tostring(rm.call_arg(call, 1)), tostring(rm.call_arg(call, 3))))
  end,
  on_hit=function(ctx, call)
    rm.log("info", string.format("onhitreal: on_hit result=%s", tostring(rm.call_result(call))))
  end,
  on_settle=function(ctx, call)
    local hc = rm.hit_context and rm.hit_context(call) or nil
    rm.log("info", string.format("onhitreal: on_settle hp_before=%s hp_after=%s loss=%s", tostring(hc and hc.hp_before), tostring(hc and hc.hp_after), tostring(hc and hc.hp_loss)))
  end})
mhgu.weapon("onhitreal:blade", {name="OnHit Real Blade", class="ls", base_id=0x67, data_id=0x7f31, icon="icon", style="onhitreal:valor", obtain={box={level=3}}})
mhgu.finalize()
