// Mutation fixture of Shade_RttiBoundary_Scan: a facade source that casts an engine type. The scan must find this.
struct CEngineBase { virtual ~CEngineBase() = default; };
struct CEngineDerived : CEngineBase {};
CEngineDerived *asDerived(CEngineBase *b) {
    return dynamic_cast<CEngineDerived *>(b);
}
