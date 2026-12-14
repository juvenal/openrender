/**
 * lt_receiver(): surface shader (spec 041, tasks.md T020)
 *
 * A surface whose only job is to be shaded. It runs no illuminance, so under Option "shade" "closuremode" "closures" nothing but
 * the consumer sees its shading points.
 */

surface
lt_receiver() {
    Oi = Os;
    Ci = Oi * Cs;
}
