/*
 * Before Black 2's start menu (overlay 162, src/demo/title/
 * title_start_menu.c): the port keeps where the screen's work is when the
 * screen makes it, for the eidos interface (src_demo_title_title_start_menu.inc,
 * engine/ui/title/menu_bw2.c).
 */
#define GFL_ProcInitSubsystem eidos_startmenu_init_subsystem
#define GFL_ProcReleaseSubsystem eidos_startmenu_release_subsystem
