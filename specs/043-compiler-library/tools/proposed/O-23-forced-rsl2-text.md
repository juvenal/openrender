# The refusal text of a forced RSL 2.0 (O-23, approved by the maintainer; recorded here by T107)

`oshader -std=rsl2 shaders/plastic.sl`, or `OrRslcOptions.language = OR_RSLC_LANGUAGE_RSL2` on a source the detector calls RSL 1:

    <file>(1) Error: RSL 2.0 not supported by this library version: the language level was forced to RSL 2.0

One record, category `language`, severity error, status `OR_STATUS_UNSUPPORTED`, no object. Applied only when the preprocessor reported no
error (a preprocessor error makes the status `OR_STATUS_ERROR`, as for any other source). When the detector itself finds an RSL 2.0 construct, the
refusal names the construct instead: `<file>(<line>) Error: RSL 2.0 not supported by this library version: <phrase>`, with the phrase and the line of
the first construct (research R16). `Compiler_Rsl2Refused` and `Oshader_StdOption` assert only these texts.
