#undef MultiCellSpriteSystem_Draw
/* struct MultiCellSprite is private to src/pml/pml_multi_cell_sprite.c (in
 * the base, not an overlay): its fields by their offsets, as Black's
 * (sdk/battle_view.c MCSSW_*): imageProxy 0x9C (its 3D main VRAM address
 * first), plttProxy 0xC0 (vramLocation at +8), pos 0xE0, positionOffset
 * 0x11C */
static int eidos_mcss_info(const MultiCellSprite *m, s32 pos[3], u32 key[2])
{
    const u8 *b = (const u8 *)m;
    int k;

    if (b == NULL) {
        return 0;
    }
    for (k = 0; k < 3; k++) {
        pos[k] = *(const s32 *)(b + 0xE0 + 4 * k) + *(const s32 *)(b + 0x11C + 4 * k);
    }
    key[0] = *(const u32 *)(b + 0x9C);
    key[1] = *(const u32 *)(b + 0xC8);
    return 1;
}
extern void bw2_backdrop_sprites(int n, const s32 (*pos)[3], const u32 (*key)[2], const int *slot);

void eidos_bmcss_draw(BattleViewMultiCellSprite *work, MultiCellSpriteSystem *sys)
{
    s32 pos[BATTLE_VIEW_MULTI_CELL_SPRITE_POSITION_MAX][3];
    u32 key[BATTLE_VIEW_MULTI_CELL_SPRITE_POSITION_MAX][2];
    int slot[BATTLE_VIEW_MULTI_CELL_SPRITE_POSITION_MAX];
    int i, n = 0;

    for (i = 0; i < BATTLE_VIEW_MULTI_CELL_SPRITE_POSITION_MAX; i++) {
        const BattleViewMultiCellSpriteEntry *e = &work->entries[i];

        if (e->multiCellSprite != NULL && e->pos >= 0 && e->pos <= 13 &&
            eidos_mcss_info(e->multiCellSprite, pos[n], key[n])) {
            slot[n++] = e->pos;
        }
    }
    bw2_backdrop_sprites(n, (const s32 (*)[3])pos, (const u32 (*)[2])key, slot);
    MultiCellSpriteSystem_Draw(sys);
}
