---
title: "Ptc API"
---

**Warning:** a program written against `ptcapi.h` cannot link `PtcCreatePointCloudFile` or `PtcOpenPointCloudFile` today: the header declares them with different argument types than the library defines (GitHub #130). The other five calls (`PtcWriteDataPoint`, `PtcFinishPointCloudFile`, `PtcGetPointCloudInfo`, `PtcReadDataPoint`, `PtcClosePointCloudFile`) link as documented.
{.warn}

A C API reads and writes point-cloud files. Include `ptcapi.h` and link with `libRIBRender`. A program can write a cloud and convert it to a brick map with `otexmake -texture3d <in> <out>`.

```
PtcPointCloud PtcOpenPointCloudFile(char *filename, int *nvars, char **vartypes, char **varnames);
int  PtcGetPointCloudInfo(PtcPointCloud pointcloud, const char *request, void *result);
int  PtcReadDataPoint(PtcPointCloud pointcloud, float *point, float *normal, float *radius, float *data);
void PtcClosePointCloudFile(PtcPointCloud pointcloud);

PtcPointCloud PtcCreatePointCloudFile(char *filename, int nvars, const char **vartypes, const char **varnames,
                                      float *world2eye, float *world2ndc, float *format);
void PtcWriteDataPoint(PtcPointCloud pointcloud, float *point, float *normal, float radius, float *data);
void PtcFinishPointCloudFile(PtcPointCloud pointcloud);
```

- `PtcGetPointCloudInfo` answers `"npoints"`, `"bbox"`, `"datasize"` (floats per point), `"world2eye"`, `"world2ndc"` and `"format"`.
- `PtcReadDataPoint` returns the position (3 floats), the normal (3), the radius and `datasize` floats of data; `PtcWriteDataPoint` writes the same.
- `PtcCreatePointCloudFile` takes the world-to-eye and world-to-NDC 4x4 matrices; `PtcFinishPointCloudFile` closes a written file.
