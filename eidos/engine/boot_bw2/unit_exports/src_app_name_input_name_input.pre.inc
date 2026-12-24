/*
 * Before Black 2's name entry (overlay 280, src/app/name_input/name_input.c):
 * the screen makes and frees its work with these two, and any of the
 * game's process managers runs it (the intro's, a nickname's, the Box's),
 * so the port keeps where the work is for the eidos interface
 * (src_app_name_input_name_input.inc, engine/ui/recipe_input_bw2.c).
 */
#define GFL_ProcInitSubsystem eidos_namein_init_subsystem
#define GFL_ProcReleaseSubsystem eidos_namein_release_subsystem
