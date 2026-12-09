/* Spec 034 test shader (tests/networks). A node that draws: f = random() (the instance key and the determinism of a network). */
surface nw_random(output varying float f = 0)
{
    f = random();
}
