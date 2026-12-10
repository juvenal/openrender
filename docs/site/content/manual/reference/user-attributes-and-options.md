---
title: "User Attributes and Options"
---

`Attribute "user"` stores your own data in the attribute state, where it is pushed and popped with `AttributeBegin`/`AttributeEnd`. `Option "user"` stores scene-wide data.

```
Attribute "user" "string specialShaderMode" ["bake"]
Attribute "user" "int shaderSwitch" [1]
Option "user" "string passName" ["beauty"]
```

Shaders read them with `attribute("user:<name>", var)` and `option("user:<name>", var)`; [conditional RIB](/manual/reference/conditional-rib) reads them too.

```
string passName;
option("user:passName", passName);
if (passName == "beauty") {
    ...
}
```
