# Spec 042 (direct integrator), FR-017, Fallback_Token_Bindings_python: the Python RIB helper writes Option and Attribute "shade" "string surfacefallback".
# The helper has no per-token table, so the token is accepted by its generic writers; this test pins the text. Registered in CTest (labels direct and helpers)
# behind find_program(Python3); the helper directory comes from PRMAN_PYTHON_DIR; the file is written to the working directory and removed afterwards.
import os
import sys

sys.path.append(os.environ.get("PRMAN_PYTHON_DIR", os.path.join(os.getcwd(), "src/python")))

import prman


def test_surface_fallback():
    target = "fallback_helper.rib"
    ri = prman.Ri()
    ri.Begin(target)
    ri.Option("shade", {"string surfacefallback": "hybrid"})
    ri.AttributeBegin()
    ri.Attribute("shade", {"string surfacefallback": "error"})
    ri.AttributeEnd()
    ri.End()
    with open(target, "r") as f:
        content = f.read()
    os.remove(target)
    lines = [l.strip() for l in content.splitlines()]
    assert 'Option "shade" "string surfacefallback" ["hybrid"]' in lines, lines
    assert 'Attribute "shade" "string surfacefallback" ["error"]' in lines, lines


def test_guide_names_the_token():
    # FR-017: the bindings guide documents the parameter (the helper writes it through its generic writers, so the guide is where it is stated)
    root = os.path.abspath(os.path.join(os.environ.get("PRMAN_PYTHON_DIR", os.path.join(os.getcwd(), "src/python")), "..", ".."))
    with open(os.path.join(root, "DEVNOTES_DETAILS", "BINDINGS_GUIDE.md"), "r") as f:
        guide = f.read()
    assert "surfacefallback" in guide, "BINDINGS_GUIDE.md does not name the surfacefallback parameter"


if __name__ == "__main__":
    test_surface_fallback()
    test_guide_names_the_token()
