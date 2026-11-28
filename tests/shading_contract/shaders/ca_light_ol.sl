/* Spec 059 contract shader (tests/shading_contract, case_area_light.cpp): a light whose Cl is the constant c and whose Ol is (0.25, 0.5, 0.75).
 * The renderer scales a bound light's Cl by V / (n pdfA) and never its Ol (FR-013): the saved Ol of every pushed entry is the one the light set. */
light ca_light_ol(color c = 1)
{
    illuminate(P) {
        Cl = c;
        Ol = color(0.25, 0.5, 0.75);
    }
}
