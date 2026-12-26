// Simulation and LAN owners use this identity to reject delayed work after retirement.
// Workers carry only a value ticket and pinned inputs. Only the owner admits results.
#pragma once
#include "../../entities.hpp"
#include "../../fixed_step.hpp"

namespace top {
class SessionLifetime {
    std::uint64_t id_=next_world();
public:
    SessionLifetime()=default;
    SessionLifetime(const SessionLifetime&)=delete;
    SessionLifetime& operator=(const SessionLifetime&)=delete;
    std::uint64_t ticket() const noexcept { return id_; }
    bool accepts(std::uint64_t id) const noexcept {return id && id==id_;}
    void retire() noexcept {id_=0;}
    void restart() {id_=next_world();}
};
inline constexpr auto tickDuration=std::chrono::milliseconds(10);
class SessionClock : public FixedStep {
public:
    SessionClock(): FixedStep(tickDuration,8) {start();}
};
}
