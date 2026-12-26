// Simulation and campaign storage address the same map-space cells.
// Never offset these by a presentation camera or truncate negative positions.
#pragma once
#include <cmath>
#include <utility>
#include <stdexcept>
namespace top {
inline std::pair<int,int> regionAt(double x,double z) {
    auto cell=[](double p){
        if(!(std::abs(p)<1.e10)) throw std::runtime_error("Invalid campaign coordinate");
        return int(std::floor(p/64));
    };
    return {cell(x),cell(z)};
}
}
