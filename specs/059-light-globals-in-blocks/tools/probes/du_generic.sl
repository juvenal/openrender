/* spec 059 T020 probe: the generic shader type has no keyword in the grammar (rslo.l), so no shader
 * can be written for it; this file is expected NOT to compile. */
generic du_generic()
{
    float px = comp(P, 0);
    float d = Du(px);
}
