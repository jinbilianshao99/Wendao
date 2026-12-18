#pragma once
#include <array>
#include <cstdint>
#include <span>
#include <vector>

// All times are authoritative simulation hours. No OS time, hidden RNG,
// process globals, global World pointer, or separate NPC command executor.
namespace asc::agency {
using Id = std::uint64_t;
using Hour = std::uint64_t;
enum class Verb : std::uint8_t { wait, work, travel, deliver, cultivate, forage, assist, shelter };
struct ActionIntent {
    Verb verb{Verb::wait}; Id target{};
    bool operator==(const ActionIntent&) const = default;
};
struct Factors { int need{}, aspiration{}, promise{}, trust{}, benefit{}, risk{}, duration{}; };
struct Personality { bool loyal{}, cautious{}, short_sighted{}; };
int utility(Factors, Personality={}, unsigned horizon_hours=0) noexcept;
struct Candidate {
    Id id{}; ActionIntent action{}; Factors inputs{}; unsigned horizon_hours{};
    bool known{true}, eligible{true};
    // action is the first step; append at most 2 explicit follow-up steps.
    std::array<ActionIntent,2> tail{}; std::uint8_t tail_count{}; Id goal_ref{};
};
struct Failure {
    ActionIntent action; Id reason{}, version{}; unsigned count{}; Hour due{}, last{};
};
struct Plan {
    Id candidate{}; std::array<ActionIntent,3> steps{};
    std::uint8_t length{}, cursor{}; Id goal_ref{};
};
struct AgentMind {
    Personality personality{};
    Id aspiration{}; std::array<Id,3> short_goals{};
    Plan plan{};
    Hour decision_day{}, last_decision{}; unsigned rounds_today{};
    bool has_decided{};
    std::vector<Failure> failures; // at most 16; only instantiated on failure
};
bool adopt_short_goal(AgentMind&, Id goal);
void retire_goal(AgentMind&, Id goal);
void observed_subject_gone(AgentMind&, Id subject);
enum class Why { selected, no_candidate, quota, duplicate_tick, invalid_candidates };
struct Ranked { Id id{}; int score{}, effective{}; };
struct Decision {
    Why why{Why::no_candidate}; ActionIntent intent{};
    std::array<Ranked,2> top{}; unsigned ranked{}, examined{};
    Hour next_review{}; // normally 6h; observed urgent changes can wake earlier
};
struct Needs { unsigned hunger{}; bool severe_injury{}; };
Decision choose(AgentMind&, std::span<const Candidate> locally_observed, Hour now, Needs={});
// Only after the SAME authoritative action path used by a player returns a
// completed/rejected outcome. Acceptance of a multi-hour action is not completion.
void succeeded(AgentMind&, ActionIntent);
void failed(AgentMind&, ActionIntent, Id reason, Id observed_version, Hour now);
bool observed_change(AgentMind&, ActionIntent, Id new_version, Hour now);
bool plan_step(const AgentMind&, ActionIntent& out) noexcept;

enum class Fact : std::uint8_t { other, debt, contract, tombstone, lineage };
enum class Channel : std::uint8_t { direct, letter, rumor };
enum class Outcome : std::int8_t { none, kept, defaulted };
struct News {
    Id event{}, subject{}; Hour origin{}, arrival{};
    std::uint16_t strength_bp{10000}, salience{50}; std::int16_t valence{};
    std::uint8_t hops{}; Channel channel{Channel::direct};
    Fact fact{Fact::other}; Outcome outcome{Outcome::none}; Id fact_ref{};
    Hour ttl{72}; // direct retention; relayed news capped at 72h from origin
};
struct Memory {
    Id event{}, subject{}; Hour origin{}, received{}, expires{}, last_decay_day{};
    std::uint16_t strength_bp{}, salience{}; std::int16_t valence{}; bool firsthand{};
};
struct Reference { Fact kind{}; Id id{}, subject{}; };
struct Relation { Id subject{}; int trust{}; Hour last_origin{}; Id last_event{}; };
// Legal debt/contract/tombstone registry belongs to the authoritative world;
// this record contains references, not a duplicate source of facts.
struct Social {
    std::vector<Memory> ordinary; // max 32; deterministic salience eviction
    std::vector<Reference> critical; // max 16; caller can resolve world registry by ID
    std::vector<Relation> relations; // one entry per actually witnessed authoritative counterparty
};
// Optional role-template adapter: derive utility inputs from actual local offers,
// goals, first-hand contracts, relationships and surviving evidence. Omit an
// unavailable opportunity entirely instead of leaking a remote price/location.
struct Opportunity {
    Id id{}; ActionIntent action{}; Id goal{}, peer{}, contract{}, news_event{};
    int relief{}, benefit{}, risk{}, duration{};
    unsigned horizon_hours{}; bool locally_perceived{true}, eligible{true};
};
Candidate from_local(const AgentMind&, const Social&, const Opportunity&, Hour now);
enum class Ingest { accepted, confirmed, duplicate, not_arrived, expired, invalid, too_weak };
bool relay(const News& original, News& copy, Hour arrival, unsigned source_reliability_bp);
Ingest receive(Social&, const News&, Hour now);
void decay(Social&, Hour now);
const Memory* belief(const Social&, Id event);
int trust(const Social&, Id subject);
bool knows_ref(const Social&, Fact, Id id);
} // namespace asc::agency
