// Package loading and LAN publication share these rules. Visibility grants
// positions only. Contact, private gear and care require separate authority.
#pragma once
#include <stdexcept>
#include <string>
namespace top::range::lan {
enum class Awareness { fog,friendly,all };
struct Visibility {
    Awareness mode=Awareness::fog;
    bool objective=false;
    static Awareness parse(const std::string& name) {
        if(name=="fog") return Awareness::fog;
        if(name=="friendly") return Awareness::friendly;
        if(name=="all") return Awareness::all;
        throw std::runtime_error("network_visibility requires fog, friendly or all: "+name);
    }
};
}
