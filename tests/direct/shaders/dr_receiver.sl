/**
 * dr_receiver(): surface shader (spec 042, tasks.md T021)
 *
 * A surface whose only job is to be shaded. It runs no illuminance, so nothing but a consumer sees its shading points.
 */

surface
dr_receiver() {
    Oi = Os;
    Ci = Oi * Cs;
}
