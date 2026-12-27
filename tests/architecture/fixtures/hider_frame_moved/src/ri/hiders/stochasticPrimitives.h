// Fixture of HiderFrame_MovedNames_Fixture: a trimmed copy of the generated header (the real one is 350 KB), with the
// restored read of the depth filter that spec 063's phase 6 removed from it.
// Internally generated header file.
// Do not mess with it

#ifdef DEFINE_STOCHASTIC_SWITCH
switch ((grid->flags & RASTER_GLOBAL_MASK) | ((CRenderer::depthFilter == DEPTH_MID) << RASTER_HIGHBITS_SHIFT)) {
    case 0:
        drawQuadGridZmin(grid);
        break;
}
#endif
