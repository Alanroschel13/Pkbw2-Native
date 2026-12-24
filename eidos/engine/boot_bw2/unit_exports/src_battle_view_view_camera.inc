#undef GFL_G3DCameraFlush
extern void bw2_backdrop_camera(const s32 eye[3], const s32 target[3]);

void eidos_bcam_flush(G3DCamera *cam)
{
    VecFx32 pos, target;
    s32 e[3], t[3];

    GFL_G3DCameraFlush(cam);
    GFL_G3DCameraGetLookatPosition(cam, &pos);
    GFL_G3DCameraGetLookatTarget(cam, &target);
    e[0] = pos.x;
    e[1] = pos.y;
    e[2] = pos.z;
    t[0] = target.x;
    t[1] = target.y;
    t[2] = target.z;
    bw2_backdrop_camera(e, t);
}
