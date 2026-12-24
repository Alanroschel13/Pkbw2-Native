/*
 * Before Black 2's title (overlay 162, src/demo/title/title.c): the port
 * keeps where the title's work is when it is made, for the eidos interface
 * (src_demo_title_title.inc, engine/ui/title/menu_bw2.c).
 */
#define GFL_ProcInitSubsystem eidos_title_init_subsystem
#define GFL_ProcReleaseSubsystem eidos_title_release_subsystem
