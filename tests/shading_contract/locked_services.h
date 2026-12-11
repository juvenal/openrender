/**
 * tests/shading_contract/locked_services.h
 *
 * CLockedServices (spec 052): a services double that several threads may call at once. CContractServices records every
 * call in a plain vector, so two threads that load shaders against it race on that vector. This class is a
 * CContractForwarder over a CContractServices and serialises the members a shader load, a bind-time init and a texture
 * lookup reach (the variable, DSO, filter, global-id and matrix queries) behind one mutex. It is for the tests of the
 * process-wide loader and arena locks, which must run two loads at the same time without the double being the thing
 * that races; the tests of the per-thread override (installThreadServices) give each thread a double of its own instead.
 */
#ifndef TESTS_SHADING_CONTRACT_LOCKED_SERVICES_H
#define TESTS_SHADING_CONTRACT_LOCKED_SERVICES_H

#include <mutex>

#include "contract_forwarder.h"
#include "contract_services.h"

class CLockedServices : public CContractForwarder {
    public:
        explicit CLockedServices(CContractServices &inner) : CContractForwarder(&inner) {}

        CVariable *retrieveVariable(const char *name) const override {
            std::lock_guard<std::mutex> guard(lock);
            return inner->retrieveVariable(name);
        }
        CDSO *getDSO(const char *name, const char *prototype) override {
            std::lock_guard<std::mutex> guard(lock);
            return inner->getDSO(name, prototype);
        }
        RtFilterFunc getFilter(const char *name) const override {
            std::lock_guard<std::mutex> guard(lock);
            return inner->getFilter(name);
        }
        RtStepFilterFunc getStepFilter(const char *name) const override {
            std::lock_guard<std::mutex> guard(lock);
            return inner->getStepFilter(name);
        }
        int getGlobalID(const char *name) override {
            std::lock_guard<std::mutex> guard(lock);
            return inner->getGlobalID(name);
        }
        openrender::shading::MatrixAnswer getMatrix(const openrender::shading::MatrixRequest &r) const override {
            std::lock_guard<std::mutex> guard(lock);
            return inner->getMatrix(r);
        }
        int numGlobalVariables() const override {
            std::lock_guard<std::mutex> guard(lock);
            return inner->numGlobalVariables();
        }
        CVariable *globalVariable(int i) const override {
            std::lock_guard<std::mutex> guard(lock);
            return inner->globalVariable(i);
        }

    private:
        mutable std::mutex lock;
};

#endif
