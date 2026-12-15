# Contract: the consumer amendment and the sample-point scope (FR-050, FR-051; C-1, C-2)

**Domain**: Shading. These remain internal C++ interfaces, unversioned on their own (035's `consumer-and-backend.md`: "the record carries
closure-ABI nodes, and that ABI is versioned"). Research R5, R6. Decided by the maintainer on 2026-12-15 (M4 A): this amendment, not a replacement
hook.

## 1. `ClosureBatch` additions (`closureConsumer.h`)

```cpp
struct ClosureBatch {
    /* ... 035 members unchanged ... */
    const float *Os;        // stride 3: the batch's opacity (VARIABLE_OS)
    float *Ci, *Oi;         // stride 3, numPoints entries: the consumer's output, or null for none
};
```

`deliverClosures` allocates `Ci`/`Oi` from the batch arena **only when the consumer asks for outputs** (`IClosureConsumer::wantsOutput()`, a
new virtual with a default body returning false), and after `consume` returns copies them into `VARIABLE_CI`/`VARIABLE_OI` of the state for
the `numRealVertices` points. A consumer that does not ask (every 035 test consumer) sees null pointers and changes nothing.

## 2. Rule 3 of `consumer-and-backend.md`, amended

> 3. The consumer must not call back into the context's shading entry points (`shade`, `iterateLights`, `execute`) during `consume`. It may
> call the light service (`CLightService` queries and `visibility`) and open a sample-point scope (section 4): both save and restore every
> field of the state they touch, byte for byte.

## 3. Which consumer answers (`shading.h`)

`closureConsumer()` returns the context's own, else the **frame** consumer, else the process default:

```cpp
static void setFrameClosureConsumer(IClosureConsumer *);   // the core, beginFrame / endFrame, main thread only
static IClosureConsumer *frameClosureConsumer();
```

`usedShaderParameters()` (`shaderParameters.cpp:50`) tests `frameClosureConsumer() != nullptr || defaultClosureConsumer() != nullptr`.
`RiWorldBegin` recomputes the current attributes' `usedParameters` once after the frame consumer is installed (a pre-world `Bxdf`); with no
frame consumer it is not called, so a classic frame executes nothing new.

## 4. The sample-point scope

```cpp
struct SamplePointBatch {
    int n;                                    // 1 .. maxGridSize
    const float *P, *N, *Ng, *I, *time;       // stride 3 (time 1)
    const sampling::SampleKey *keys;
    uint64_t batchKey;
    const CSurface *object; ObjectHandle handle; const CAttributes *attributes;   // setShadedObject's three
};
class CShadingContext::SamplePointScope {     // non-copyable, RAII
  public:
    SamplePointScope(CShadingContext &, const SamplePointBatch &);
    ~SamplePointScope();
    // Runs the atmosphere shader bound in the shaded object's attributes over the n points, on the caller's staged colour and opacity
    // (stride 3, n entries), writing the result back; camera rays only (pathDepth == 0, as shade()); zeroLightGlobals first; a no-op with none bound.
    void runAtmosphere(float *Ci, float *Oi);
};
```

Effect: as data-model.md section 7. Inside, `CLightService::referenceFromState()`, `eligibleLights`, `sampleLight`, `evalLight` and
`visibility` answer for `classic` and `boundarea` lights (it is a shading call); a classic light runs over the `n` points as `iterateLights`
would, with the points' keys and the batch's times; the lighting gate is open. On every exit the previous state is current again
(`Direct_SampleScope_StateRestored`, the field list of `LightAdapter_StateRestored`, exceptions included), and the thread arena is where it
was.

## 5. The light ABI 1.1.0 row (`lightAbi.h`; see `mis-pdf.md`)

`evalDirect` is the only light-ABI change; the scope above is not a light-ABI change.

## 6. Tests

`Consumer_OutputsCopied` (a consumer that writes outputs sees them in `Ci`/`Oi` after `shade()`), `Consumer_NoOutputUnchanged` (every 035
consumer test unchanged), `Consumer_FrameSlotPrecedence` (context > frame > default), `Consumer_PreWorldBxdfParameters` (a `Bxdf` bound before
`WorldBegin` under `direct` gets `Cs` and `Os`; the same scene under classic computes the 035 bits, byte-identical), `Direct_SampleScope_*`
(restore, nesting, a classic light inside the scope equals `illuminance`'s `Cl` for the same points and keys, `UNAVAILABLE` outside),
`Closure_*` and `ClosureDet_*` unchanged.
