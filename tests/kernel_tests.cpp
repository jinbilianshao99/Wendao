#include "ascension/kernel.hpp"
#include <catch2/catch_test_macros.hpp>
#include <algorithm>
#include <limits>
#include <stdexcept>

using namespace asc;
namespace {
Command pay(U tick=0,U client=1,U seq=1,U actor=1,U target=2,U coins=4){return {tick,client,seq,actor,Kind::pay,target,coins,1};}
Command retreat(U tick=0,U client=1,U seq=1,U actor=1,U duration=2){return {tick,client,seq,actor,Kind::retreat,0,0,duration};}
std::vector<Reply> step(World& w,std::initializer_list<Command> xs){return w.step(std::span<const Command>(xs.begin(),xs.size()));}
size_t count(const World& w,std::string_view kind){return static_cast<size_t>(std::count_if(w.events().begin(),w.events().end(),[&](const auto& e){return e.kind==kind;}));}
}
TEST_CASE("K1 PCG32 official 42-54 golden words"){
 auto p=Pcg::seeded(42,54);
 for(auto x:{0xa15c02b7U,0x7b47f409U,0xba1d3330U,0x83d2f293U,0xbfa4784bU,0xcbed606eU})REQUIRE(p.next()==x);
}
TEST_CASE("K1 range bounded and resumable state"){
 auto p=Pcg::seeded(123,77);auto original=p;REQUIRE_THROWS_AS(p.bounded(0),std::invalid_argument);REQUIRE(p==original);
 for(unsigned i=0;i<100;++i)REQUIRE(p.bounded(9)<9);Pcg resumed{p.state,p.inc};
 for(unsigned i=0;i<32;i++)REQUIRE(resumed.next()==p.next());
}
TEST_CASE("K1 SHA-256 known padding boundaries"){
 CHECK(sha256("")=="e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
 CHECK(sha256("abc")=="ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
 CHECK(sha256("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq")=="248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
 CHECK(sha256(std::string(1000000,'a'))=="cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
}
TEST_CASE("K1 entity IDs fixed and content order irrelevant"){
 std::vector<GenesisActor> d{{33,7,0},{1,4,5},{9,11,5}};World a(88,d);
 std::reverse(d.begin(),d.end());World b(88,d);CHECK(a.canonical()==b.canonical());REQUIRE(a.valid());
 auto c=pay(0,1,1,1,9,5);step(a,{c});a.step();
 CHECK(a.actors().at(9).balance==10);CHECK(a.actors().at(1).balance==0);CHECK(a.valid());
}
TEST_CASE("K1 bad genesis including monetary overflow refused"){
 const auto M=std::numeric_limits<U>::max();
 for(auto d:std::vector<std::vector<GenesisActor>>{{},{{0,1,1}},{{M,1,1}},{{1,0,0}},{{1,8640001,0}},{{1,1,0},{1,1,0}},{{1,1,M},{2,1,1}}})CHECK_THROWS_AS(World(0,d),std::invalid_argument);
 World max(0,std::array<GenesisActor,1>{{{1,1,M}}});CHECK(max.valid());max.step();max.step();CHECK(max.valid());CHECK(max.actors().at(1).estate==M);
}
TEST_CASE("T01 72h silent vs one hundred reads and pauses"){
 World obs(101),control(101);ClockGate gate(obs);
 for(int i=0;i<72;++i){
   gate.pause();CHECK_FALSE(gate.advance().has_value());if(i<50){(void)obs.digest();(void)obs.digest();}
   CHECK(obs.tick()==control.tick());gate.resume();REQUIRE(gate.advance().has_value());control.step();
 }
 CHECK(obs.tick()==72);CHECK_FALSE(obs.actors().at(3).alive());CHECK(count(obs,"Died")==1);
 CHECK(obs.canonical()==control.canonical());CHECK(obs.streams()==control.streams());CHECK(obs.valid());
}
TEST_CASE("T01 paused clock does not consume a command"){
 World w(42);ClockGate g(w);std::array q{pay()};auto h=w.digest();g.pause();
 REQUIRE_FALSE(g.advance(q));CHECK(w.digest()==h);g.resume();REQUIRE(g.advance(q)->at(0).receipt.accepted);
 CHECK(w.tick()==1);CHECK(w.actors().at(1).reserved==4);
}
TEST_CASE("T02 insufficient balance is a no-effect command"){
 World x(101),control(101);auto before=x.streams();auto rs=step(x,{pay(0,1,1,1,2,13)});control.step();
 REQUIRE(rs.at(0).receipt.code=="INSUFFICIENT");CHECK(x.digest()==control.digest());CHECK(x.streams()==before);
 CHECK(x.actors().at(1).balance==12);CHECK(x.actors().at(1).reserved==0);CHECK(x.ledger().size()==3);
}
TEST_CASE("T02 death outranks completion and new action at same boundary"){
 World x(101);step(x,{retreat(0,1,1,3,2)});x.step();auto rng=x.streams().at(3);
 auto denied=step(x,{retreat(2,1,2,3,1)});x.step();
 CHECK(denied[0].receipt.code=="DEAD");CHECK(x.actors().at(3).died==2);
 CHECK(x.actors().at(3).estate==7);CHECK(count(x,"Died")==1);CHECK(count(x,"RetreatCompleted")==0);
 CHECK(count(x,"CancelledByDeath")==1);CHECK(x.actors().at(3).focus==0);CHECK(x.streams().at(3)==rng);CHECK(x.valid());
}
TEST_CASE("K2 pending pay reserved and then settles once"){
 World x(4);auto c=pay();auto receipts=step(x,{c,c});
 REQUIRE(receipts.size()==2);CHECK(receipts[0].receipt==receipts[1].receipt);
 CHECK(x.actors().at(1).reserved==4);CHECK(x.actors().at(1).balance==12);CHECK(x.pending().size()==1);CHECK(x.valid());
 auto again=step(x,{c});CHECK(again[0].receipt==receipts[0].receipt);CHECK(x.actors().at(1).reserved==0);
 CHECK(x.actors().at(1).balance==8);CHECK(x.actors().at(2).balance==9);CHECK(count(x,"Paid")==1);
 CHECK(x.events().back().parent==receipts[0].receipt.event);CHECK(x.ledger().back().event==x.events().back().id);CHECK(x.valid());
}
TEST_CASE("K2 cancelled payment releases the living sender"){
 World x(7);x.step();step(x,{pay(1,1,1,1,3,5)});CHECK(x.actors().at(1).reserved==5);
 x.step();CHECK(x.actors().at(1).reserved==0);CHECK(x.actors().at(1).balance==12);CHECK(x.actors().at(3).estate==7);
 CHECK(count(x,"Paid")==0);CHECK(x.pending().empty());CHECK(x.valid());
}
TEST_CASE("K2 rejected request cannot poison future valid commands"){
 World x(7),ref(7);step(x,{pay(0,1,1,1,2,99)});ref.step();auto c=pay(1,1,2,1,2,2);
 auto r1=step(x,{c}),r2=step(ref,{c});CHECK(r1[0].receipt==r2[0].receipt);CHECK(x.digest()==ref.digest());
}
TEST_CASE("K2 conflicting command IDs never double execute"){
 World w(9),control(9);auto a=pay(),b=pay(0,1,1,1,2,3);auto v=step(w,{b,a});control.step();
 CHECK(v[0].receipt.code=="ID_CONFLICT");CHECK(v[1].receipt.code=="ID_CONFLICT");CHECK(w.digest()==control.digest());
 World committed(9);auto r=step(committed,{a});auto again=step(committed,{a,b});
 CHECK(again[0].receipt.code=="ID_CONFLICT");CHECK(again[1].receipt==r[0].receipt);CHECK(count(committed,"Paid")==1);
}
TEST_CASE("K2 malformed semantic arguments are no-ops at same boundary"){
 auto c=pay();c.kind=static_cast<Kind>(44);
 for(auto [cmd,err]:std::vector<std::pair<Command,std::string_view>>{
 {pay(1),"STALE_TICK"},{pay(0,0),"BAD_ID"},{pay(0,1,0),"BAD_ID"},{pay(0,1,1,5),"NO_ACTOR"},
 {pay(0,1,1,1,9),"BAD_TARGET"},{pay(0,1,1,1,1),"BAD_ARGUMENT"},{pay(0,1,1,1,2,0),"BAD_ARGUMENT"},
 {retreat(0,1,1,1,0),"BAD_ARGUMENT"},{retreat(0,1,1,1,169),"BAD_ARGUMENT"},{c,"BAD_KIND"}}){
 World w(3),ref(3);auto v=step(w,{cmd});ref.step();CHECK(v[0].receipt.code==err);CHECK(w.canonical()==ref.canonical());
 }
}
TEST_CASE("K2 different commands from busy actor are rejected"){
 World w(99);auto r=step(w,{retreat(0,2,2,2,1),retreat(0,2,1,2,5)});
 CHECK(r[0].receipt.accepted);CHECK(r[1].receipt.code=="BUSY");CHECK(w.pending().size()==1);
}
TEST_CASE("K2 independent random streams: second actor cannot perturb first"){
 World a(42),b(42);auto c=retreat(0,1,1,1,1);step(a,{c});step(b,{c,retreat(0,2,1,2,1)});a.step();b.step();
 CHECK(a.streams().at(1)==b.streams().at(1));CHECK(a.actors().at(1).focus==b.actors().at(1).focus);
 CHECK_FALSE(a.streams().at(2)==b.streams().at(2));
}
TEST_CASE("K2 rejected oversized batch freezes boundary"){
 World w(7);auto before=w.digest();std::vector<Command> q(129,pay());CHECK_THROWS_AS(w.step(q),std::length_error);CHECK(w.digest()==before);
 q.resize(128);auto rs=w.step(q);CHECK(rs.size()==128);CHECK(count(w,"PayStarted")==1);
}
TEST_CASE("K2 mixed multi-seed arrival permutations preserve all authoritative bytes"){
 for(U seed:{101,211,307,401,503,601,701,809,907,1009}){
 World a(seed),b(seed);auto gen=Pcg::seeded(seed,1);
 for(U t=0;t<72;++t){std::vector<Command> q;
   for(U client=1;client<=4;client++){
      U actor=1+gen.bounded(3),amt=gen.bounded(20);auto c=gen.bounded(2)?pay(t,client,t+1,actor,1+actor%3,amt):retreat(t,client,t+1,actor,1+amt);
      q.push_back(c);
   }
   a.step(q);std::reverse(q.begin(),q.end());b.step(q);REQUIRE(a.valid());REQUIRE(b.valid());
 }
 CHECK(a.canonical()==b.canonical());
 }
}

TEST_CASE("K2 exact rejected retry preserves original receipt without poisoning current intents"){
 World a(7),ref(7);auto c=pay(0,1,1,1,2,99);auto first=step(a,{c});
 ref.step();auto retry=step(a,{c});ref.step();CHECK(retry[0].receipt==first[0].receipt);
 CHECK(retry[0].receipt.code=="INSUFFICIENT");CHECK(a.digest()==ref.digest());
 World w(9);auto premature=pay(1);auto early=step(w,{premature});CHECK(early[0].receipt.code=="STALE_TICK");
 CHECK(step(w,{premature})[0].receipt.code=="STALE_TICK");
 auto new_id=pay(2,1,2);CHECK(step(w,{new_id})[0].receipt.accepted);
 World conflict(7),idle(7);step(conflict,{c});idle.step();
 auto changed=retreat(1,1,1,1,1);CHECK(step(conflict,{changed})[0].receipt.code=="ID_CONFLICT");
 idle.step();CHECK(conflict.digest()==idle.digest());
}
