/*
 * After Black 2's name entry (overlay 280): what the eidos interface reads
 * of it (engine/ui/recipe_input_bw2.c).  The work is the game's own
 * NameEntryWork; the keys' rectangles and kinds come from the screen's own
 * layout functions, so a tap the interface makes lands on the game's key.
 */
#undef GFL_ProcInitSubsystem
#undef GFL_ProcReleaseSubsystem

void *GFL_ProcInitSubsystem(GameProc *proc, u32 size, HeapID heapId);
void GFL_ProcReleaseSubsystem(GameProc *proc);

static NameEntryWork *sEidosNameWork;

void *eidos_namein_init_subsystem(GameProc *proc, u32 size, HeapID heapId)
{
    void *w = GFL_ProcInitSubsystem(proc, size, heapId);

    if (size == sizeof(NameEntryWork)) {
        sEidosNameWork = (NameEntryWork *)w;
    }
    return w;
}

void eidos_namein_release_subsystem(GameProc *proc)
{
    sEidosNameWork = NULL;
    GFL_ProcReleaseSubsystem(proc);
}

/* The screen's work while it takes keys (0 before its first frame of input
 * and once the name is in). */
void *bw2_namein_work(void)
{
    return sEidosNameWork;
}

/* What the screen is doing: out[0] keyboard type (0 upper, 1 lower, 2
 * symbols, 3 qwerty), out[1..2] the layout's width and height, out[3] 1
 * while the keyboard slides or checks, out[4] the name's length, out[5] its
 * most, out[6] the mode (NAME_ENTRY_*), out[7] species or gender, out[8]
 * form and sex, out[9] phase (0 input, 1 the message after the name, 2 a
 * fade), out[10..11] the cursor, out[12] the QWERTY page, out[13] the
 * length still being composed, out[14] 1 when a notice waits (the prompt
 * shows the game's words then).  Returns the name's characters. */
const u16 *bw2_namein_info(const void *work, int *out)
{
    const NameEntryWork *w = (const NameEntryWork *)work;
    const Keyboard *kb;

    if (w == NULL || w->param == NULL) {
        return NULL;
    }
    kb = &w->keyboard;
    out[0] = (int)kb->type;
    out[1] = kb->layout.width;
    out[2] = kb->layout.height;
    out[3] = kb->state != KEYBOARD_STATE_INPUT || kb->sliding;
    out[4] = w->box.length;
    out[5] = w->box.maxLength;
    out[6] = (int)w->param->mode;
    out[7] = w->param->gender;
    out[8] = w->param->sexAndForm;
    if (w->task.func == NameEntryTask_Input) {
        out[9] = 0;
    } else if (w->task.func == NameEntryTask_Talk) {
        out[9] = 1;
    } else {
        out[9] = 2;
    }
    out[10] = kb->pos.x;
    out[11] = kb->pos.y;
    out[12] = (int)kb->qwertyPage;
    out[13] = w->box.pendingLength;
    out[14] = w->messagePending;
    return w->box.text;
}

/* The key at (x, y) of the layout: its kind (KEY_KIND_*; -1 none), its
 * rectangle on the lower screen in pixels and its character. */
int bw2_namein_key(const void *work, int x, int y, int *rect, u16 *ch)
{
    const NameEntryWork *w = (const NameEntryWork *)work;
    KeyPosition pos;
    KeyRect r;
    u16 c = 0;
    int kind;

    if (w == NULL || w->keyboard.layout.getKind == NULL || w->keyboard.layout.keyboard == NULL) {
        return -1;
    }
    pos.x = x;
    pos.y = y;
    if (!KeyLayout_GetRect(&w->keyboard.layout, &pos, &r)) {
        return -1;
    }
    kind = KeyLayout_GetChar((KeyLayout *)&w->keyboard.layout, &pos, &c);
    rect[0] = r.left * 8;
    rect[1] = r.top * 8;
    rect[2] = r.right * 8;
    rect[3] = r.bottom * 8;
    *ch = c;
    return kind;
}

/* The bitmap window of the screen's message ("Your name?", the notices). */
void *bw2_namein_message_window(const void *work)
{
    const NameEntryWork *w = (const NameEntryWork *)work;

    return w != NULL ? (void *)w->message.window : NULL;
}
