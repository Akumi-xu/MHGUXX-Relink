-- Minimal Runtime Mods example: two declarative F1 rows and two host events.
-- Install: copy this folder to build/runtime_mods/hello-f1 and add "hello-f1" to build/runtime_mods/enabled.txt.
rm.setting_bool{
    id = 'greet',
    page = 'mods',
    key = 'greet',
    label = 'Show a greeting when settings are saved',
    label_key = 'label.greet',
    help = 'The example F1 toggle; Save in F1 fires host.settings_save.',
    help_key = 'help.greet',
    default = true,
}
rm.setting_choice{
    id = 'tone',
    page = 'mods',
    key = 'tone',
    label = 'Greeting style',
    label_key = 'label.tone',
    help = 'Example choice row.',
    choices = { 'Friendly', 'Brief' },
    choice_keys = { 'choice.friendly', 'choice.brief' },
    default = 'Friendly',
}

local first_frame = true
local ev, err = rm.event('host.frame', function(e)
    if first_frame then
        first_frame = false
        rm.log('info', 'first frame received: ' .. tostring(e.name) .. ' dt=' .. tostring(e.dt))
    end
end)
if not ev then error(err) end

local sv, err2 = rm.event('host.settings_save', function(e)
    if rm.config_get_bool('greet') then
        local tone = rm.config_get_choice('tone')
        rm.notify('Hello F1', tone == 'Brief' and 'Settings saved.' or 'Hello from Runtime Mods! Settings saved.')
    end
end)
if not sv then error(err2) end

rm.log('info', 'hello-f1 loaded (api ' .. rm.api_version() .. ')')
