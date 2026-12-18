#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace asc::map {
using Id = std::uint32_t; // region, route, location and pool are separate 1-based domains
using U = std::uint64_t;
enum class Terrain { plain, forest, hills, marsh, mountain };
enum class Resource { water, grain, aura, herb };
enum class Place { village, spring, farm, vein, garden, ruin };
enum class Status { open, slow, closed };
const char* name(Terrain) noexcept;
const char* name(Resource) noexcept;
const char* name(Place) noexcept;
const char* name(Status) noexcept;

struct Region { Id id{}, x{}, y{}; Terrain terrain{}; std::string name; std::vector<Id> locations, routes; };
struct Route { Id id{}, a{}, b{}, hours{}, transfer{}, daily_capacity{}; Status status{}; U version{1}; bool shortcut{}; };
struct Location { Id id{}, region{}; Place kind{}; Id pool{}; std::string name; };
struct Pool { Id id{}, region{}, location{}; Resource kind{}; Id capacity{}, stock{}, base{}, remainder{}; U lost{}, version{1}; };
struct Observation { Id edge{}; Status status{}; U version{}; };  // last-observed status, never refreshed by planning
struct Walk { std::vector<Id> nodes, edges; U hours{}; };
enum class Phase { moving, arrived, blocked };
struct Journey { Walk path; Id node{}; std::size_t leg{}; Id spent{}, budget{}; U elapsed{}; Phase phase{Phase::moving}; };
struct Take { bool ok{}; const char* code{}; Id amount{}; U next_renewal_tick{}; };
struct Intent { U actor{}; Id amount{}; };
struct Allocation { U actor{}; Take receipt{}; };
class Map {
public:
    explicit Map(U seed);
    static Map restore(U seed,std::string_view canonical); // rejects noncanonical or out-of-range saves
    Id spawn() const noexcept { return 1; }
    const std::vector<Region>& regions() const noexcept {return regions_;}
    const std::vector<Route>& routes() const noexcept {return routes_;}
    const std::vector<Location>& locations() const noexcept {return locations_;}
    const std::vector<Pool>& pools() const noexcept {return pools_;}
    const std::vector<std::string>& repairs() const noexcept {return repairs_;}
    const Region* region(Id id) const noexcept;
    const Route* route(Id id) const noexcept;
    const Location* location(Id id) const noexcept;
    const Pool* pool(Id id) const noexcept;
    Id first_pool(Id region,Resource kind) const noexcept; // zero if not present
    bool set_status(Id edge, Status value); // changed only; invalid / same status -> false
    std::vector<Observation> survey(Id region) const;
    std::optional<Walk> path(Id from,Id to) const;  // administrative truth
    std::optional<Walk> known_path(Id from,Id to,std::span<const Observation> known) const; // omits unknown edges
    std::optional<Journey> start_journey(Id from,Id to) const;
    std::optional<Journey> start_journey(Id from,Id to,std::span<const Observation> known) const;
    Phase advance_journey(Journey& j) const; // consumes one hour iff moving; no route -> remain at last legal node
    Take take(Id pool,Id requested,U tick=0); // exact allocation, never silently partial
    std::vector<Allocation> contest(Id pool,std::span<const Intent> intents,U tick); // one intent/actor/batch
    void regrow(U days=1,Id season_bp=10000); // O(pools), same result as constant-season single days
    std::string topology() const; // normalized map definition and edge table
    std::string canonical() const; // full map including stocks, route states, versions and losses
    bool valid() const;
private:
    U seed_{};
    std::vector<Region> regions_;
    std::vector<Route> routes_;
    std::vector<Location> locations_;
    std::vector<Pool> pools_;
    std::vector<std::string> repairs_;
    std::optional<Walk> plan(Id,Id,const std::vector<Status>&) const;
};
} // namespace asc::map
