#pragma once
#include "ascension/map.hpp"
#include <limits>
namespace asc::transit {
// Player route planning: only supplied observations enter the search.
inline auto plan(const map::Map& world,map::Id from,map::Id to,std::span<const map::Observation> seen){
    return world.start_journey(from,to,seen);
}
// NPC single adjacent leg: consult immutable endpoints/base time only. Validate
// the observed state/version, not the current remote truth. Never auto-reroute.
inline std::optional<map::Journey> plan(const map::Map& geometry,map::Id from,map::Observation seen){
    if(!seen.version || (seen.status!=map::Status::open && seen.status!=map::Status::slow))return {};
    auto* e=geometry.route(seen.edge);
    if(!e || !from || (e->a!=from && e->b!=from))return {};
    auto to=e->a==from?e->b:e->a;map::Journey j;
    j.path.nodes={from,to};j.path.edges={seen.edge};
    j.path.hours=map::U(e->hours)*(seen.status==map::Status::slow?2u:1u)+e->transfer;
    j.node=from;return j;
}
inline map::U due(map::U start,map::U hours) noexcept {
    constexpr auto max=std::numeric_limits<map::U>::max();
    return hours>max-start?max:start+hours;
}
// Exactly one authoritative hour. An accepted path/ETA is not permission to
// teleport: a bridge closing at the midnight phase interrupts before crossing.
inline map::Phase step(const map::Map& world,map::Journey& j){return world.advance_journey(j);}
} // namespace asc::transit
