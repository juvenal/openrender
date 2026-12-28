/* Spec 044, Phase 6 (Rsl2_IncludeStruct): the header of include_struct.sl2. Its struct has a member with no default on line 5: the error is reported at
 * this file and this line, not at the line of the #include in the shader. */
struct Hdr {
    float a = 1;
    float b;
};
