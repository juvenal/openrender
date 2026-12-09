---
title: "RPS Quick Reference: Ri Filters API"
draft: true
sidebar: references
weight: 100
# Pixar's text, reproduced under permission (not built until the permission is signed: draft).
---

- [Required Entry Points](../rifilters/#required)

  ```
  class RifPlugin
  {
  public:
    virtual             ~RifPlugin() {} /* virtual destructor */
    virtual RifFilter & GetFilter() =  0;
  };
  ```

  ```
  RifPlugin* RifPluginManufacture(int argc, char **argv);
  ```
- [Callback Entry Points](../rifilters/#callback)

  ```
  struct RifFilter
  {
    enum     { k_UnknownVersion = 0, k_CurrentVersion = 1 };
    enum     DefaultFiltering { k_Continue, k_Terminate };
    short    Version;        /* the version of the table */
    void*    ClientData;     /* a place for the plug-in to hang its hat */
    char     Reserved[64];   /* for future use */

    DefaultFiltering Filtering;
    RifFilter ();

    RtToken         (*Declare)(char *name, char *declaration);
    RtVoid          (*FrameBegin)(RtInt frame);
    RtVoid          (*FrameEnd)();
    RtVoid          (*WorldBegin)();
    RtVoid          (*WorldEnd)();
    ...
  };
  ```
- [State Queries](../rifilters/#state)

  ```
  typedef enum { k_RifRIB, k_RifRenderer } RifEmbedding;
  RifEmbedding RifGetEmbedding();
  ```

  ```
  RtVoid RifGetChainInfo(RtInt *current, RtInt *total );
  ```

  ```
  void* RifGetCurrentPlugin(void);
  ```
- [Parameter Parsing](../rifilters/#parameter.parsing)

  ```
  typedef enum { k_RifFloat=0, k_RifPoint, k_RifColor,  k_RifInteger,
  	   k_RifString, k_RifVector, k_RifNormal, k_RifHPoint,
  	   k_RifMatrix, k_RifMPoint
  	 } RifTokenType;

  typedef enum { k_RifConstant=0, k_RifUniform, k_RifVarying,
  	   k_RifVertex,     k_RifFaceVarying
  	 } RifTokenDetail;

  RtInt RifGetDeclaration(RtToken nm, RifTokenType *tokType,
  			   RifTokenDetail *tokDetail, RtInt *arraylen);
  ```
- [RIB Parsing](../rifilters/#rib.parsing)

  ```
  typedef enum { k_RifParseNextLayer, k_RifParseThisLayer,
  	       k_RifParseFirstlayer
  	     } RifParseMode;

  RtVoid RifParseFile(const char *filename, RifParseMode m);

  RtVoid RifParseBuffer(const char *buf, unsigned size, RifParseMode m);
  ```

---

<a id="legend"></a>**Legend**

- † indicates that this will be deprecated, but is still implemented.
- ‡ indicates that this has been deprecated and will no longer work with RenderMan-compliant renderers.

---

{{< pixar-permission >}}
