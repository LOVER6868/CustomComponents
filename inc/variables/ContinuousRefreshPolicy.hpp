#pragma once
#include <charconv>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
namespace CustomComponents::Variables::ContinuousRefreshPolicy {
struct Entry { int factor=1; std::optional<int> grant; bool operator==(const Entry&) const=default; };
using Snapshot=std::map<int,Entry>;
inline int ResolvedFactor(std::optional<int> evaluated,const Snapshot& previous,int target){
    if(evaluated)return *evaluated;
    auto it=previous.find(target);
    return it==previous.end()?0:it->second.factor;
}
inline std::string Encode(const Snapshot& values){
    std::string out;
    for(auto [id,value]:values)out+=std::to_string(id)+":"+std::to_string(value.factor)+":"+(value.grant?std::to_string(*value.grant):"x")+";";
    return out;
}
inline Snapshot Decode(std::string_view data){
    Snapshot out;
    auto read=[&](char separator,int& n){auto end=data.find(separator);if(end==data.npos)return false;auto raw=data.substr(0,end);auto parsed=std::from_chars(raw.data(),raw.data()+raw.size(),n);if(parsed.ec!=std::errc{} || parsed.ptr!=raw.data()+raw.size())return false;data.remove_prefix(end+1);return true;};
    while(!data.empty()){int id,factor,grant; if(!read(':',id)||!read(':',factor)||id<0)return {}; std::optional<int> value; if(data.starts_with("x;"))data.remove_prefix(2); else {if(!read(';',grant))return {};value=grant;} if(!out.emplace(id,Entry{factor,value}).second)return {};}
    return out;
}
inline bool NeedsRefresh(const Snapshot& previous,const Snapshot& active){
    // Removed recipients are handled by stock. An untracked active recipient
    // (e.g. old save or first check after migration) is reconciled once.
    for(const auto& [id,value]:active){auto it=previous.find(id);if(it==previous.end()||it->second!=value)return true;}
    return false;
}
}
