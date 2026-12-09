/* Spec 059 probe light for the volume scenes: a distant (solar) light whose Cl is the constant c. A light's L on an illuminance pass is the
 * saved -normalize(L) of its solar block (a unit vector), so a volume that sums Cl * length(L) adds exactly c per light that ran. The
 * light carries an optional category given in the RIB, as lightcategory_light does. */
light lg_light_solar_cl(float c = 1; string __category = "")
{
    solar(vector(0, 0, 1), 0) {
        Cl = color(c, c, c);
    }
}
