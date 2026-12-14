/* Spec 052 (libRSLShade) Phase 10 probe: what the engine prints from a shader, printf() (stdout) and debug() (stderr, the text "Debug"). FR-024: none of it
 * may reach the process's stdout or stderr. printf's text carries the marker "rsls-print:" so that a test finds its record. */
surface rsls_probe_print()
{
    printf("rsls-print: u=%f\n", u);
    debug(u);
    Ci = color(u, v, 0);
    Oi = color(1, 1, 1);
}
