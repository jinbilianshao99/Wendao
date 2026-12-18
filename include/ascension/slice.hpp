#pragma once
#include "ascension/map.hpp"
#include "ascension/atlas.hpp"
#include "ascension/cultivation.hpp"
#include "ascension/agency.hpp"
#include <nlohmann/json.hpp>
#include <deque>
#include <set>
namespace asc::slice {
using J = nlohmann::json;
struct Citizen {
    cult::Cultivator c;
    agency::AgentMind mind;
    agency::Social social;
    U id{}, parent{}, clan{}, region{}, stores{}, mask{}, due{}, actionID{};
    U bornTick{}, genesisAgeHours{}, otherParent{}, partner{}, lastBirthTick{};
    std::optional<map::Journey> passage; // NPC traversal between boundaries
    agency::ActionIntent job{};
    std::uint32_t role{}; U decade_mask{}, previous_mask{}, last_work{}, last_fail{}, stockouts{};
};
struct Log { U tick{},id{},parent{},region{}; std::string text;};
struct Message {U at{},to{};agency::News news;};
struct Error:std::runtime_error {using std::runtime_error::runtime_error;};
class Session {
public:
    U seed,tick{},revision{},serial{},births{},deaths{},nonwaiting{},issued{},failed{},promotions{},next_id{1001};
    std::string player_name;
    bool paused{true};
    map::Map terrain;
    map::Notebook atlas;
    Citizen player;
    std::vector<Citizen> people;
    std::array<U,33> pantry{},food_made{},food_used{},lastRegionalBirth{};
    std::array<U,8> job_totals{};
    std::map<U,size_t> byid;
    std::set<std::pair<U,size_t>> wake;
    std::vector<Log> feed;
    std::vector<Message> messages;
    J journal=J::array();
    // Authoritative bounded expansion state, not UI state. Default empty for M5 migration.
    J combat=J::object(), market=J::object(), favors=J::object();
    // Additional world rules start prospectively when importing an old save.
    // New rules begin after the save's original simulation horizon on import.
    J sects=J::object(); U sectsEpoch{};
    void sects_day(); void sects_action(const std::string&,const J&); void sects_check()const; J sects_view()const;
    J ruins=J::object(); U ruinsEpoch{};
    void ruins_day(); void ruins_action(const std::string&,const J&); void ruins_check()const; J ruins_view()const;
    J tales=J::object();
    U talesEpoch{};
    void tales_day(); void tales_action(const std::string&, const J&);
    void tales_check() const; J tales_view() const;
    U expansionEpoch{};
    J freight=J::object(), guild=J::object();
    void freight_action(const std::string&,const J&);
    J freight_view() const; void freight_check() const; void freight_day(); void freight_expire();
    void guild_action(const std::string&,const J&);
    J guild_view() const; void guild_check() const; void guild_day();
    U marketEpoch{}; // first simulated midnight strictly after this tick opens the starting stall
    void combat_action(const std::string&,const J&); J combat_view()const; void combat_check()const;
    void market_action(const std::string&,const J&); J market_view()const; void market_check()const; void market_day();
    void favor_action(const std::string&,const J&); void favor_check()const; void favor_expire();
    J favor_view()const; J paths_view(const J& c,const J& m)const;
    explicit Session(U s=101,std::string n="无名散修");
    void advance(U hours); // uninterrupted or fragmented calls give same world.
    void action(const std::string&,const J&,bool record=true);
    J snapshot() const; J annual(unsigned year)const; J authority() const;
    std::string hash() const;
private:
    void note(U region,std::string text,U parent=0); void activate(size_t); void season_day();
    U estimate_qi(U region)const; bool harvest(Citizen&);
    void imprint(Citizen&,Citizen&,U);
};
}
