// Controllers submit checked identities to the single simulation writer.
// The authority supplies permissions and the current revision at admission.
#pragma once
#include "../../entities.hpp"

namespace top {
enum class Admission { accepted, denied, staleTarget, staleRevision, disabled, invalidInput };
struct EntityTarget {
    Handle handle;
    std::uint64_t revision;
    template<class T> Admission check(const Entities<T>& entities,std::uint64_t current,bool permitted) const {
        if(!permitted) return Admission::denied;
        if(!entities.get(handle)) return Admission::staleTarget;
        return revision==current ? Admission::accepted : Admission::staleRevision;
    }
};
}
