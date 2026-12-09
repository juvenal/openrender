/*
 * cell_probe_surface(): the surface of spec 054's cell scenes. Ci carries the surface parameters and one draw of the point's own random stream,
 * so that two renders agree bit for bit only if each point has the same sample identity, parameters and key; Oi is the surface's opacity.
 */
surface
cell_probe_surface() {
    float r = random();
    Ci = Os * color(u, v, r);
    Oi = Os;
}
