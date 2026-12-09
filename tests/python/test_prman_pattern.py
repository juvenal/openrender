# Spec 034 (Pattern and Bxdf shader networks), Phase 2 (T024), Pattern_Bindings_python: the Python RIB helper writes the Pattern statement as the
# RIB hand-written statement reads and as ribOut writes it: `Pattern "name" "handle" <parameters>`, the handle mandatory, a reference entry
# `{"reference color Kd": "chk:Cout"}` written as `"reference color Kd" ["chk:Cout"]`, and the call order kept (a Pattern before the Bxdf and the
# Surface that name it). A missing or empty handle raises at the call: the helper never writes a statement the parser rejects.
#
# New file; the approved tests/python/test_prman.py stays as it is. Registered in CTest (labels `networks`, `helpers`) behind find_program(Python3).
# The helper directory comes from the environment (PRMAN_PYTHON_DIR, default src/python under the current directory); the RIB files are written
# to the working directory. With a path as argument the shared scene (see write_shared_scene) is also written there and kept: the
# Pattern_Bindings_SameText check compares it with the Lua helper's.
#
# Red until Phase 2's helper task (T034): prman.Ri has no Pattern method (AttributeError).
import os
import sys

sys.path.append(os.environ.get("PRMAN_PYTHON_DIR", os.path.join(os.getcwd(), "src/python")))

import prman


def read_back(path):
    with open(path, "r") as f:
        content = f.read()
    os.remove(path)
    return content


def write_shared_scene(target):
    # the scene both helpers write (single-key parameter lists: the order of a larger table is not the same in the two languages)
    ri = prman.Ri()
    ri.Begin(target)
    ri.Pattern("checker", "chk", {"float frequency": 8})
    ri.Pattern("scale", "sc", {"reference color Kd": "chk:Cout"})
    ri.Bxdf("diffuse", "m1")
    ri.Surface("matte", {"reference color Kd": "sc:Cout"})
    ri.End()


def test_pattern_statements():
    target = "pattern_helper.rib"
    ri = prman.Ri()
    ri.Begin(target)
    ri.Pattern("checker", "chk")
    ri.Pattern("checker", "chk2", {"float frequency": 8})
    ri.Pattern("scale", "sc", {"reference color Kd": "chk:Cout"})
    ri.Pattern("scale", "sc2", {"reference float x": "chk:f"})
    ri.Bxdf("diffuse", "m1")
    ri.Surface("matte", {"reference color Kd": "sc:Cout"})
    ri.End()
    content = read_back(target)
    print("--- Generated RIB ---")
    print(content)
    print("---------------------")

    lines = [l.strip() for l in content.splitlines()]
    assert 'Pattern "checker" "chk"' in lines, lines
    assert 'Pattern "checker" "chk2" "float frequency" [8]' in lines, lines
    # a reference entry is one string in brackets, as every other string value is
    assert 'Pattern "scale" "sc" "reference color Kd" ["chk:Cout"]' in lines, lines
    assert 'Pattern "scale" "sc2" "reference float x" ["chk:f"]' in lines, lines
    assert 'Surface "matte" "reference color Kd" ["sc:Cout"]' in lines, lines
    # the call order is the file order: the nodes come before their consumers
    assert lines.index('Pattern "scale" "sc" "reference color Kd" ["chk:Cout"]') < lines.index('Surface "matte" "reference color Kd" ["sc:Cout"]'), lines
    assert lines.index('Bxdf "diffuse" "m1"') < lines.index('Surface "matte" "reference color Kd" ["sc:Cout"]'), lines


def test_handle_required():
    target = "pattern_helper_handle.rib"
    ri = prman.Ri()
    ri.Begin(target)
    for bad in (None, ""):
        try:
            ri.Pattern("checker", bad)
        except ValueError:
            pass
        else:
            raise AssertionError("Pattern with handle %r did not raise ValueError" % (bad,))
    try:
        ri.Pattern("checker")
    except (TypeError, ValueError):
        pass
    else:
        raise AssertionError("Pattern with no handle did not raise")
    ri.End()
    content = read_back(target)
    # nothing was written for the refused calls
    assert "Pattern" not in content, content


def test_existing_statements_unchanged():
    target = "pattern_helper_surface.rib"
    ri = prman.Ri()
    ri.Begin(target)
    ri.Surface("matte")
    ri.LightSource("distantlight")
    ri.End()
    content = read_back(target)
    assert 'Surface "matte"' in content
    assert 'LightSource "distantlight" 1' in content


if __name__ == "__main__":
    if len(sys.argv) > 1:
        write_shared_scene(sys.argv[1])
    test_pattern_statements()
    test_handle_required()
    test_existing_statements_unchanged()
    print("test_prman_pattern: ok")
