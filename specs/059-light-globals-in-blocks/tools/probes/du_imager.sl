/* spec 059 T020 probe: does Du/Dv/Deriv of a varying value have a defined value in an imager shader?
 * Red = Du(x), green = Dv(y), blue = Deriv(x, x) where x, y are the pixel's own P components
 * (P steps by 1 per pixel along x in the imager, see src/ri/render/imager.cpp). */
imager du_imager()
{
    float px = comp(P, 0);
    float py = comp(P, 1);
    Ci = color(Du(px), Dv(py), Deriv(px, px));
    Oi = 1;
    alpha = 1;
}
