/*
 * cell_shutter_time_surface(): GitHub #107. Ci carries (time, dtime, time - shutter open) for a shutter that is neither one unit long
 * nor open at 0: `time` is shutterOpen + fraction * (shutterClose - shutterOpen), so the pixel of a plane that sweeps the shutter is
 * the time average, (open + length / 2, length, length / 2) for a shutter of the frame's (open, length).
 */
surface
cell_shutter_time_surface() {
    Ci = Os * color(time, dtime, time - 1);
    Oi = Os;
}
