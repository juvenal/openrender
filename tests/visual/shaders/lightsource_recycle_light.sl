/* GitHub #326: a distant light with a float parameter k, which the receiver reads with lightsource(), and a colour c the light
 * emits, which the receiver reads as Cl. The two come from different places (k from the entry's light instance, Cl from the
 * entry's saved state), so a mismatch between them shows which light an entry names. */
light lightsource_recycle_light(float k = 1; float c = 1)
{
    solar(vector(0, 0, 1), 0) Cl = color(c, c, c);
}
