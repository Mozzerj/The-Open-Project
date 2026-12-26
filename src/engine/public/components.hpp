// Entity owners translate stable package-local keys into one directory namespace.
// Actor IDs keep their saved values. Other domains use the locked mission's source indices.
#pragma once
#include <cstdint>
namespace top {
enum class Domain : std::uint8_t { character, player, vehicle, object, equipment };
constexpr std::uint64_t componentKey(Domain domain,std::uint32_t local) {
    return (std::uint64_t(domain)<<32)|local;
}
}
