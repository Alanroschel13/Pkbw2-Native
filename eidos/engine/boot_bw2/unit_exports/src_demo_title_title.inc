/*
 * After Black 2's title (overlay 162): what the eidos interface reads of it
 * (engine/ui/title/menu_bw2.c), from the game's own TitleWork.
 */
#undef GFL_ProcInitSubsystem
#undef GFL_ProcReleaseSubsystem

void *GFL_ProcInitSubsystem(GameProc *proc, u32 size, HeapID heapId);
void GFL_ProcReleaseSubsystem(GameProc *proc);

static TitleWork *sEidosTitle;

void *eidos_title_init_subsystem(GameProc *proc, u32 size, HeapID heapId)
{
    void *w = GFL_ProcInitSubsystem(proc, size, heapId);

    if (size == sizeof(TitleWork)) {
        sEidosTitle = (TitleWork *)w;
    }
    return w;
}

void eidos_title_release_subsystem(GameProc *proc)
{
    sEidosTitle = NULL;
    GFL_ProcReleaseSubsystem(proc);
}

/* The title now: out[0] its state (STATE_*: 3 runs, 4 the cry after START,
 * 5..7 the fade out), out[1] its layers (LAYERS_*: 1 while the attract view
 * hides the logo), out[2] its frames.  0 while there is no title. */
int bw2_title_info(int *out)
{
    if (sEidosTitle == NULL) {
        return 0;
    }
    out[0] = sEidosTitle->state;
    out[1] = (int)sEidosTitle->layers;
    out[2] = (int)sEidosTitle->frames;
    return 1;
}
