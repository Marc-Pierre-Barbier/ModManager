project('mod_manager_gui', [ 'cpp' ],
	default_options : [
		'cpp_std=c++2a,c++23'
	],
)

py = import('python').find_installation()

glib2_dep = dependency('glib-2.0')
gtk4_dep = dependency('gtk4')
peel = dependency('peel', fallback: ['peel', 'peel_dep'])
libadwaita_dep = dependency('libadwaita-1')
gio_dep = dependency('gio-2.0')

peel_gen_prog = find_program('peel-gen')
peel_gtk = custom_target('peel-codegen',
  command: [
    peel_gen_prog,
    '--recursive',
    '--out-dir', '@OUTDIR@',
    'Gtk', '4.0',
    'Adw', '1',
  ],
  output: 'peel',
)


libmodmanager_proj = subproject('lib_mod_manager')
libmodmanager_dep = libmodmanager_proj.get_variable('lib_mod_manager_dep')
path_utils_proj = subproject('path_utils')
lib_path_utils_dep = path_utils_proj.get_variable('lib_path_utils_dep')

gui_sources = files(
	'src/main.cpp',
	'src/game_tab.cpp',
	'src/fomod_install.cpp',
	'src/mod_tab.cpp',
	'src/plugin_tab.cpp',
	'src/settings_tab.cpp',
)

executable(
	'modManager-gui', peel_gtk,
	sources: gui_sources,
	dependencies: [ glib2_dep, gtk4_dep, peel, libadwaita_dep, gio_dep, libmodmanager_dep, lib_path_utils_dep ],
	install : true,
)
