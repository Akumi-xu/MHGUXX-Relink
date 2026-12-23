-- Example dependent mod: the host loads dep-lib first because of [dependencies] (and enabled.txt lists it).
if not rm.mod_loaded('dep-lib') then
    error('dep-lib is required but was not loaded')
end
local v = rm.mod_version('dep-lib')
if not v then error('dep-lib has no version?') end
rm.log('info', 'dep-user sees dep-lib ' .. v)
rm.setting_bool{ id = 'user_enabled', label = 'Example dependent enabled', default = true }
