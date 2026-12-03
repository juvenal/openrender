/* GitHub #288: every single-ray probe a shader can make: the float trace(), visibility(), the probe of occlusion(), beside the
 * bundle forms transmission() and the colour trace() (samples 3). Option "trace" "maxdepth" must limit the probes as it limits
 * the bundles; the test counts the rays traced (probe-maxdepth-scenes.cmake). */
surface probe_depth_mix()
{
    normal Nf = faceforward(normalize(N), I);
    vector R = reflect(normalize(I), Nf);
    float d = trace(P, R);
    float v = visibility(P, P + R * 1.0);
    color t = transmission(P, P + R * 1.0, "samples", 2);
    float o = occlusion(P, Nf, 2);
    color c = trace(P, R, "samples", 3);
    Ci = c * 0.5 + color(clamp(d * 0.01, 0, 0.1), v * 0.1, o * 0.1) + t * 0.1;
    Oi = Os;
}
