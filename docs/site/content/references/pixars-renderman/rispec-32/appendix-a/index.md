---
title: "Appendix A - Standard RenderMan Interface Shaders"
draft: true
sidebar: references
weight: 17
# Pixar's text, reproduced under permission (not built until the permission is signed: draft).
---

[Null](#Null) \| [Surface](#Surface) \| [Light Source](#Light) \| [Volume](#Volume) \| [Displacement](#Displacement) \| [Imager](#Imager)

\

In this section the required RenderMan Interface shaders are defined.

### <span id="Null">A.1 Null Shader</span>

This shader does nothing and is intended to be a placeholder if no action is to be performed. There is a null shader for every class of shader.

### <span id="Surface">A.2 Surface Shaders</span>

#### A.2.1 Constant surface

\
    surface\
    **constant**()\
    {\
        Oi = Os;\
        Ci = Os \* Cs;\
    }

#### A.2.2 Matte surface

\
    surface\
    **matte**(\
            float Ka = 1;\
            float Kd = 1;)\
    {\
        normal Nf = faceforward(normalize(N), I);\
        Oi = Os;\
        Ci = Os \* Cs \* (Ka\*ambient() + Kd\*diffuse(Nf));\
    }

#### A.2.3 Metal surface

\
    surface\
    **metal**(\
            float Ka = 1;\
            float Ks = 1;\
            float roughness =.1;)\
    {\
        normal Nf = faceforward(normalize(N), I);\
        vector V = -normalize(I);\
        Oi = Os;\
        Ci = Os \* Cs \* (Ka\*ambient()+Ks\*specular(Nf, V, roughness));\
    }

#### A.2.4 Shiny metal surface

\
    surface\
    **shinymetal**(\
            float Ka = 1;\
            float Ks = 1;\
            float Kr = 1;\
            float roughness = .1;\
            string texturename = ""; )\
    {\
        normal Nf = faceforward(normalize(N), I);\
        vector V = -normalize(I);\
        vector D = reflect(I, normalize(Nf));\
        D = vtransform("current", "world", D);\
        Oi = Os;\
        Ci = Os \* Cs \* (Ka\*ambient() + Ks\*specular(Nf, V, roughness)\
                + Kr\*color environment(texturename, D));\
    }

If the Environment Mapping capability is not supported by a particular renderer implementation, the shinymetal surface shader operates identically to the metal shader.

#### A.2.5 Plastic surface

\
    surface\
    **plastic**(\
            float Ka = 1;\
            float Kd =.5;\
            float Ks =.5;\
            float roughness =.1;\
            color specularcolor = 1;)\
    {\
        normal Nf = faceforward(normalize(N), I);\
        vector V = -normalize(I);\
        Oi = Os;\
        Ci = Os \* (Cs \* (Ka\*ambient() + Kd\*diffuse(Nf)) +\
                specularcolor \* Ks\*specular(Nf, V, roughness) );\
    }

#### A.2.6 Painted plastic surface

\
    surface\
    **paintedplastic**(\
            float Ka = 1;\
            float Kd = .5;\
            float Ks = .5;\
            float roughness = .1;\
            color specularcolor = 1;\
            string texturename = "";)\
    {\
        normal Nf = faceforward(normalize(N), I);\
        vector V = -normalize(I);\
        Oi = Os;\
        Ci = Os \* (Cs \* color texture(texturename) \*\
            (Ka \* ambient() + Kd \* diffuse(Nf)) +\
            specularcolor \* Ks \* specular(Nf, V, roughness));\
    }

If the *Texture Mapping* capability is not supported by a particular renderer implementation, the paintedplastic surface shader operates identically to the plastic shader.

### <span id="Light">A.3 Light Source Shaders</span>

#### A.3.1 Ambient light source

\
    light\
    **ambientlight**(\
            float intensity = 1;\
            color lightcolor = 1;)\
    {\
        Cl = intensity \* lightcolor;\
    }

#### A.3.2 Distant light source

\
    light\
    **distantlight**(\
            float intensity = 1;\
            color lightcolor = 1;\
            point from = point "shader" (0,0,0);\
            point to = point "shader" (0,0,1);\
    {\
        solar(to-from, 0.0)\
            Cl = intensity \* lightcolor;\
    }

#### A.3.3 Point light source

\
    light\
    **pointlight**(\
            float intensity = 1;\
            color lightcolor = 1;\
            point from = point "shader" (0,0,0); )\
    {\
        illuminate(from)\
            Cl = intensity \* lightcolor / L.L;\
    }

#### A.3.4 Spotlight source

\
    light\
    **spotlight**(\
            float intensity = 1;\
            color lightcolor = 1;\
            point from = point "shader" (0,0,0);\
            point to = point "shader" (0,0,1);\
            float coneangle = radians(30);\
            float conedeltaangle = radians(5);\
            float beamdistribution = 2;)\
    {\
        float atten, cosangle;\
        uniform vector A = (to - from)/length(to-from);\
        illuminate(from, A, coneangle) {\
            cosangle = L . A / length(L);\
            atten = pow(cosangle, beamdistribution) / L.L;\
            atten \*= smoothstep(cos(coneangle),\
                    cos(coneangle - conedeltaangle), cosangle);\
            Cl = atten \* intensity \* lightcolor;\
        }\
    }

### <span id="Volume">A.4 Volume Shaders</span>

#### A.4.1 Depth cue shader

\
    volume\
    **depthcue**(\
            float mindistance = 0, maxdistance = 1;\
            color background = 0;)\
    {\
        float d;\
        d = clamp((depth(P) - mindistance) /\
                (maxdistance - mindistance), 0.0, 1.0);\
        Ci = mix(Ci, background, d);\
        Oi = mix(Oi, color(1, 1, 1), d);\
    }

#### A.4.2 Fog shader

\
    volume\
    **fog**(float distance = 1; color background = 0;)\
    {\
        float d;\
        d = 1 - exp(-length(I) / distance);\
        Ci = mix(Ci, background, d);\
        Oi = mix(Oi, color(1, 1, 1), d);\
    }

### <span id="Displacement">A.5 Displacement Shaders</span>

#### A.5.1 Bumpy shader

\
    displacement\
    **bumpy**(\
            float Km = 1;\
            string texturename = "";)\
    {\
        float amp = Km \* float texture(texturename, s, t);\
        P += amp \* normalize(N);\
        N = calculatenormal(P);\
    }

### <span id="Imager">A.6 Imager Shaders</span>

#### A.6.1 Background shader

\
    imager\
    **background**( color background = 1; )\
    {\
        Ci += (1-alpha) \* background;\
        Oi = 1;\
        alpha = 1;\
    }

------------------------------------------------------------------------

------------------------------------------------------------------------

------------------------------------------------------------------------

Copyright © 2005 Pixar. All rights reserved. RenderMan® is a registered trademark of Pixar.

{{< pixar-permission >}}
