#pragma once
#include "drop_catalog.h"

namespace CollectorSources {
inline std::string TypeKey(std::string value) {
    while(!value.empty()&&value.back()==' ')value.pop_back();
    return value;
}
inline std::vector<std::map<std::string,std::string>> ReadNamedRows(std::istream& input,
    std::initializer_list<const char*> required) {
    std::string line;
    if(!std::getline(input,line))throw std::runtime_error("missing source table");
    if(line.starts_with("\xef\xbb\xbf"))line.erase(0,3);
    const auto header=CollectorDrops::Fields(line);
    std::set<std::string> names;
    for(const auto& name:header)if(name.empty()||!names.insert(name).second)throw std::runtime_error("invalid source table header");
    for(const auto key:required)if(!names.contains(key))throw std::runtime_error("missing source table column");
    std::vector<std::map<std::string,std::string>> result;
    while(std::getline(input,line)) {
        if(line.empty()||line=="\r")continue;
        const auto fields=CollectorDrops::Fields(line);
        if(fields.size()!=header.size())throw std::runtime_error("source table row width mismatch");
        std::map<std::string,std::string> row;
        for(size_t i=0;i<header.size();++i)row.emplace(header[i],fields[i]);
        result.push_back(std::move(row));
    }
    return result;
}
inline std::map<unsigned,std::string> SuperuniqueClasses(std::istream& input) {
    std::map<unsigned,std::string> result;
    for(const auto& row:ReadNamedRows(input,{"Superunique","Class","hcIdx"})) {
        if(row.at("Superunique").empty()||row.at("hcIdx").empty())continue;
        const auto id=CollectorDrops::Number(row.at("hcIdx"));
        if(id>UINT16_MAX||row.at("Class").empty()||!result.emplace(id,row.at("Class")).second)
            throw std::runtime_error("invalid superunique identity catalog");
    }
    if(result.empty())throw std::runtime_error("empty superunique identity catalog");
    return result;
}
// Follow the active type hierarchy: custom gems and runes are excluded too.
// Recipe display names and language-dependent descriptions are never used.
inline std::set<uint32_t> CurrencyCodes(std::istream& misc,std::istream& itemTypes) {
    const auto types=ReadNamedRows(itemTypes,{"Code","Equiv1","Equiv2"});
    std::map<std::string,std::array<std::string,2>> parents;
    for(const auto& row:types) {
        auto key=TypeKey(row.at("Code"));if(key.empty())continue;
        if(!parents.emplace(key,std::array{TypeKey(row.at("Equiv1")),TypeKey(row.at("Equiv2"))}).second)
            throw std::runtime_error("duplicate item type code");
    }
    auto currency=[&](auto&& self,const std::string& key,std::set<std::string> visited)->bool {
        if(key=="gem"||key=="rune")return true;
        if(key.empty())return false;
        if(!visited.insert(key).second||visited.size()>64)throw std::runtime_error("cyclic item type inheritance");
        const auto found=parents.find(key);
        if(found==parents.end())return false;
        return self(self,found->second[0],visited)||self(self,found->second[1],std::move(visited));
    };
    std::set<uint32_t> result;
    for(const auto& row:ReadNamedRows(misc,{"code","type","type2"})) {
        const auto code=CollectorStatues::ParseCode(row.at("code"));
        if(code&&(currency(currency,TypeKey(row.at("type")),{})||currency(currency,TypeKey(row.at("type2")),{})))
            if(!result.insert(CollectorStatues::CanonicalCode(code)).second)throw std::runtime_error("duplicate currency item code");
    }
    if(result.empty())throw std::runtime_error("gem/rune item catalog is empty");
    return result;
}
}
