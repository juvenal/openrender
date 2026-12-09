/* GitHub #119: a perfect mirror, so that an implicit surface is reached by a secondary ray (depth 1). */
surface implicit_hit_mirror()
{
    Ci = trace(P, reflect(normalize(I), normalize(N)));
    Oi = 1;
}
