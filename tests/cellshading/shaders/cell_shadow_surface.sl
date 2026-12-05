/* Spec 060 (US5, FR-023): a surface that calls the traced shadow() inside illuminance and nothing else: a still, open-shutter frame it is bound in stays static for shading. */
surface cell_shadow_surface()
{
    float s = 0;
    illuminance(P) {
        s += shadow("raytrace", P);
    }
    Ci = Os * color(s, u, v);
    Oi = Os;
}
