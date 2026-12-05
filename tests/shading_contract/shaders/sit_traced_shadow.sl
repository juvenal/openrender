/* Spec 060 (GitHub #148) nested-call shader (tests/shading_contract). The twin of sit_transmit for a traced shadow(): it runs on a shadow hit
 * (transmissionhitmode "shader") and calls a traced shadow() inside illuminance, which traces a transmission ray of its own from inside the outer
 * call's shading. It prints a marker line with the ray depth every time it runs, so the test can see that it ran on the hit. */
surface sit_traced_shadow()
{
    float s = 0;
    printf("SITMARK %f\n", raydepth());
    illuminance(P) {
        s += shadow("raytrace", P);
    }
    Ci = color(s, 0, 0);
    Oi = 1;
}
