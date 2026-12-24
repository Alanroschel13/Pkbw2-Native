#undef GFL_G3DSystemDrawObj
extern int bw2_backdrop_on(void);

void eidos_bstage_draw(G3DActor *obj, const SRTMatrix *mdlMtx)
{
    if (!bw2_backdrop_on()) {
        GFL_G3DSystemDrawObj(obj, mdlMtx);
    }
}
