# Contract: the `Geometry` statement's reader

**Spec**: FR-011 | Question Q1 (recommended answer written here).

`void ribParseNamedObject(const char *fileName, const char *objectName, bool *found)` in `src/ri/parse/rib.h`, called by `CRendererContext::loadAndExecuteNamedGeometry` and `CRibGeometryContext::loadNamedGeometry` in place of their line scans.

| Item | Rule |
|---|---|
| Reading | the file is parsed by the ordinary scanner and grammar: plain, gzip, text, binary and mixed; its own tables; included archives expanded |
| Selection | requests are executed only between the `ObjectBegin "objectName"` that matches and its `ObjectEnd`; nested `ObjectBegin`/`ObjectEnd` pairs are counted; the outer pair is not forwarded; the first match wins |
| Outside the object | parsed, not executed; diagnostics suppressed, so a file that loads today without a message loads without one |
| End | the parse stops at the matching `ObjectEnd`; `*found` tells whether the object was found and ended; the callers keep their messages for not found and not ended, and the circular-include stack |
| Text files | an object's statements execute with the same values as today (the text is read, not re-formatted) |
| Removed | `isLineObjectBeginWithName` and `lineStartsWith` and the temporary file; the preview's twin likewise |
