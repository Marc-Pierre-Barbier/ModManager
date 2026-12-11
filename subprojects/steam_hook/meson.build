project('steam_hook', [ 'cpp' ],
	default_options : [
		'cpp_std=c++23'
	],
)

libmodmanager_proj = subproject('lib_mod_manager')
lib_mod_manager_dep = libmodmanager_proj.get_variable('lib_mod_manager_dep')
glib2_dep = libmodmanager_proj.get_variable('glib2_dep')

hook_sources = files(
	'src/main.cpp'
)

executable(
	'modmanager_steamhook',
	sources: hook_sources,
	dependencies: [ lib_mod_manager_dep, glib2_dep ],
	install : true
)
