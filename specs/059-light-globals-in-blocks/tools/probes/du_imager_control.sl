/* spec 059 T020 control: the same imager writing the pixel's own P, to show the imager runs and what the
 * varying input of du_imager.sl is (red = P.x, green = P.y, blue = 1). */
imager du_imager_control()
{
    Ci = color(comp(P, 0), comp(P, 1), 1);
    Oi = 1;
    alpha = 1;
}
