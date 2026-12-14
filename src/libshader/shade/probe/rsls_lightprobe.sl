/*
 * rsls_lightprobe: the surface libRSLShade runs a single light through when a light is evaluated alone (spec 052, research R14, task T125).
 * It is not a shipped shader: it is compiled by oshader at build time, embedded in the library as bytes and bound for the one evaluation; it is not
 * under shaders/ or tests/shaders/probes/, so the 138-shader counts do not move. The engine's own light path runs the light (illuminance is the only
 * thing that does), and the probe stores what the loop saw into output parameters, which the library reads back:
 *
 *   ran        1 at a point where the light ran its illuminate or solar block for the point (the loop body ran)
 *   outCl      the light's Cl at that point
 *   outOl      the light's Ol at that point
 *   outL       -L: from the light toward the point, as the light shader leaves L (inside illuminance L points from the point to the light)
 *   outAmbient ambient(): what a light with no illuminate block (an ambient light) contributes
 *
 * The per-kind rule the library applies, point by point: where `ran` is set, L = outL, Cl = outCl and Ol = outOl; where it is not (an ambient light, or
 * a point outside a spot's cone), L = 0, Cl = outAmbient and Ol = (1, 1, 1), the opacity a light has when its shader never sets it.
 */
surface rsls_lightprobe(output varying float ran = 0;
                        output varying color outCl = 0;
                        output varying color outOl = 0;
                        output varying vector outL = 0;
                        output varying color outAmbient = 0)
{
    outAmbient = ambient();
    illuminance(P) {
        ran = 1;
        outCl = Cl;
        outOl = Ol;
        outL = -L;
    }
    Ci = color(0, 0, 0);
    Oi = color(1, 1, 1);
}
