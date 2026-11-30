#!/bin/bash
# T047a mutation and empty-input runs (macOS or Linux): scratch archives, the checks themselves untouched
WT="$1"; M="$2"; NM=nm
mkdir -p "$M"; cd "$M" || exit 2
B="$WT/build"
INTERNAL="$B/src/libshader/compiler/libRSLCompile_internal.a"
SHARED=$(ls "$B"/src/libshader/compiler/libRSLCompile.1.0.0.dylib "$B"/src/libshader/compiler/libRSLCompile.so.1.0.0 2>/dev/null | head -1)
COMMON=$(ls "$B"/src/common/libRIBCommon.1.0.0.dylib "$B"/src/common/libRIBCommon.so.1.0.0 2>/dev/null | head -1)
SHADEOP=$(ls "$B"/src/shadeop/libRIBShadeop.1.0.0.dylib "$B"/src/shadeop/libRIBShadeop.so.1.0.0 2>/dev/null | head -1)
RENDER=$(ls "$B"/src/ri/libRIBRender.1.0.0.dylib "$B"/src/ri/libRIBRender.so.1.0.0 2>/dev/null | head -1)
cat > dso.c <<'C'
__attribute__((visibility("hidden"))) int dsoParse(void) { return 1; }
__attribute__((visibility("hidden"))) int parseShadeopDeclaration(void) { return 1; }
C
cat > cpv.c <<'C'
__attribute__((visibility("hidden"))) int checkPluginVersion(void) { return 1; }
C
cat > owned.c <<'C'
__attribute__((visibility("hidden"))) float RiBezierBasis[4] = {0, 0, 0, 0};
C
cat > none.c <<'C'
static int local_only = 1;
C
for n in dso cpv owned none; do cc -c -O0 $n.c -o $n.o && ar rcs $n.a $n.o; done
echo "scratch archives: $(nm -gUm dso.a 2>/dev/null | grep -c 'external') visible-or-hidden symbols in dso.a; none.a: '$(nm -g none.a 2>&1 | tr -d '\n')'"
CK="$WT/tests/plugins/checks"
run() { echo "-- $1"; shift; "$@" 2>&1 | grep -v "Fake\|_encode\|_decode" | sed -E '/^$/d' | head -8 | cut -c1-230; echo "   rc=${PIPESTATUS[0]}"; }
echo "=== ShadeopAbi_ParserSingleDefiner (MODE=none, dsoParse)"
run "baseline (the real libraries)" cmake -DSYMBOL=dsoParse "-DLIBRARIES=$RENDER|$SHARED|$INTERNAL|$SHADEOP" -DMODE=none -P $CK/check_single_definer.cmake
run "mutation: a hidden dsoParse in a scratch archive next to the internal archive" cmake -DSYMBOL=dsoParse "-DLIBRARIES=$RENDER|$INTERNAL|$M/dso.a|$SHADEOP" -DMODE=none -P $CK/check_single_definer.cmake
run "empty input: an archive with no global symbol" cmake -DSYMBOL=dsoParse "-DLIBRARIES=$RENDER|$INTERNAL|$M/none.a" -DMODE=none -P $CK/check_single_definer.cmake
echo "=== ShadeopAbi_ParserNewSymbol (MODE=only, parseShadeopDeclaration in *RIBShadeop*)"
run "baseline" cmake -DSYMBOL=parseShadeopDeclaration "-DLIBRARIES=$SHADEOP|$RENDER|$SHARED|$INTERNAL" -DMODE=only -DONLY_IN=RIBShadeop -P $CK/check_single_definer.cmake
run "mutation: a second definer, hidden, in a scratch archive" cmake -DSYMBOL=parseShadeopDeclaration "-DLIBRARIES=$SHADEOP|$RENDER|$INTERNAL|$M/dso.a" -DMODE=only -DONLY_IN=RIBShadeop -P $CK/check_single_definer.cmake
run "empty input" cmake -DSYMBOL=parseShadeopDeclaration "-DLIBRARIES=$SHADEOP|$INTERNAL|$M/none.a" -DMODE=only -DONLY_IN=RIBShadeop -P $CK/check_single_definer.cmake
echo "=== PluginAbi_SingleCheckRoutine (checkPluginVersion)"
run "baseline" cmake -DSYMBOL=checkPluginVersion -DDEFINER=$COMMON "-DOTHERS=$SHARED|$INTERNAL" "-DREFERENCERS=$RENDER" -P $CK/check_single_routine.cmake
run "mutation: a hidden second definition in a scratch archive among OTHERS" cmake -DSYMBOL=checkPluginVersion -DDEFINER=$COMMON "-DOTHERS=$INTERNAL|$M/cpv.a" "-DREFERENCERS=$RENDER" -P $CK/check_single_routine.cmake
run "empty input" cmake -DSYMBOL=checkPluginVersion -DDEFINER=$COMMON "-DOTHERS=$INTERNAL|$M/none.a" "-DREFERENCERS=$RENDER" -P $CK/check_single_routine.cmake
echo "=== Common_StateOwnership"
SO="$WT/tests/unit/common"
run "baseline (common + the internal archive)" cmake "-DIMAGES=$INTERNAL" -DCOMMON=$COMMON -DOWNED=$SO/owned-symbols.txt -P $SO/state_ownership.cmake
run "mutation: a hidden RiBezierBasis in a scratch archive" cmake "-DIMAGES=$INTERNAL;$M/owned.a" -DCOMMON=$COMMON -DOWNED=$SO/owned-symbols.txt -P $SO/state_ownership.cmake
run "empty input" cmake "-DIMAGES=$INTERNAL;$M/none.a" -DCOMMON=$COMMON -DOWNED=$SO/owned-symbols.txt -P $SO/state_ownership.cmake
echo "=== read proof: the internal archive's hidden definitions are seen (rslcparse is defined only there)"
run "rslcparse in {shared, internal}, MODE=only ONLY_IN=internal" cmake -DSYMBOL=rslcparse "-DLIBRARIES=$SHARED|$INTERNAL" -DMODE=only -DONLY_IN=internal -P $CK/check_single_definer.cmake
