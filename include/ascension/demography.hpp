#pragma once
#include "ascension/cultivation.hpp"

namespace asc::family {
constexpr U child_grain=30, default_cap=52, default_chance_bp=600;
struct Adult {
    U id{}, born{}, genesis_age{}, parent{}, other_parent{}, partner{}, last_birth{}, food{};
    bool living{};
};
struct BirthPlan { U first{},second{},from_first{},from_second{},from_pantry{}; bool operator==(const BirthPlan&) const=default; };
// age at genesis and birth tick are distinct so the unsigned simulation clock need never go negative.
bool eligible(const Adult&,U tick);
bool household(const Adult&,const Adult&);
// Caller supplies co-residents only, with actual alive status as of tick. Re-run protection for a
// region is last_region_birth, committed atomically with the returned resource debit and new child.
std::optional<BirthPlan> plan(U tick,U region,U seed,U population,U pantry,
    std::span<const Adult> residents,U last_region_birth=0,U capacity=default_cap,U chance_bp=default_chance_bp);
}
