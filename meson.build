project('ModManager', version : '0.1',
	meson_version: '>=1.3.0')

if get_option('use_sanitizers')
	add_global_arguments('-fno-omit-frame-pointer', language: 'cpp')
	add_global_arguments('-fno-optimize-sibling-calls', language: 'cpp')
	add_global_arguments('-fsanitize=address', language: 'cpp')
	add_global_link_arguments('-fsanitize=address', language: 'cpp')
endif

subproject('path_utils')
subproject('lib_mod_manager')
subproject('mod_manager_gui')
subproject('steam_hook')
subproject('modfs')

