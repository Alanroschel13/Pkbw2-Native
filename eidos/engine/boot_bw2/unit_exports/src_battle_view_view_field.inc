#undef GFL_G3DSystemDrawObj
extern int bw2_backdrop_field(void);

void eidos_bfield_draw(G3DActor *obj, const SRTMatrix *mdlMtx)
{
    if (!bw2_backdrop_field()) {
        GFL_G3DSystemDrawObj(obj, mdlMtx);
    }
}
