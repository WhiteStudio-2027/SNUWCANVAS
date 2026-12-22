#pragma once
#include "common.hpp"
#include <optional>
namespace snuw {
inline std::optional<std::string> recordedSeed(const json& value){
 if(!value.is_string()&&!value.is_number_integer())return {};
 auto raw=value.is_string()?value.get<std::string>():value.dump();
 if(raw.empty()||raw.size()>19||raw.find_first_not_of("0123456789")!=std::string::npos)return {};
 try{size_t end=0;auto seed=std::stoll(raw,&end);if(end==raw.size()&&seed>=0)return std::to_string(seed);}catch(...){}
 return {};
}
inline std::optional<std::string> imageRecordedSeed(const json& meta){
 if(!meta.is_object())return {};
 if(meta.contains("result")&&meta["result"].is_object()&&meta["result"].contains("seed")&&!meta["result"]["seed"].is_null())return recordedSeed(meta["result"]["seed"]);
 if(meta.contains("seed"))return recordedSeed(meta["seed"]);
 if(meta.contains("settings")&&meta["settings"].is_object()&&meta["settings"].contains("seed"))return recordedSeed(meta["settings"]["seed"]);
 return {};
}
}
