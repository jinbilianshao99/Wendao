#pragma once
#include "ascension/kernel.hpp"

namespace asc::cult {
inline constexpr U year = 8640, month = 720, denominator = 1000000000000ULL;
enum class Realm : unsigned { mortal, qi, foundation, core, soul };
enum class Manual : unsigned { breath, stillness };
enum class Action : unsigned { idle, practice, rest, breakthrough, seek_teacher };
enum class Outcome : unsigned { none, practice_done, rested, success, failed, taught, died };
enum class Code : unsigned { ok, dead, busy, invalid, insufficient, material, injured, cooldown, pinnacle, duplicate, stale_id, conflict, teacher_unavailable };
struct Request {
    U id{}; Action kind{}; U hours{}; Manual manual{}; unsigned env_bp{}, spirit_bp{}, injury_penalty_bp{};
    bool operator==(const Request&) const = default;
};
struct Pending { Request cmd{}; U start{},due{},start_q{}; unsigned chance_bp{}; };
struct Cultivator {
    U id{}, now{}, expires{}; bool alive{true}, warned{};
    Realm realm{}; unsigned root_bp{}, foundation_bp{}, fatigue_bp{}, teacher_bp{};
    U progress_q{}; std::array<U,2> remainder{}; // per manual, never rounded away at command boundaries
    U injured_until{}, cooldown_until{}, catalysts{}, spent{}, attempts{}, successes{}, failures{}, interrupted{};
    Pcg rng{}; Pending pending{}; Request last{};
};
struct Event {
    Outcome kind{}; U tick{}, actor{}, request{}, actual_hours{}, before_q{}, after_q{}, materials{};
    unsigned chance_bp{}, roll_bp{}; bool has_roll{}; Realm realm{};
};
struct Transition { bool warned{}; U warning_tick{}; std::array<U,2> warning_ticks{}; unsigned warning_count{}; std::array<Event,2> events{}; unsigned count{}; };
Cultivator create(U actor_id,U world_seed,U now=0,U catalysts=0);
U threshold(Realm);
unsigned chance_bp(unsigned foundation_bp,unsigned teacher_bp,unsigned injury_penalty_bp);
Code begin_practice(Cultivator&,U id,U hours,Manual=Manual::breath,unsigned env_bp=10000,unsigned spirit_bp=10000);
Code begin_rest(Cultivator&,U id,U hours);
Code begin_breakthrough(Cultivator&,U id,unsigned injury_penalty_bp=0);
Code seek_teacher(Cultivator&,U id,bool available);
Transition advance_to(Cultivator&,U target);
bool valid(const Cultivator&);
std::string canonical(const Cultivator&);
// Strict inverse of the CULT1 canonical format; throws std::invalid_argument on invalid state.
Cultivator restore(std::string_view text);
std::string_view name(Code); std::string_view name(Outcome); std::string_view name(Realm);
}
