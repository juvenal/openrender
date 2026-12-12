/*
 * first_scene.c: one lit sphere through the C RenderMan Interface.
 *
 *   first_scene               render in this process (writes first_scene.tif)
 *   first_scene scene.rib     write the scene as RIB instead of rendering it
 *   first_scene "|orender"    write RIB into a pipe to another program
 *
 * The same scene is written by first_scene.py and first_scene.lua.
 */
#include <ri.h>

int main(int argc, char *argv[]) {
    /* RI_NULL renders in this process; any other name is a RIB file, or a pipe when it starts with '|' */
    RiBegin(argc > 1 ? argv[1] : RI_NULL);

    RiDisplay("first_scene.tif", RI_FILE, RI_RGBA, RI_NULL);
    RiFormat(320, 240, 1.0f);
    RtFloat fov = 30.0f;
    RiProjection(RI_PERSPECTIVE, RI_FOV, &fov, RI_NULL);
    RiTranslate(0.0f, 0.0f, 5.0f);

    RiWorldBegin();
    RtFloat ambient = 0.1f;
    RiLightSource(RI_AMBIENTLIGHT, RI_INTENSITY, &ambient, RI_NULL);
    RtFloat intensity = 1.0f;
    RiLightSource(RI_DISTANTLIGHT, RI_INTENSITY, &intensity, RI_NULL);

    RiAttributeBegin();
    RtColor orange = {1.0f, 0.3f, 0.1f};
    RiColor(orange);
    RtFloat ks = 0.6f;
    RiSurface(RI_PLASTIC, RI_KS, &ks, RI_NULL);
    RiSphere(1.0f, -1.0f, 1.0f, 360.0f, RI_NULL);
    RiAttributeEnd();
    RiWorldEnd();

    RiEnd();
    return 0;
}
