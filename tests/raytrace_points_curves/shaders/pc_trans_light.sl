/* GitHub #195: a classic light whose illumination is attenuated by a transmission() probe from the receiver to the light.
 * What a flagged occluder blocks is read back through the receiver's pixel. */
light pc_trans_light(float intensity = 100; point from = point "shader" (3, 0, 2)) {
    illuminate(from) {
        color T = transmission(Ps, from);
        Cl = intensity * T / (L.L);
    }
}
