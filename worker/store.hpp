#pragma once
#include "ascension/slice.hpp"
#include <filesystem>
#include <memory>
namespace asc::store {
using namespace asc::slice;
void save(const std::filesystem::path&,const std::string&,const Session&,const J& receipts,bool migrated=false);
struct Loaded {std::unique_ptr<Session> session; J receipts; bool previous{}, migrated{};};
Loaded load(const std::filesystem::path&,const std::string&,bool previous=false);
}
