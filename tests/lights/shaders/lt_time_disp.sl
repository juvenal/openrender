/**
 * lt_time_disp(): displacement shader (spec 041, LightService_Reference)
 *
 * A displacement that reads the global `time` and moves nothing (the condition is never true): binding it makes the attributes' used parameters carry the time bit,
 * so complete() range-corrects varying[VARIABLE_TIME] to the shutter interval, which is what a reference batch must not hand out as its time.
 */

displacement
lt_time_disp() {
    if (time > 1.0e9)
        P = P + N;
}
