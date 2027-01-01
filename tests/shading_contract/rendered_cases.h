/**
 * tests/shading_contract/rendered_cases.h
 *
 * The contract cases of the rendered program (test_shading_contract_rendered), one function per file.
 * rendered_main.cpp dispatches on argv[1]; each CTest entry runs one case in a process of its own
 * (GitHub #2: one RiBegin/RiEnd session per process).
 */
#ifndef TESTS_SHADING_CONTRACT_RENDERED_CASES_H
#define TESTS_SHADING_CONTRACT_RENDERED_CASES_H

int caseRealAnswers(bool jit, const char *family);       // case_real_answers.cpp    US3 AS2, US2 AS3, FR-022, SC-003
int caseGatherRequests(bool jit);                        // case_gather_requests.cpp  US6 AS1, FR-010, FR-011
int caseCannedTrace(bool jit);                           // case_canned_trace.cpp     US6 AS1, AS3
int caseNoTracer();                                      // case_no_tracer.cpp        US6 AS3, FR-012
int caseNullObjectAttributes(bool jit);                  // case_null_object.cpp      US3 AS5, FR-027, SC-014
int caseTypeMismatchRealMessage(bool jit);               // case_type_mismatch_real_message.cpp  US3 AS4, FR-026, SC-013 (real side)
int caseLightsourceNoLoopReal(bool jit);                 // case_lightsource_no_loop_real.cpp      US3 AS6, FR-028, SC-014
int caseLightsourceOversized(bool jit);                  // case_lightsource_oversized.cpp         D10: op_lightsource_f must not overrun its scratch
int caseLightsourceRispec(bool jit, const char *family); // case_lightsource_rispec.cpp       GitHub #115: lightsource() follows RISpec 3.2 15.8 in both backends
int caseNullObjectMessages(bool jit);                    // case_null_object_messages.cpp          US3 AS5, FR-027, SC-014
int caseNullObjectGi(bool jit);                          // case_null_object_gi.cpp               GitHub #146: no object for the lighting and GI builtins
int caseStringMessageFar();                              // case_string_message_far.cpp           GitHub #176: a producer string at a far address arrives whole
int caseFloatDestination(bool jit);                      // case_float_destination.cpp             GitHub #121: a value wider than the destination is refused, nothing is written
int caseArrayDestination(bool jit);                      // case_array_destination.cpp            GitHub #505: an array destination is copied in full
int caseSmallerDestination(bool jit);                    // case_smaller_destination.cpp          GitHub #504: a value smaller than the destination is refused, nothing is written
int caseDoubleGlobalsMatchRenderer();                    // case_double_globals.cpp   R10

#endif
