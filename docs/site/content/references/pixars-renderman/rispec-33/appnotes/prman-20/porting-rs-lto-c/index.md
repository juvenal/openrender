---
title: "Porting RSL to C++"
draft: true
sidebar: references
weight: 59
# Pixar's text, reproduced under permission (not built until the permission is signed: draft).
---

*Pixar Animation Studios, “Porting RSL to C++”. RenderMan 20 documentation (PRMan 20.12 set), as archived on the Bournemouth University mirror, <https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/portingRSLtoC.html>, retrieved 21 December 2026.*

---

**Pixar Technical Memo 12-08**

*August 2012*

- [1   Introduction](#introduction)
- [2   Implementation](#implementation)
  - [2.1   RSL to C++](#rsl-to-c)
  - [2.2   Optimizing C++](#optimizing-c)
  - [2.3   C++ to ispc](#c-to-ispc)
  - [2.4   Optimizing ispc](#optimizing-ispc)
- [3   Results](#results)
- [4   Discussion](#discussion)
- [5   Appendix](#appendix)
  - [5.1   Spherelight Example](#spherelight-example)
    - [5.1.1   RSL Code](#rsl-code)
    - [5.1.2   C++ Code](#c-code)
    - [5.1.3   ispc Code](#ispc-code)

### 1   Introduction {#introduction}

In a modern renderer, relying on recursive ray-tracing, the number of shader calls increases by one or two orders of magnitude compared to a straighforward rasterizer dealing only with camera-visible objects. Recognizing the potential overhead of RSL parsing in all these shader calls, this report evaluates different C++ pre-compiled alternatives.

Most of our current shaders are written using RSL. The main advantage is ease of development and use: the shader writer only needs to code a standard scalar version and the compiler is going to parallelize it to run on multiple shading points of a grid. Since RSL is byte-code compiled, it can suffer a performance penalty compared to binary compiled languages. However many shading points are run in parallel and thus this cost has always been assumed to be leveraged.

Unfortunately, with the introduction of ray tracing, it is getting more and more difficult to shade multiple points at once, since divergent rays are likely to hit completely different objects and shaders. In practice, for an indoor scene, where almost every ray hits something, we found that 80% of the shaders can't be combined.

![images/figures.portingRSLtoC/gridstats.png](gridstats.png)

![images/figures.portingRSLtoC/gridsize.png](gridsize.png)

*Figure 1: Grid Statistics*

As shown in the statistics, the average grid size can drop to a few dozen shading points (or even less). In this context the overhead of interpreting RSL becomes non-negligible.

In [section 2](#implementation) we will discuss different versions of our shader and the cost of porting it to different languages. In [section 3](#results) we will present the results of those different versions, and then conclude in [section 4](#discussion). Example code is offered in an [Appendix](#appendix).

------------------------------------------------------------------------

### 2   Implementation {#implementation}

#### 2.1   RSL to C++ {#rsl-to-c}

In RSL, a shader is written as it is handling only one shading point, `prman` will automaticaly perform the same operations on all the shading points of the grid. The shader only have to differentiate, per grid operation and per shading point operation by using the 2 keywords `uniform` and `varying` in front of each variable.

Usually the code is divided more or less clearly into three components:

- operations that need to run once per grid `` do_per_grid_operations()` ``
- operations that need to run per shading point `do_per_shading_point_operations()`
- operations needed per samples per shading point `do_per_sample_per_shading_point_operations()`

Those three functions have dependencies and need to be called in this particular order. In all the following pseudocode, we will consider that we have an M points grid and we are taking N samples on each of these shading points.

```
uniform var_grid = do_per_grid_operations()

varying var_shading_point = do_per_shading_point_operations(var_grid)

for (i=0..N)
{
    do_per_sample_per_shading_point_operations(var_grid, var_shading_point)
}
```

When porting this code to C++ it is now up to the shader writer to perform the loop over the shading points of the grid. The three different functions are now in three different parts of the loops (the grid operations are completely outside).

```
var_grid = do_per_grid_operations()

for (j=0..M)
{
    var_shading_point = do_per_shading_point_operations(var_grid)

    for (i..N)
    {
        do_per_sample_per_shading_point_operations(var_grid, var_shading_point)
    }
}
```

The translation to C++ is pretty straighforward and easy, RSL syntax being very close to C in the first place. Just porting the code to C++ gives more than 20% speedup for large grids and more than 60% on small grids.

#### 2.2   Optimizing C++ {#optimizing-c}

The previous implementation is far from being optimal. The biggest reason is related to how the arrays are handled by `prman`. For a varying array C of size l, the memory layout inside the renderer is:

```
P0C0 P1C0 ... PmC0 P0C1 P2C1 .... PmC1 P0C2 ... ... PmCl
```

That means it is far more efficient to perform adjacent read per shading points than read per samples.

![images/figures.portingRSLtoC/prmanmemory.png](prmanmemory.png)

*Figure 2: PRMan Memory Layout*

When reading per samples, we have to jump m elements every access. A naive way to do per shading point reads is to just interchange the loops:

```
var_grid = do_per_grid_operations()

for (i=0..N)
{
    for (j=0..M)
    {
        var_shading_point = do_per_shading_point_operations(var_grid)
        do_per_sample_per_shading_point_operations(var_grid, var_shading_point)
    }
}
```

Unfortunately the `do_per_shading_point_operations()` is now repeated NxM times instead of the needed M times. This can lead to slower execution than our first version. We have to extract that code and make a second loop:

```
var_grid = do_per_grid_operations()

var_shading_point[M]

for (j=0..M)
{
    var_shading_point[j] = do_per_shading_point_operations(var_grid)
}

for (i=0..N)
{
    for (j=0..M)
    {
        do_per_sample_per_shading_point_operations(var_grid, var_shading_point[j])
    }
}
```

One difficulty here is that in `do_per_sample_per_shading_point_operations()` we usually need to use the result from `do_per_shading_point_operations()`. We have to store the values computed in the first loop to be used in the second loop. Since we want to avoid doing a malloc every shader call (which can be called billions of times), we reserve a memory pool in a per-thread memory storage. This is possible since the shader is not reentrant.

Changing the loop order gives us an additional 20% speedup for large grids and 10% for small grids.

#### 2.3   C++ to ispc {#c-to-ispc}

**ispc** is the new Intel spmd program compiler. It uses a C-like syntax and generates a `.o` file that we can link as usual into a DSO. The difference between ispc and other parallel programming librairies is that ispc operates on SIMD lanes, while others are focusing on utilizing multicores. ispc performs optimizations and tranforms the program in a vector intermediate representation of LLVM. Then the final compilation is handled by LLVM.

Internally, ispc is going to run multiple instances of the program at once. The group of running program instances is called a *gang*.

Porting C++ code to ispc is really easy; it is almost a copy & paste. The only changes are the loop declarations: instead of using the classic `for()` loop, we use the ispc specific `foreach()`. Also, we now have two extra qualifiers for variables: `uniform` and `varying`.

One thing to be aware of is that the `uniform` and `varying` qualifiers have a slightly different meaning in ispc and in RSL. In RSL varying means varying between shading points. In ispc, varying means varying between program instances within a gang. So a varying element in RSL is likely to be an uniform array in ispc. Pointers to this uniform array are going to be varying, since every program instance is going to process different locations in this array.

To summarize:

- all the input variables including arrays are uniform, RSL's varying inputs become uniform arrays
- all the output variables including arrays are uniform, RSL's varying outputs become uniform arrays
- all intermediate loop dependent variables are varying like in RSL
- you should specify uniform for all loop-independent variables, ispc can benefit from those by optimizing uniform code

```
uniform var_grid = do_per_grid_operations()

uniform var_shading_point[m]

foreach (j=0..m)
{
    var_shading_point[j] = do_per_shading_point_operations(var_grid)
}

foreach (i=0..n, j=0..m)
{
    do_per_sample_per_shading_point_operations(var_grid, var_shading_point[j])
}
```

Just porting the code as-is to ispc provides a 30% speedup for large grids and 20% for small grids.

#### 2.4   Optimizing ispc {#optimizing-ispc}

We can make the ispc code even faster.

`uniform` conditionals are optimized in ispc, but ispc also provides an improved *if* for varying conditionals. These are called consistent branchings (`cif`, `cwhile`) and hint to the compiler that the result is likely going to be the same for all the points. This will create a special optimized code path for this branching.

We can also optimize the memory layout to have faster SIMD loads and stores by using structure of arrays instead of arrays of structure. An array of colors is usually an array of structure of the following type:

```
r0g0b0 r1g1b1 r2g2b2 ... rlglbl
```

That means every time we load a vector we need to perform a gather operation. If we organize the structure to be a structure of arrays, we can benefit from faster loads:

```
r0r1r2...rlg0g1...glb0b1...bl
```

Changing the array memory layout is going to have an impact on the whole shader system, so this time we only modified the layout of local arrays.

By doing those two changes (consistent branching and optimized memory layout), we were able to get an additional 25% speedup for large grids, and 15% for small grids.

![images/figures.portingRSLtoC/ispcmemory.png](ispcmemory.png)

*Figure 3: ispc Memory Access*

------------------------------------------------------------------------

### 3   Results {#results}

For large grids, ~200 shading points, the move from RSL to ispc gave us a 3x speedup. For small grids, ~20 shading points (which are likely in a ray tracing context), the speedup is more than 5x. The speedup ratios when going from C++ to the slightly optimized ispc code are, respectively, 2.5x and 1.7x.

**Table 1: Shader Evaluation Time (in seconds)**

| Average Grid Size | RSL | C++ | Opt. C++ | ispc | Opt. ispc |
|---|---|---|---|---|---|
| 21.88 | 187 | 67 | 58 | 45 | 39 |
| 36.23 | 116 | 51 | 46 | 33 | 27 |
| 57.49 | 86 | 46 | 38 | 29 | 23 |
| 78.78 | 72 | 42 | 36 | 26 | 21 |
| 137.74 | 59 | 41 | 33 | 22 | 18 |
| 208.31 | 53 | 41 | 32 | 22 | 17 |

![images/figures.portingRSLtoC/timegraph.png](timegraph.png)

*Figure 4: Shader Execution Time*

------------------------------------------------------------------------

### 4   Discussion {#discussion}

Shader execution time is largely dominant in our renders. When people are complaining about the cost of ray tracing, it is usually the cost of ray hit shading that is the bottleneck. In an indoor scene, the ratio of the ray shading time to the ray tracing time can reach 10 easily (e.g. 5 hours of tracing, 50 hours of shading). Right now, this cost is masked by using exclusively the radiosity cache at ray hits, meaning we are giving up all view-dependent (specular, reflection, ...) components in secondary contexts. If in the future we want to perform "full" ray-tracing, we need to address the shading time problem. Porting our shaders to ispc might be one part of the solution.

A few important remarks:

- ispc is picky in the handling of consistent `if`s. Compilation time goes from 5s to 50s by using only a few of them. Replacing all the `if`s with `cif`s we were not even able to get a full compilation.
- ispc generates optimized code for each `cif` scenario, so the `.o` can get pretty big. In our case the object file doubled in size, which is still reasonable, but might become a problem if we use use too many of them.
- From the coding point of view, almost all of difficulty in porting shaders from RSL to ispc was in the second step, when reverting the two loops. Compared to this step, going from RSL to C++ and then from C++ to ispc is relatively easy and is likely to be be less than a day of work for any experienced programmer.
- Intel MIC/Larabee2 will have hardware gather/scatter. It may then become less important to have to convert arrays of structs (such as colors) into structs of arrays (per component arrays).
- Going from RSL to C++, we naturally get bigger gains for small grids. However, once in C++, we can still optimize large grids by vectorizing and optimizing the memory accesses. Overall we are able to speed up all cases.

------------------------------------------------------------------------

### 5   Appendix {#appendix}

#### 5.1   Spherelight Example {#spherelight-example}

The following function - `emissionAndPDF()` - is from the spherelight production shader.

##### 5.1.1   RSL Code {#rsl-code}

```
public void emissionAndPDF( DiffGeometryStruct diffGeom;
                            BSDFSamplesStruct bs;
                            output LightEmissionStruct le )
{
    // Initialize light emission structure
    float numValidSamples = bs->numValidGeneratedSamples;
    uniform float numSamples = getNumSamples( bs );
    le->initialize( numSamples );

    // Check whether we are inside or not
    vector lightCenterDir = m_center - diffGeom->P;
    float d2 = lightCenterDir . lightCenterDir;
    if( ( d2 - m_radius2 ) < 1e-4 )
        return;

    // Precompute extra dist falloff
    float actionfalloff = 1.0;
    if( minDist >= radius && minDist < maxDist )
        actionfalloff -= smoothstep( minDist, maxDist, sqrt(d2) );

    // Intersect light
    uniform float i;
    for( i = 0; i < numValidSamples; i += 1 )
    {
        // Direction towards the light
        vector lightDir = bs->dir[i];

        point  lightPt;
        float  pdf;
        float  dist;

        // Find point on the light
        if( IntersectAndComputePDF( diffGeom->P, lightDir, lightPt, pdf, dist ) )
        {
            le->P[i]   = lightPt;
            le->pdf[i] = pdf;
            le->Cl[i]  = m_lightColor * actionfalloff;
        }
    }
}
```

##### 5.1.2   C++ Code {#c-code}

```
int EmissionAndPDF(RslContext* rslContext, int argc, const RslArg* argv[])
{
    // diffgeom point
    RslStruct diffGeom(argv[1]);
    const RslArg* diffGeomPArg(diffGeom[0]);
    float* diffGeomP;
    int diffGeomPStride;
    diffGeomPArg->GetData(&diffGeomP, &diffGeomPStride);

    // get arguments
    // ..........

    unsigned int numVals;
    const RslRunFlag *runFlags = rslContext->GetRunFlags(&numVals);

    EmissionAndPDFdata* data = getEmissionAndPDFdata(rslContext);
    data->resize(numVals);
    float *lightCenterDir = data->lightCenterDir;
    float *actionfalloff = data->actionfalloff;
    int *active = data->active;

    // non array dependent computation
    for (int g=0; g<numVals; ++g)
    {
        if (runFlags[g])
        {
            lightCenterDir[3*g]   = sphereCenter[0] - diffGeomP[3*g];
            lightCenterDir[3*g+1] = sphereCenter[1] - diffGeomP[3*g+1];
            lightCenterDir[3*g+2] = sphereCenter[2] - diffGeomP[3*g+2];

            active[g] = 0;

            float d2 = ( lightCenterDir[3*g]   * lightCenterDir[3*g]
                       + lightCenterDir[3*g+1] * lightCenterDir[3*g+1]
                       + lightCenterDir[3*g+2] * lightCenterDir[3*g+2] );

            if( ( d2 - *sphereRadius2 ) >= 1e-4 )
            {
                if( (*maxdist) <= (*radius) || ( d2 - (*maxdist2) ) <= 0.f )
                {
                    active[g] = 1;

                    // Precompute extra dist falloff
                    actionfalloff[g] = 1.f;
                    if( (*mindist) >= (*radius) && (*mindist) < (*maxdist) )
                        actionfalloff[g] -= smoothstep( (*mindist),
                                                    (*radius), sqrtf(d2) );
                }
            }
        }
    }



    // array dependent computation
    for (int i=0; i<ilsize; ++i)
    {
        int off = i*numVals;

        for (int g=0; g<numVals; ++g)
        {
            if (runFlags[g])
            {
                lpdf[g+off] = 0;

                if (active[g])
                {
                    float pdf; float dist; float lightPt[3];

                    if ( IntersectAndComputePDF(sphereCenter, *sphereRadius2,
                                                diffGeomP+3*g, bsDir+3*(g+off),
                                                lP+3*(g+off), lpdf[g+off], dist) )
                    {
                        lC[3*(g+off)]   = sphereColor[0] * actionfalloff[g];
                        lC[3*(g+off)+1] = sphereColor[1] * actionfalloff[g];
                        lC[3*(g+off)+2] = sphereColor[2] * actionfalloff[g];
                    }
                }
            }
        }
    }

    return 0;
}
```

##### 5.1.3   ispc Code {#ispc-code}

```
export void ISPCSphereEmissionAndPDF(   uniform int numVals,
                                        const uniform unsigned int runFlags[],
                                        uniform Triple center[],
                                        uniform Triple diffGeomP[],
                                        uniform float d2[],
                                        uniform int active[],
                                        uniform float maxdist,
                                        uniform float maxdist2,
                                        uniform float neardist2,
                                        uniform float radius,
                                        uniform float radius2,
                                        uniform float lvalidNumSamples[],
                                        uniform int numSamples,
                                        uniform float mindist,
                                        uniform float actionfalloff[],
                                        uniform float one_over_d[],
                                        uniform float sincosThetaMax[],
                                        uniform float pdf[],
                                        ... )
{
    // non array dependent computation
    foreach (g=0 ... numVals)
    {
        cif (runFlags[g])
        {
            lightCenterDirX[g] = sphereCenter[0] - diffGeomP[g].x;
            lightCenterDirY[g] = sphereCenter[1] - diffGeomP[g].y;
            lightCenterDirZ[g] = sphereCenter[2] - diffGeomP[g].z;

            active[g] = 0;

            float d2 = (  lightCenterDirX[g] * lightCenterDirX[g]
                        + lightCenterDirY[g] * lightCenterDirY[g]
                        + lightCenterDirZ[g] * lightCenterDirZ[g] );

            cif( ( d2 - sphereRadius2 ) >= 1e-4 )
            {
                cif( (maxdist) <= (radius) || ( d2 - (maxdist2) ) <= 0.f )
                {
                    active[g] = 1;

                    // Precompute extra dist falloff
                    actionfalloff[g] = 1.f;
                    if( (mindist) >= (radius) && (mindist) < (maxdist) )
                        actionfalloff[g] -= smoothstep( (mindist),
                                                    (radius), sqrt(d2) );
                }
            }
        }
    }


    // array dependent computation
    foreach (i=0 ... ilsize, g=0 ... numVals)
    {
        cif (runFlags[g])
        {
            int ig = g+i*numVals;

            lpdf[ig] = 0;

            cif (active[g])
            {
                float pdf; float dist; Triple lightPt;

                if ( IntersectAndComputePDF(sphereCenter, sphereRadius2,
                                            diffGeomP[g], bsDir[ig],
                                            lightPt, pdf, dist) )
                {
                    lC[ig].r = sphereColor[0] * actionfalloff[g];
                    lC[ig].g = sphereColor[1] * actionfalloff[g];
                    lC[ig].b = sphereColor[2] * actionfalloff[g];
                    lpdf[ig] = pdf;
                    lP[ig] = lightPt;
                }
            }
        }
    }
}
```
