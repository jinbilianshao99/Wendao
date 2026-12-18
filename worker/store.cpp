#include "store.hpp"
#include "restore.hpp"
#include <sqlite3.h>
#include <algorithm>
#include <charconv>
#include <chrono>
#include <fstream>
#include <system_error>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
#include <sys/file.h>
#endif
namespace asc::store {
namespace fs=std::filesystem;
namespace {
void check(bool v,const char*e){if(!v)throw Error(e);}
void slotname(const std::string&s){check(!s.empty()&&s.size()<=32&&std::all_of(s.begin(),s.end(),[](unsigned char c){return(c>='0'&&c<='9')||(c>='A'&&c<='Z')||(c>='a'&&c<='z')||c=='_';}),"BAD_SLOT");}
std::string utf8(const fs::path&p){auto u=p.u8string();return {u.begin(),u.end()};}
class Db{sqlite3*d=nullptr;public:
 Db(fs::path p,bool write){auto s=utf8(p);int err=sqlite3_open_v2(s.c_str(),&d,write?SQLITE_OPEN_READWRITE|SQLITE_OPEN_CREATE:SQLITE_OPEN_READONLY,nullptr);if(err!=SQLITE_OK){if(d)sqlite3_close(d);throw Error("SAVE_IO");}sqlite3_limit(d,SQLITE_LIMIT_LENGTH,64*1024*1024);}
 ~Db(){sqlite3_close(d);}sqlite3*get(){return d;}
 void exec(const char*sql){check(sqlite3_exec(d,sql,nullptr,nullptr,nullptr)==SQLITE_OK,"SAVE_SQL");}
};
class St {sqlite3_stmt*s=nullptr;public:St(Db&d,const char*q){check(sqlite3_prepare_v2(d.get(),q,-1,&s,nullptr)==SQLITE_OK,"SAVE_SCHEMA");}~St(){sqlite3_finalize(s);}
 void bind(int i,const std::string& v){check(sqlite3_bind_text(s,i,v.data(),int(v.size()),SQLITE_TRANSIENT)==SQLITE_OK,"SAVE_IO");}void put(int i,U v){check(sqlite3_bind_int64(s,i,sqlite3_int64(v))==SQLITE_OK,"SAVE_IO");}
 bool row(){int r=sqlite3_step(s);check(r==SQLITE_ROW||r==SQLITE_DONE,"SAVE_SQL");return r==SQLITE_ROW;}
 std::string str(int i){auto*p=sqlite3_column_text(s,i);return p?std::string(reinterpret_cast<const char*>(p),sqlite3_column_bytes(s,i)):"";}
 void done(){check(!row(),"SAVE_SQL");sqlite3_reset(s);sqlite3_clear_bindings(s);}
};
class SlotLock {public:
#ifdef _WIN32
 HANDLE h=INVALID_HANDLE_VALUE;explicit SlotLock(fs::path p){h=CreateFileW(p.c_str(),GENERIC_WRITE,0,nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);check(h!=INVALID_HANDLE_VALUE,"SLOT_BUSY");}~SlotLock(){CloseHandle(h);}
#else
 int fd=-1;explicit SlotLock(fs::path p){fd=open(p.c_str(),O_CREAT|O_RDWR,0600);check(fd>=0,"SAVE_IO");if(flock(fd,LOCK_EX|LOCK_NB)!=0){close(fd);throw Error("SLOT_BUSY");}}~SlotLock(){close(fd);}
#endif
};
void syncfile(const fs::path&p,bool dir=false){
#ifdef _WIN32
 if(dir)return;auto h=CreateFileW(p.c_str(),GENERIC_WRITE,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);check(h!=INVALID_HANDLE_VALUE,"SAVE_IO");auto ok=FlushFileBuffers(h);CloseHandle(h);check(ok,"SAVE_IO");
#else
 int fd=open(p.c_str(),dir?O_RDONLY|O_DIRECTORY:O_RDONLY);check(fd>=0,"SAVE_IO");int rc=fsync(fd);close(fd);check(rc==0,"SAVE_IO");
#endif
}
void mv(const fs::path&a,const fs::path&b){
#ifdef _WIN32
 check(MoveFileExW(a.c_str(),b.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH),"SAVE_IO");
#else
 fs::rename(a,b);
#endif
}
std::pair<U,U> pointer(const fs::path&p){std::ifstream f(p);if(!f){check(!fs::exists(p),"SAVE_IO");return {0,0};}U a=0,b=0;std::string garbage;check(bool(f>>a>>b)&&a>0&&a>b&&!(f>>garbage),"SAVE_POINTER");return {a,b};}
std::string scalar(Db&d,const char*q){St s(d,q);check(s.row(),"SAVE_SCHEMA");return s.str(0);}
void failat(const char*s){auto p=std::getenv("ASC_TEST_SAVE_FAIL");if(p&&std::string_view(p)==s)throw Error("SAVE_IO");}
std::string integrity(const J&meta,const J&receipts,const J&journal,const std::string&hash){return sha256(meta.dump()+"\n"+receipts.dump()+"\n"+journal.dump()+"\n"+hash);}
fs::path generation(const fs::path&root,const std::string&name,U gen){return root/(name+"."+std::to_string(gen)+".sqlite");}
}
void save(const fs::path&root,const std::string&name,const Session&world,const J&receipts,bool migrated){
 slotname(name);fs::create_directories(root);SlotLock lock(root/(name+".lock"));auto ptr=root/(name+".current");auto [prev,older]=pointer(ptr);U gen=prev+1;check(gen>prev,"SAVE_LIMIT");auto final=generation(root,name,gen);auto tmp=final;tmp+=".tmp";auto pt=ptr;pt+=".tmp";
 std::error_code ec;fs::remove(tmp,ec);auto auth=world.authority();auto hash=sha256(auth.dump());auto actors=std::move(auth["actors"]);auth.erase("actors");J meta={{"seed",world.seed},{"name",world.player_name},{"paused",world.paused},{"revision",world.revision},{"tick",world.tick},{"content","content.m10.sects1"}};
 try{{Db db(tmp,true);db.exec("PRAGMA synchronous=FULL; PRAGMA journal_mode=DELETE; PRAGMA user_version=2; BEGIN IMMEDIATE; CREATE TABLE meta(k TEXT PRIMARY KEY,v TEXT NOT NULL); CREATE TABLE actors(id INTEGER PRIMARY KEY,record TEXT NOT NULL,lastObservedTick INTEGER NULL); CREATE TABLE command_log(n INTEGER PRIMARY KEY,cmd TEXT NOT NULL);");
 St m(db,"INSERT INTO meta VALUES(?,?)");auto kv=[&](std::string k,std::string v){m.bind(1,k);m.bind(2,v);m.done();};kv("info",meta.dump());kv("world",auth.dump());kv("hash",hash);kv("receipts",receipts.dump());kv("seal",integrity(meta,receipts,world.journal,hash));
 St a(db,"INSERT INTO actors(id,record,lastObservedTick) VALUES(?,?,?)");for(auto& actor:actors){a.put(1,actor.at(0).get<U>());a.bind(2,actor.dump());if(!migrated&&actor.at(0)==1)a.put(3,world.tick);a.done();}
 St j(db,"INSERT INTO command_log VALUES(?,?)");U n=0;for(auto&cmd:world.journal){j.put(1,++n);j.bind(2,cmd.dump());j.done();}db.exec("COMMIT;");check(scalar(db,"PRAGMA integrity_check")=="ok","SAVE_CORRUPT");}
 syncfile(tmp);failat("before_generation");mv(tmp,final);syncfile(root,true);failat("before_pointer");{std::ofstream f(pt,std::ios::binary|std::ios::trunc);f.exceptions(std::ios::badbit|std::ios::failbit);f<<gen<<" "<<prev<<"\n";f.close();}syncfile(pt);mv(pt,ptr);syncfile(root,true);if(older)fs::remove(generation(root,name,older),ec);
 }catch(...){fs::remove(tmp,ec);fs::remove(pt,ec);throw;}
}
Loaded load(const fs::path&root,const std::string&name,bool previous){
 slotname(name);auto [cur,prev]=pointer(root/(name+".current"));U gen=previous?prev:cur;check(gen>0,"NO_SAVE");auto file=generation(root,name,gen);check(fs::is_regular_file(file)&&fs::file_size(file)<128*1024*1024,"SAVE_MISSING");
 Db db(file,false);auto version=scalar(db,"PRAGMA user_version");check(version=="1"||version=="2","SAVE_VERSION");check(scalar(db,"PRAGMA quick_check")=="ok","SAVE_CORRUPT");
 J meta,auth,receipts;std::string hash,seal;{St m(db,"SELECT k,v FROM meta");while(m.row()){auto k=m.str(0),v=m.str(1);if(k=="info")meta=J::parse(v);else if(k=="world")auth=J::parse(v);else if(k=="hash")hash=v;else if(k=="seal")seal=v;else if(k=="receipts")receipts=J::parse(v);}}
 const auto content=meta.value("content","");const bool legacy=content=="content.m5.1", prior=content=="content.m6.play1", caravan=content=="content.m7.caravan1";const bool tales=content=="content.m8.tales1";const bool ruins=content=="content.m9.ruins1";check(legacy||prior||caravan||tales||ruins||content=="content.m10.sects1","CONTENT_MISMATCH");
 check(auth.is_object()&&auth.value("format",0)==(legacy?2:(prior?3:(caravan?4:(tales?5:(ruins?6:7))))),"SAVE_VERSION");
 J journal=J::array();{St j(db,"SELECT cmd FROM command_log ORDER BY n");while(j.row()){check(journal.size()<1000000,"SAVE_LIMIT");journal.push_back(J::parse(j.str(0)));}}
 check(integrity(meta,receipts,journal,hash)==seal,"SAVE_CHECKSUM");
 J acts=J::array();{St s(db,version=="1"?"SELECT record,NULL FROM actors ORDER BY id":"SELECT record,lastObservedTick FROM actors ORDER BY id");while(s.row())acts.push_back(J::parse(s.str(0)));}auth["actors"]=std::move(acts);
 check(sha256(auth.dump())==hash,"SAVE_CHECKSUM");std::unique_ptr<Session> session;try{session=restore_projection(auth,meta);}catch(const Error&){throw;}catch(const std::exception&){throw Error("SAVE_CORRUPT");}session->journal=std::move(journal);check(session->journal.size()==session->revision,"SAVE_CHECKSUM");
 auto projection=session->authority();if(legacy||prior||caravan||tales||ruins){projection["play"].erase("sectsEpoch");projection["play"].erase("sects");projection["format"]=6;}if(legacy||prior||caravan||tales){projection["play"].erase("ruinsEpoch");projection["play"].erase("ruins");projection["format"]=5;}if(legacy||prior||caravan){auto& p=projection["play"];p.erase("talesEpoch");p.erase("tales");projection["format"]=4;}if(legacy){projection.erase("play");projection["format"]=2;}else if(prior){projection["format"]=3;auto& play=projection["play"];play.erase("guild");play.erase("freight");play.erase("expansionEpoch");}
 check(sha256(projection.dump())==hash&&session->tick==meta.at("tick").get<U>()&&session->revision==meta.at("revision").get<U>()&&session->paused==meta.at("paused").get<bool>(),"SAVE_DIVERGENCE");
 return {std::move(session),std::move(receipts),previous,version=="1"};
}
}
