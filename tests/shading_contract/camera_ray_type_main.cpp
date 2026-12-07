/**
 * tests/shading_contract/camera_ray_type_main.cpp
 *
 * The entry point of test_shading_contract_camera_ray_type (spec 058): argv[1] is the setting (reyes, zbuffer, raytrace-cells,
 * raytrace-hits, raytrace-cells-slo, reyes-threads); the hidden "scene <setting> <primitive> <rate>" form renders one scene in a child
 * process, as ShadingContract_ProducerSituations does.
 */
#include "cases_029.h"

int main(int argc, char **argv) {
    return caseCameraRayType(argc, argv);
}
