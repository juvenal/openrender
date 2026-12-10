---
title: "Light, written in RIB"
# The home page is built by the theme from this front matter (themes/viewport/README.md).
hero:
  eyebrow: "Open source · RenderMan-compliant"
  heading: "Light, written in&#160;RIB."
  text: "openRender is a photorealistic renderer for RIB scenes. Reyes and ray-tracing hiders, its own shading language with an interpreter and an LLVM JIT, and global illumination through photon maps, irradiance caches and point clouds."
  actions:
    - label: "Read the documentation"
      url: "/manual"
      style: accent
    - label: "Run your first render"
      url: "#start"
      style: ghost
  window:
    title: "gumbo_wood.rib"
    meta: "reyes (the default hider) · 320×240"
    image: "images/GI_occlusion_wood.png"
    alt: "gumbo, the elephant model, standing on a wooden floor, lit by ambient occlusion and a ray-traced shadow"
    width: 320
    height: 240
    caption: "ambientocclusion + a ray-traced shadowdistant light"
    tag:
      label: "Global illumination →"
      url: "/manual/reference/global-illumination"
strip:
  - "RIB scenes"
  - "Reyes · zbuffer · ray tracing · photon"
  - "RSL → .rslo / .slo"
  - "TIFF · PNG · OpenEXR · RGBE"
  - "Multithreaded and network rendering"
doors:
  heading: "Start here"
  items:
    - kicker: "29 PAGES"
      title: "Documentation"
      text: "Options, attributes, hiders and display drivers, the RSL extensions, and geometry from CSG to blobbies."
      url: "/manual"
    - kicker: "2 TUTORIALS"
      title: "Tutorials"
      text: "Running openRender for the first time, and baking to textures."
      url: "/manual/tutorials"
    - kicker: "FAQ"
      title: "What's wrong with my render?"
      text: "Cracks in texture-displaced surfaces, and the two remedies that close them."
      url: "/faq"
    - kicker: "PLANNED"
      title: "Roadmap"
      text: "Physically based integrators, closures, RSL 2.0 and OSL, spec by spec."
      url: "/roadmap"
    - kicker: "GITHUB ↗"
      title: "Source and issues"
      text: "Build it, report what you find, follow the work in progress."
      url: "https://github.com/juvenal/openrender"
gallery:
  heading: "Rendered by the code you build"
  text: "Each image was rendered by orender from a scene in images/scenes. The feature pages carry the full scene and the steps to render it."
  items:
    - title: "Point-based colour bleeding"
      file: "cornell_pointbased.rib"
      image: "images/Cornell_pointbased.png"
      alt: "A Cornell box lit by indirect light from a baked point cloud"
      url: "/manual/reference/point-based-gi"
    - title: "Ray-traced reflections"
      file: "reflections.rib"
      image: "images/RaytraceReflections.png"
      alt: "Ray-traced reflections through environment(\"raytrace\") at blur 0, 0.05 and 0.15"
      url: "/manual/reference/raytraced-shadows-and-reflections"
    - title: "A global photon map"
      file: "gi_photon.rib"
      image: "images/GI_photonmap.png"
      alt: "A global photon map, looked up directly with photonmap()"
      url: "/manual/reference/global-illumination"
    - title: "Solid modelling (CSG)"
      file: "csg-drilled-cube.rib"
      image: "images/csg-drilled-cube.png"
      alt: "A cube intersected with a sphere, minus three cylinders along the x, y and z axes"
      url: "/manual/reference/solid-csg-operations"
    - title: "NURBS and trim curves"
      file: "nurbs-trim.rib"
      image: "images/nurbs-trim.png"
      alt: "Two bent orange and blue NURBS sheets; a star is cut out of the left one and only the star of the right one is kept"
      url: "/manual/reference/nurbs-trim-curves"
    - title: "Subdivision surfaces"
      file: "subdivision.rib"
      image: "images/subdivision.png"
      alt: "The killeroo kangaroo model, with an orange blob, a green sharp-rimmed drum and a blue cube with pinned corners in front of it"
      url: "/manual/reference/subdivision-surfaces"
    - title: "Blobbies"
      file: "blobbies.rib"
      image: "images/blobbies.png"
      alt: "An orange lobe with a crater blends into a gold lobe and a blue tube"
      url: "/manual/reference/blobby-implicit-surfaces"
    - title: "Area lights"
      file: "arealights.rib"
      image: "images/arealights.png"
      alt: "A square area light above a red sphere, a blue cylinder and a small yellow sphere, casting soft shadows on a grey floor"
      url: "/manual/reference/area-lights"
    - title: "Interior and Exterior shaders"
      file: "volume-glass-fog.rib"
      image: "images/volume-glass-fog.png"
      alt: "Two glass spheres in front of a checkerboard; the right sphere has a red Interior fog"
      url: "/manual/reference/interior-and-exterior-shaders"
start:
  heading: "Your first render"
  text: "From the root of a checkout: build the tree, compile a shader for either backend, and render a scene from the examples. The two shaders land in the current folder; the build has already compiled every shipped shader into build/shaders."
  link:
    label: "Installing and running openRender →"
    url: "/manual/reference/installing-and-running"
  code: |-
    cmake --build build --config Release
    build/src/oshader/oshader shaders/plastic.sl        # interpreter: plastic.rslo
    build/src/oshader/oshader --jit shaders/plastic.sl  # LLVM JIT: plastic.slo
    export SHADERS="$PWD/build/shaders"
    export DISPLAYS="$PWD/build/src/display/file"
    build/src/orender/orender examples/rib/camera-dof.rib
---
