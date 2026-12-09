/* Spec 034 test shader (tests/networks). A node with two varying inputs: f = x + y (the diamond and order assembly tests). */
surface nw_add(varying float x = 0; varying float y = 0; output varying float f = 0)
{
    f = x + y;
}
