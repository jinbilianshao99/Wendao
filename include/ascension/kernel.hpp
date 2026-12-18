#pragma once
#include <array>
#include <compare>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace asc {
using U = std::uint64_t;
using Key = std::pair<U,U>; // client and sequence; both nonzero
U mix(U x) noexcept;
struct Pcg {
    U state{}, inc{};
    static Pcg seeded(U initial, U stream) noexcept;
    std::uint32_t next() noexcept;
    std::uint32_t bounded(std::uint32_t nonzero);
    bool operator==(const Pcg&) const = default;
};
std::string sha256(std::string_view text);
enum class Kind : std::uint8_t { pay, retreat };
struct Command {
    U tick{}, client{}, seq{}, actor{};
    Kind kind{};
    U target{}, amount{}, duration{};
    Key key() const {return {client,seq};}
    auto operator<=>(const Command&) const = default;
};
struct Receipt { bool accepted{}; std::string_view code; U action{},event{}; bool operator==(const Receipt&) const=default; };
struct Reply {Command cmd; Receipt receipt;};
struct GenesisActor {U id{},lifespan_hours{},opening_coins{};};
struct Actor {
    U id{}, born{}, expires{}, balance{}, reserved{}, estate{}, focus{};
    std::optional<U> died;
    bool alive() const {return !died.has_value();}
};
struct Event {U id{},tick{}; std::string_view kind; U actor{},other{},parent{},amount{},action{};};
struct Action {U id{},due{},start_event{}; Command cmd;};
struct Ledger {U event{},from{},to{},amount{};bool estate_credit{};};
class World {
public:
    explicit World(U seed);
    World(U seed,std::span<const GenesisActor> genesis);
    // External clock/control/queries never write the world. Only step commits an hour.
    std::vector<Reply> step(std::span<const Command> intents={});
    U tick() const {return tick_;}
    const std::map<U,Actor>& actors() const {return people_;}
    const auto& events() const {return events_;}
    const auto& ledger() const {return ledger_;}
    const auto& streams() const {return streams_;}
    const auto& pending() const {return actions_;}
    std::string canonical() const;
    std::string digest() const;
    bool valid() const;
private:
    U seed_{},tick_{},next_action_{1},next_entity_{1},genesis_supply_{};
    std::string content_digest_;
    std::map<U,Actor> people_;
    std::map<U,Pcg> streams_;
    std::map<U,Action> actions_;
    std::map<Key,std::pair<Command,Receipt>> committed_;
    // Protocol diagnostics, not world state. A request ID identifies a single immutable
    // command on ingress, even after rejection. Distinct future operations need fresh IDs.
    std::map<Key,std::pair<Command,Receipt>> failed_receipts_;
    std::set<Key> ambiguous_keys_;
    std::vector<Event> events_;
    std::vector<Ledger> ledger_;
    U emit_event(std::string_view kind,U actor,U other=0,U parent=0,U amount=0,U action=0);
    void release(const Action&);
    void reap();
    void finish_due();
    Receipt accept(const Command&);
};
// Host control, not simulation state. A paused request is not submitted or consumed.
class ClockGate {
public:
    explicit ClockGate(World& world):world_(world){}
    void pause() noexcept {paused_=true;}
    void resume() noexcept {paused_=false;}
    std::optional<std::vector<Reply>> advance(std::span<const Command> intents={}) {
        if(paused_)return std::nullopt;
        return world_.step(intents);
    }
private:
    World& world_;bool paused_{};
};
}
