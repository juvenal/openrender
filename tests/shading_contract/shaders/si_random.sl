/* GitHub #362 contract-test shader (tests/shading_contract): three random() draws at three call sites, written to Ci unchanged. */
surface si_random()
{
    float a = random();
    float b = random();
    float c = random();
    Ci = color(a, b, c);
    Oi = 1;
}
