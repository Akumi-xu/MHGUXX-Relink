-- Example library mod: other mods can require it and query its version.
rm.setting_bool{ id = 'lib_verbose', label = 'Example library verbose logging', default = false }
rm.log('info', 'dep-lib 2.1.0 loaded')
