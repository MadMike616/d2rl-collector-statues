#include "statue_drops.h"
#include "drop_catalog.h"
#include "drop_profile.h"
#include "source_profile.h"
#include "expansion_profile.h"
#include "runeword_profile.h"
#include "breakable_profile.h"
#include "source_policy.h"
#include "source_catalog.h"
#include <windows.h>
#include <bcrypt.h>
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <memory>
#include <mutex>
#include <random>
#include <unordered_set>

extern "C" {
uintptr_t CollectorStatuesDropEntry{},CollectorStatuesDropReturn{};
void CollectorStatuesDeath();
uintptr_t CollectorStatuesGambleFullReturn{},CollectorStatuesGambleOfferReturn{},CollectorStatuesGambleIdentifyReturn{};
uintptr_t CollectorStatuesChestReturn{};
uintptr_t CollectorStatuesRunewordReturn{};
void CollectorStatuesRunewordBridge();
uintptr_t CollectorStatuesObjectDamageReturn{},CollectorStatuesRackArmorReturn{},CollectorStatuesRackWeaponReturn{},CollectorStatuesChainReturn{};
void CollectorStatuesObjectDamageBridge();
void CollectorStatuesRackArmorBridge();
void CollectorStatuesRackWeaponBridge();
void CollectorStatuesChainBridge();
uintptr_t CollectorStatuesGambleRefillReturn{},CollectorStatuesGambleRefillSkip{},CollectorStatuesGambleCodeEntry{};
void CollectorStatuesGambleRefillBridge();
void CollectorStatuesChestBridge();
void CollectorStatuesGambleFullBridge();
void CollectorStatuesGambleOfferBridge();
void CollectorStatuesGambleIdentifyBridge();
}

namespace {
using namespace D2RL;
using namespace CollectorDrops;
const PluginContext* dropOwner{};
const InventoryService* dropInventory{};
const ThreadService* dropThreads{};
const DataTableService* dropTables{};
std::atomic<bool> installed{};
uintptr_t activeGameSlot{};
bool(__fastcall* singlePlayer)(){};
void*(__fastcall* findServerUnit)(void*,unsigned,unsigned){};
void*(__fastcall* unitRoom)(void*){};
unsigned(__fastcall* roomLevel)(void*){};
unsigned(__fastcall* localContext)(){};
void*(__fastcall* localPlayer)(unsigned){};
using CreateItemFn=void*(__fastcall*)(void*,uint32_t,void*,int,int,int,int,int,int,int,int);
using PlaceItemFn=void(__fastcall*)(void*,void*,void*,void*,int,int);
CreateItemFn createNativeItem{};
PlaceItemFn placeNativeItem{};
void(__fastcall* setNativeItemFlag)(void*,uint32_t,int){};
int(__fastcall* roomContains)(void*,int,int){};

struct Bank {
    bool ready{};
    std::array<unsigned,CollectorStatues::Count> statueClasses{};
    std::map<unsigned,unsigned> checkpointFloors;
    std::set<unsigned> currencies;
    bool currencyReady{};
    std::set<unsigned> actBosses;
    std::map<unsigned,unsigned> superuniques;
    bool monsterSourcesReady{};
};
struct Catalog { std::map<unsigned,Area> areas;std::array<Bank,3> banks; };
std::atomic<std::shared_ptr<const Catalog>> catalog;
std::mt19937_64 randomEngine;
std::mutex randomMutex;
std::atomic<uint64_t> epoch{1};

bool WinChance(Category category,unsigned denominator) {
    bool natural{};
    {std::lock_guard lock(randomMutex);natural=std::uniform_int_distribution<unsigned>(0,denominator-1)(randomEngine)==0;}
    (void)category;return natural;
}
#ifdef COLLECTOR_STATUES_UNIT_TEST
std::array<std::atomic<uint64_t>,static_cast<size_t>(Category::Count)> eligible{},won{},created{};
std::atomic<uint64_t> failed{};
#endif
// Unit-test observations compile out of the plugin; they do not log or retain
// gameplay metrics in the installed DLL.
enum class Observation { Eligible, Won, Created, Failed };
inline void Observe(Observation event,Category category=Category::Descent) noexcept {
#ifdef COLLECTOR_STATUES_UNIT_TEST
    const auto index=static_cast<unsigned>(category);
    switch(event) {
    case Observation::Eligible:++eligible[index];break;
    case Observation::Won:++won[index];break;
    case Observation::Created:++created[index];break;
    case Observation::Failed:++failed;break;
    }
#else
    (void)event;(void)category;
#endif
}


template<class T> bool Read(const void* pointer,size_t offset,T& value) noexcept {
    if(!pointer)return false;
    SIZE_T copied{};
    return ReadProcessMemory(GetCurrentProcess(),static_cast<const char*>(pointer)+offset,&value,sizeof(T),&copied)
        &&copied==sizeof(T);
}
struct UnitHead { uint32_t type{},classId{},id{}; };
bool Head(const void* unit,UnitHead& head) noexcept {return Read(unit,0,head)&&head.type<=5;}

template<class Function> Function Native(uintptr_t rva) noexcept {
    return reinterpret_cast<Function>(dropOwner->exeBase+rva);
}
bool Offline() noexcept {
    return singlePlayer&&singlePlayer();
}
void* FindUnit(void* game,unsigned type,unsigned id) noexcept {
    return findServerUnit(game,type,id);
}
unsigned Level(void* unit) noexcept {
    void* path{};
    if(!Read(unit,0x38,path)||!path)return 0;
    auto room=unitRoom(unit);
    return room?roomLevel(room):0;
}
void* PlayerOwner(void* unit,void* game) noexcept {
    std::array<void*,8> visited{};
    for(size_t depth=0;unit&&depth<visited.size();++depth) {
        if(std::find(visited.begin(),visited.begin()+depth,unit)!=visited.begin()+depth)return nullptr;
        visited[depth]=unit;
        UnitHead head;
        if(!Head(unit,head))return nullptr;
        if(head.type==0)return FindUnit(game,0,head.id)==unit?unit:nullptr;
        if(head.type!=1)return nullptr;
        // The guarded native ownership helper documents these fields. Read
        // defensively instead of invoking its assertions for unowned monsters.
        void* data{};void* ownerData{};void* ownerGame{};
        uint32_t ownerId{},ownerType{};
        if(!Read(unit,0x10,data)||!Read(data,0x30,ownerData)||!Read(ownerData,0x60,ownerGame)
            ||ownerGame!=game||!Read(ownerData,0x68,ownerId)||!Read(ownerData,0x6c,ownerType)||ownerType>1)
            return nullptr;
        unit=FindUnit(game,ownerType,ownerId);
    }
    return nullptr;
}
void* LocalServerPlayer(void* game) noexcept {
    const auto index=localContext();
    if(index>=8)return nullptr;
    auto client=localPlayer(index);
    UnitHead head;
    if(!Head(client,head)||head.type!=0)return nullptr;
    auto server=FindUnit(game,0,head.id);
    UnitHead serverHead;
    return Head(server,serverHead)&&serverHead.type==0&&serverHead.classId==head.classId?server:nullptr;
}

struct Award {
    void* game{};
    uint64_t generation{};
    unsigned level{},x{},y{},statue{};
    Category category{};
    unsigned sourceId{UINT32_MAX},sourceClass{UINT32_MAX};
    unsigned sourceType{1};
    bool atFeet{};
};
std::mutex queueMutex;
std::array<Award,(CollectorStatues::Count*2>32?CollectorStatues::Count*2:32)> queue;
size_t queueSize{};
bool queued{};

struct Location { void* room{};unsigned x{},y{};bool fallback{}; };
bool ValidLocation(void* room,unsigned level,unsigned x,unsigned y) noexcept {
    return room&&x&&y&&x<=UINT16_MAX&&y<=UINT16_MAX
        &&roomLevel(room)==level&&roomContains(room,static_cast<int>(x),static_cast<int>(y))!=0;
}
bool Position(void* unit,unsigned& x,unsigned& y) noexcept {
    void* path{};uint16_t px{},py{};
    if(!Read(unit,0x38,path)||!Read(path,2,px)||!Read(path,6,py)||!px||!py)return false;
    x=px;y=py;return true;
}
bool ResolveLocation(const Award& award,void* player,Location& result) noexcept {
    // Resolve fresh server units/rooms in this callback. Do not retain a room
    // pointer from the death hook across the queued update.
    if(!award.atFeet&&award.sourceId!=UINT32_MAX) {
        auto source=FindUnit(award.game,award.sourceType,award.sourceId);UnitHead head;
        if(Head(source,head)&&head.type==award.sourceType&&head.id==award.sourceId&&head.classId==award.sourceClass) {
            auto room=unitRoom(source);
            if(ValidLocation(room,award.level,award.x,award.y)) {result={room,award.x,award.y,false};return true;}
        }
    }
    auto room=unitRoom(player);
    if(!award.atFeet&&ValidLocation(room,award.level,award.x,award.y)) {result={room,award.x,award.y,false};return true;}
    unsigned x{},y{};
    if(Position(player,x,y)&&ValidLocation(room,award.level,x,y)) {result={room,x,y,true};return true;}
    return false;
}
enum class SpawnResult { Success,NoItem,InvalidItem,IdentificationFailed,PlacementFailed,NativeException };
__declspec(noinline) SpawnResult SpawnNative(void* game,void* player,unsigned cls,const Location& at) noexcept {
    // POD-only SEH boundary. These native helpers are byte-validated at load.
    __try {
        auto item=createNativeItem(player,cls,game,4,7,1,1,99,0,0,0);
        if(!item)return SpawnResult::NoItem;
        UnitHead head;void* data{};uint32_t quality{},flags{};
        if(!Head(item,head)||head.type!=4||head.classId!=cls||FindUnit(game,4,head.id)!=item
            ||!Read(item,0x10,data)||!Read(data,0,quality)||quality!=7||!Read(data,0x18,flags))return SpawnResult::InvalidItem;
        // The native creator sets IFLAG_IDENTIFIED (0x10). Clear it before
        // room insertion/network publication so the client receives a box.
        setNativeItemFlag(item,0x10,0);
        if(!Read(data,0x18,flags)||(flags&0x10))return SpawnResult::IdentificationFailed;
        placeNativeItem(game,nullptr,item,at.room,static_cast<int>(at.x),static_cast<int>(at.y));
        void* path{};void* actualRoom{};int x{},y{};
        if(!Read(item,0x38,path)||!Read(path,0,actualRoom)||actualRoom!=at.room
            ||!Read(path,0x10,x)||!Read(path,0x14,y)||x!=static_cast<int>(at.x)||y!=static_cast<int>(at.y)
            ||!Read(data,0,quality)||quality!=7||!Read(data,0x18,flags)||(flags&0x10)
            ||!roomContains(actualRoom,x,y))return SpawnResult::PlacementFailed;
        return SpawnResult::Success;
    } __except(EXCEPTION_EXECUTE_HANDLER) {return SpawnResult::NativeException;}
}

// Called only inside the SDK's authoritative game callback. Never mutate
// native loot tables, the game's RNG, or the monster's existing treasure.
void Create(const PluginContext* c,const Award& award) noexcept {
    if(!installed.load())return;
    void* active{};
    if(award.generation!=epoch.load()||!Offline()
        ||!Read(reinterpret_cast<void*>(activeGameSlot),0,active)||active!=award.game)return;
    auto nativePlayer=LocalServerPlayer(active);
    // Ground coordinates must resolve in the victim's level. If the player
    // left that level before this queued update, do not drop into another map.
    if(!nativePlayer||Level(nativePlayer)!=award.level) {Observe(Observation::Failed);return;}
    const auto data=catalog.load();uint8_t bank{};
    const auto statueIndex=CollectorStatues::IndexById(award.statue);
    if(!data||statueIndex==CollectorStatues::Count||!Read(active,0x106,bank)||bank<1||bank>3||!data->banks[bank-1].ready) {Observe(Observation::Failed);return;}
    PlayerHandle player{};
    if(dropInventory->getLocalPlayer(c,&player)!=Inventory::Result::Success) {Observe(Observation::Failed);return;}
    Location location;
    if(!ResolveLocation(award,nativePlayer,location)) {
        Observe(Observation::Failed);c->LogWarn("Collector Statues: ground drop skipped; no current room contains a valid drop position.");return;
    }
    const auto result=SpawnNative(active,nativePlayer,data->banks[bank-1].statueClasses[statueIndex],location);
    if(result==SpawnResult::Success) {
        Observe(Observation::Created,award.category);
    } else {
        Observe(Observation::Failed);
        char message[192]{};
        std::snprintf(message,sizeof(message),"Collector Statues: statue %u native ground creation failed (stage %u, level %u).",
            award.statue,static_cast<unsigned>(result),award.level);
        c->LogWarn(message);
        if(result!=SpawnResult::NoItem) {
            installed.store(false);
            c->LogError("Collector Statues: further drops disabled after an unexpected native item state; restart after checking the drop data and log.");
        }
    }
}
void __cdecl PumpDrops(const PluginContext* c,void*) noexcept {
    for(;;) {
        Award award;
        {
            std::lock_guard lock(queueMutex);
            if(!queueSize) {queued=false;return;}
            award=queue[0];
            for(size_t i=1;i<queueSize;++i)queue[i-1]=queue[i];
            --queueSize;
        }
        Create(c,award);
    }
}
void QueueAward(const Award& award) noexcept {
    std::lock_guard lock(queueMutex);
    if(queueSize==queue.size()) {Observe(Observation::Failed);return;}
    queue[queueSize++]=award;
    if(queued)return;
    if(dropThreads->runOnGameThread(dropOwner,PumpDrops,nullptr)==Threads::Result::Success)queued=true;
    else {--queueSize;Observe(Observation::Failed);}
}


std::filesystem::path LevelFile(const PluginContext* c) {
    for(const auto root:{c->modDirectory,c->scopeRootDirectory}) {
        if(!root||!*root)continue;
        const std::filesystem::path base(root);
        const auto direct=base/L"data/global/excel/levels.txt";
        if(std::filesystem::is_regular_file(direct))return direct;
        if(c->activeMod&&*c->activeMod) {
            const auto mod=std::filesystem::path(std::u8string_view(reinterpret_cast<const char8_t*>(c->activeMod)));
            const auto package=std::filesystem::path(mod.native()+L".mpq");
            for(const auto candidate:{base/package,base/mod/package,base/L"mods"/mod/package}) {
                const auto nested=candidate/L"data/global/excel/levels.txt";
                if(std::filesystem::is_regular_file(nested))return nested;
            }
        }
    }
    throw std::runtime_error("active mod levels.txt not found");
}
void __cdecl Refresh(const PluginContext* c,const Lifecycle::DataTablesLoadedEvent*,void*) noexcept {
    catalog.store(nullptr);
    try {
        auto next=std::make_shared<Catalog>();
        std::ifstream input(LevelFile(c));
        next->areas=ReadAreas(input);
        std::ifstream uniques(LevelFile(c).parent_path()/L"uniqueitems.txt");
        ValidateRepeatableStatues(uniques);
        std::set<uint32_t> currencyCodes;
        try {
            std::ifstream misc(LevelFile(c).parent_path()/L"misc.txt");
            std::ifstream types(LevelFile(c).parent_path()/L"itemtypes.txt");
            currencyCodes=CollectorSources::CurrencyCodes(misc,types);
        } catch(const std::exception&) {
            c->LogWarn("Collector Statues: Cube rewards unavailable; the active gem/rune type catalog could not be validated.");
        }
        unsigned readyCount{};
        std::map<unsigned,std::string> superuniqueNames;
        try {
            std::ifstream supers(LevelFile(c).parent_path()/L"superuniques.txt");
            superuniqueNames=CollectorSources::SuperuniqueClasses(supers);
        } catch(...) {c->LogWarn("Collector Statues: superunique rewards unavailable; active superuniques.txt could not be validated.");}
        for(unsigned bank=1;bank<=3;++bank) {
            auto& current=next->banks[bank-1];
            bool valid=true;
            const auto dataBank=static_cast<DataTables::Bank>(bank);
            for(size_t index=0;index<CollectorStatues::Count;++index) {
                DataTables::RowView row{.structSize=DataTables::RowViewSize};
                const auto code=CollectorStatues::Definitions[index].code;
                auto found=dropTables->findRowByCode(c,dataBank,DataTables::TableId::Items,code,&row);
                if(found==DataTables::Result::NotFound&&(code>>24)==' ')
                    found=dropTables->findRowByCode(c,dataBank,DataTables::TableId::Items,code&0x00ffffffu,&row);
                if(found!=DataTables::Result::Success||row.bank!=dataBank||row.tableId!=DataTables::TableId::Items) {valid=false;break;}
                current.statueClasses[index]=row.rowIndex;
            }
            if(!valid)continue;
            current.currencyReady=!currencyCodes.empty();
            for(const auto code:currencyCodes) {
                DataTables::RowView row{.structSize=DataTables::RowViewSize};
                auto result=dropTables->findRowByCode(c,dataBank,DataTables::TableId::Items,code,&row);
                if(result==DataTables::Result::NotFound&&(code>>24)==' ')
                    result=dropTables->findRowByCode(c,dataBank,DataTables::TableId::Items,code&0xffffffu,&row);
                if(result!=DataTables::Result::Success||row.bank!=dataBank||row.tableId!=DataTables::TableId::Items) {
                    current.currencyReady=false;break;
                }
                current.currencies.insert(row.rowIndex);
            }
            // MonStats compiled layout: u16 class ID, char identifier[48],
            // total 0x1FC bytes. Match names, not assumed appended row IDs.
            DataTables::TableView monsters{.structSize=DataTables::TableViewSize};
            if(dropTables->getTable(c,dataBank,DataTables::TableId::MonStats,&monsters)!=DataTables::Result::Success
                ||monsters.rowSize!=0x1fc||!monsters.rows||monsters.bank!=dataBank
                ||monsters.tableId!=DataTables::TableId::MonStats||monsters.rowCount>65536)continue;
            std::array<unsigned,6> bosses{};
            std::map<std::string,unsigned> monsterNames;
            for(unsigned i=0;i<monsters.rowCount;++i) {
                const auto row=static_cast<const char*>(monsters.rows)+static_cast<size_t>(i)*monsters.rowSize;
                uint16_t cls{};std::memcpy(&cls,row,2);
                const auto end=static_cast<const char*>(std::memchr(row+2,0,48));
                if(!end)continue;
                const std::string name(row+2,static_cast<size_t>(end-row-2));
                if(!name.empty()&&(cls!=i||!monsterNames.emplace(name,cls).second)) {valid=false;break;}
                if(CollectorSources::CampaignBoss(name))current.actBosses.insert(cls);
                const auto floor=CheckpointFloor(name);
                if(!floor)continue;
                if(cls!=i||!current.checkpointFloors.emplace(cls,floor).second) {valid=false;break;}
                ++bosses[floor/10-1];
            }
            for(auto count:bosses)if(count!=54)valid=false;
            current.monsterSourcesReady=current.actBosses.size()==5;
            for(const auto& [id,name]:superuniqueNames) {
                if(CollectorSources::ExcludedMonster(name))continue;
                const auto found=monsterNames.find(name);
                if(found==monsterNames.end()) {current.superuniques.clear();break;}
                current.superuniques.emplace(id,found->second);
            }
            // Confirm each source level ID exists in the active compiled bank.
            for(const auto& [id,area]:next->areas) {
                (void)area;
                DataTables::RowView row{.structSize=DataTables::RowViewSize};
                if(dropTables->findRowById(c,dataBank,DataTables::TableId::Levels,id,&row)!=DataTables::Result::Success
                    ||row.rowSize!=0x18c||row.bank!=dataBank||row.tableId!=DataTables::TableId::Levels) {valid=false;break;}
            }
            current.ready=valid;
            if(valid)++readyCount;
        }
        if(!readyCount)throw std::runtime_error("compiled statue, checkpoint or level tables do not match");
        catalog.store(std::move(next));
        char message[192]{};std::snprintf(message,sizeof(message),"Collector Statues: drop catalog ready (%zu registered statues; 60 floors, six checkpoint sets, five separate acts, Cow Level and eight classes).",CollectorStatues::Count);
        c->LogInfo(message);
    } catch(const std::exception& error) {
        char message[240]{};std::snprintf(message,sizeof(message),"Collector Statues: natural drops disabled: %s.",error.what());
        c->LogWarn(message);
    } catch(...) {c->LogWarn("Collector Statues: natural drop catalog could not be loaded.");}
}

template<size_t N> bool Match(const PluginContext* c,uintptr_t rva,const std::array<uint8_t,N>& bytes) noexcept {
    return c->CheckExpectedBytes(rva,bytes.data(),static_cast<uint32_t>(N));
}

using ChestFn=int(__fastcall*)(void*);
using CubeFn=void*(__fastcall*)(void*,void*,void*,void*);
using GambleFullFn=void(__fastcall*)(void*,void*,void*,void*);
using GambleOfferFn=void*(__fastcall*)(void*,void*,int,int,void*);
using PriceFn=int(__fastcall*)(void*,void*,unsigned,void*,unsigned,unsigned);
using IdentifyFn=void(__fastcall*)(void*,void*,void*,unsigned);
using RackDropFn=void*(__fastcall*)(void*,void*,void*,int,unsigned,void*);
using ApplyRunewordFn=int(__fastcall*)(void*,void*,unsigned);
CubeFn originalCube{};
ChestFn shrineOperation{};
ChestFn rackArmorOperation{},rackWeaponOperation{},explodingOperation{};
RackDropFn originalRackArmor{},originalRackWeapon{};
ApplyRunewordFn originalApplyRuneword{};
int(__fastcall* originalChainExplosion)(void*){};
GambleFullFn originalGambleFull{};
GambleOfferFn originalGambleOffer{};
PriceFn originalPrice{};
IdentifyFn originalIdentify{};
void*(__fastcall* firstItem)(void*){};
void*(__fastcall* nextItem)(void*){};
void*(__fastcall* unitInventory)(void*){};
int(__fastcall* itemStat)(void*,int,int){};
bool(__fastcall* nativeTerrorized)(void*){};
std::atomic<bool> chestEnabled{},cubeEnabled{},gambleEnabled{},terrorEnabled{},shrineEnabled{};
std::atomic<bool> rackEnabled{},breakableEnabled{},runewordEnabled{},monsterSourcesEnabled{};
thread_local bool observingChest{},observingCube{};
struct RackScope { void* game{};bool produced{}; };
struct ExplosionScope { void* game{};void* player{};unsigned sourceId{}; };
thread_local RackScope rackScope;
thread_local ExplosionScope explosionScope;
thread_local bool observingRuneword{};
// Reapplying one completion can clear/reestablish the native runeword flag.
// Count each authoritative (base, final inserted rune) pair once per game,
// including losing rolls. New runes on a reused base remain separate crafts.
std::mutex completionMutex;
std::unordered_set<uint64_t> runewordCompletions;
bool ClaimRunewordCompletion(uint64_t generation,unsigned target,unsigned rune) noexcept {
    try {
        std::lock_guard lock(completionMutex);
        if(generation!=epoch.load())return false;
        return runewordCompletions.insert((static_cast<uint64_t>(target)<<32)|rune).second;
    } catch(...) {return false;}
}
struct GambleGeneration {
    void* game{};void* npc{};
    uint64_t generation{};
    std::array<unsigned,CollectorStatues::Count> pending{};
    size_t count{},next{};
};
thread_local GambleGeneration gambleGeneration;

bool CurrentGame(void* game) noexcept {
    void* active{};
    return installed.load()&&game&&Offline()&&Read(reinterpret_cast<void*>(activeGameSlot),0,active)&&active==game;
}
const Bank* ActiveBank(void* game,const std::shared_ptr<const Catalog>& data) noexcept {
    uint8_t bank{};
    return data&&Read(game,0x106,bank)&&bank>=1&&bank<=3&&data->banks[bank-1].ready?&data->banks[bank-1]:nullptr;
}
const CollectorStatues::Definition* GambleDefinition(void* item,bool requireUnique=true) noexcept {
    UnitHead head;uint8_t bank{};void* itemData{};unsigned quality{};
    const auto data=catalog.load();
    if(!data||!Head(item,head)||head.type!=4||!Read(item,0x1bd,bank)||bank<1||bank>3
        ||!data->banks[bank-1].ready||!Read(item,0x10,itemData)||!Read(itemData,0,quality)||(requireUnique&&quality!=7))return nullptr;
    for(size_t i=0;i<CollectorStatues::Count;++i)
        if(data->banks[bank-1].statueClasses[i]==head.classId
            &&CollectorStatues::Definitions[i].drop.source==CollectorStatues::Source::Gamble)
            return &CollectorStatues::Definitions[i];
    return nullptr;
}
Category EventCategory(CollectorStatues::Source source) noexcept {
    switch(source) {
    case CollectorStatues::Source::Chest:return Category::Chest;
    case CollectorStatues::Source::Cube:return Category::Cube;
    case CollectorStatues::Source::Shrine:return Category::Shrine;
    case CollectorStatues::Source::Rack:return Category::Rack;
    case CollectorStatues::Source::Breakable:return Category::Breakable;
    case CollectorStatues::Source::Runeword:return Category::Runeword;
    default:return Category::Gamble;
    }
}
void RollEvent(CollectorStatues::Source source,void* game,void* player,void* origin=nullptr) noexcept {
    if(!CurrentGame(game))return;
    try {
        const auto data=catalog.load();UnitHead playerHead;
        if(!ActiveBank(game,data)||!Head(player,playerHead)||playerHead.type!=0
            ||FindUnit(game,0,playerHead.id)!=player||LocalServerPlayer(game)!=player)return;
        const auto level=Level(player);uint8_t difficulty{};
        if(!level||!Read(game,0x104,difficulty)||difficulty>2)return;
        const auto category=EventCategory(source);
        for(const auto& definition:CollectorStatues::Definitions) {
            const auto& rule=definition.drop;
            if(rule.source!=source||(rule.hellOnly&&difficulty!=2))continue;
            Observe(Observation::Eligible,category);
            if(!WinChance(category,rule.denominator))continue;
            Observe(Observation::Won,category);
            Award award{game,epoch.load(),level,0,0,definition.id,category};
            award.atFeet=true;
            if(origin) {
                UnitHead head;void* path{};unsigned x{},y{};
                if(!Head(origin,head)||head.type!=2||FindUnit(game,2,head.id)!=origin
                    ||Level(origin)!=level||!Read(origin,0x38,path)||!Read(path,8,x)||!Read(path,12,y))continue;
                award.sourceType=2;award.sourceId=head.id;award.sourceClass=head.classId;
                award.x=x;award.y=y;award.atFeet=false;
            }
            QueueAward(award);
        }
    } catch(...) {Observe(Observation::Failed);}
}
bool IsTerrorized(void* monster) noexcept {
    if(!terrorEnabled.load()||!nativeTerrorized)return false;
    __try {return nativeTerrorized(monster);}
    __except(EXCEPTION_EXECUTE_HANDLER) {
        terrorEnabled.store(false);
        if(dropOwner)dropOwner->LogWarn("Collector Statues: Terror Zone rewards disabled after a native state-query fault.");
        return false;
    }
}
struct CubeSnapshot {
    std::array<CollectorSources::CubeItem,256> values{};
    size_t count{};bool valid{};
    auto Items() const noexcept {return std::span(values.data(),count);}
};
// This small POD-only boundary isolates optional native discovery faults.
bool ReadCube(void* game,void* player,const Bank& bank,CubeSnapshot& result) noexcept {
    __try {
        auto inv=unitInventory(player);unsigned magic{};
        if(!Read(inv,0,magic)||magic!=0x01020304)return false;
        auto item=firstItem(inv);
        std::array<unsigned,512> visited{};size_t visitedCount{};
        while(item) {
            UnitHead head;unsigned mode{},quantity{};uint8_t page{};void* itemData{};
            if(!Head(item,head)||head.type!=4||FindUnit(game,4,head.id)!=item||visitedCount==visited.size())return false;
            for(size_t i=0;i<visitedCount;++i)if(visited[i]==head.id)return false;
            visited[visitedCount++]=head.id;
            if(!Read(item,12,mode)||!Read(item,0x10,itemData)||!Read(itemData,0x55,page))return false;
            if(mode==0&&page==3) {
                if(result.count==result.values.size())return false;
                const auto stat=itemStat(item,70,0);
                if(stat<0)return false;
                quantity=stat>0?static_cast<unsigned>(stat):1;
                result.values[result.count++]={head.id,head.classId,quantity,bank.currencies.contains(head.classId)};
            }
            item=nextItem(item);
        }
        result.valid=true;return true;
    } __except(EXCEPTION_EXECUTE_HANDLER) {return false;}
}
bool BeginObjectEvent(void* operation,void*& game,void*& player,void*& object,UnitHead& identity,unsigned& mode,uint8_t& operationKind) noexcept {
    UnitHead playerHead;void* objectData{};void* record{};
    return !observingChest&&(chestEnabled.load()||shrineEnabled.load()||rackEnabled.load()||breakableEnabled.load())&&Read(operation,0,game)&&CurrentGame(game)
        &&Read(operation,8,object)&&Read(operation,16,player)&&Head(player,playerHead)&&playerHead.type==0
        &&FindUnit(game,0,playerHead.id)==player&&Head(object,identity)&&identity.type==2
        &&FindUnit(game,2,identity.id)==object&&Read(object,12,mode)&&mode==0
        &&Read(object,0x10,objectData)&&Read(objectData,0,record)&&Read(record,0x15e,operationKind)
        &&((chestEnabled.load()&&CollectorSources::Chest(identity.classId,operationKind))||(shrineEnabled.load()&&operationKind==2)
            ||(rackEnabled.load()&&(operationKind==19||operationKind==20))
            ||(breakableEnabled.load()&&CollectorSources::Breakable(identity.classId,operationKind)));
}
__declspec(noinline) void* CreateGambleOffer(void* game,void* npc,unsigned id,const Bank& bank) noexcept {
    __try {
        const auto index=CollectorStatues::IndexById(id);
        if(index==CollectorStatues::Count)return nullptr;
        const auto cls=bank.statueClasses[index];
        auto item=createNativeItem(npc,cls,game,4,7,1,1,99,0,0,0);
        if(!item)return nullptr;
        UnitHead head;void* data{};unsigned quality{},flags{};
        if(Head(item,head)&&head.type==4&&head.classId==cls&&FindUnit(game,4,head.id)==item
            &&Read(item,0x10,data)&&Read(data,0,quality)&&quality==7) {
            setNativeItemFlag(item,0x10,0);
            if(Read(data,0x18,flags)&&!(flags&0x10))return item;
        }
        gambleEnabled.store(false);
        dropOwner->LogError("Collector Statues: gambling rewards disabled after an unexpected native item state.");
        return nullptr;
    } __except(EXCEPTION_EXECUTE_HANDLER) {
        gambleEnabled.store(false);
        dropOwner->LogError("Collector Statues: gambling rewards disabled after a native creation fault.");return nullptr;
    }
}

bool InstallSources(const PluginContext* c) noexcept;
}

extern "C" int __fastcall CollectorStatuesChestDispatch(void* operation,ChestFn handler) noexcept {
    if(!handler)return 0;
    void *game{},*player{},*object{};UnitHead identity;unsigned before{};uint8_t operationKind{};
    const bool observe=BeginObjectEvent(operation,game,player,object,identity,before,operationKind)
        &&(operationKind!=2||handler==shrineOperation)
        &&(operationKind!=19||handler==rackArmorOperation)&&(operationKind!=20||handler==rackWeaponOperation)
        &&(operationKind!=7||handler==explodingOperation);
    // Operations 3 and 5 may select separate native handlers. Their dispatcher
    // ABI and object layouts are validated; observe the selected original once
    // rather than assuming both table entries alias the barrel function.
    const bool isBreakable=CollectorSources::Breakable(identity.classId,operationKind);
    const auto previousRack=rackScope;const auto previousExplosion=explosionScope;
    if(observe&&(operationKind==19||operationKind==20))rackScope={game,false};
    if(observe&&operationKind==7)explosionScope={game,player,identity.id};
    const auto previous=observingChest;observingChest=true;
    const auto result=handler(operation);
    observingChest=previous;
    const bool produced=rackScope.produced;
    rackScope=previousRack;explosionScope=previousExplosion;
    if(observe&&CurrentGame(game)) {
        UnitHead after;unsigned mode{};
        auto current=FindUnit(game,2,identity.id);
        if(Head(current,after)&&Read(current,12,mode)) {
            const bool same=after.type==2&&after.id==identity.id&&after.classId==identity.classId;
            if(operationKind==2) {
                if(CollectorSources::ActivatedShrine(before,mode,result,same))RollEvent(CollectorStatues::Source::Shrine,game,player,current);
            } else if(operationKind==19||operationKind==20) {
                if(rackEnabled.load()&&same&&before==0&&mode==2&&result==1&&produced)
                    RollEvent(CollectorStatues::Source::Rack,game,player,current);
            } else if(isBreakable) {
                if(breakableEnabled.load()&&result==1&&CollectorSources::OpenedChest(before,mode,same))
                    RollEvent(CollectorStatues::Source::Breakable,game,player,current);
            } else if(CollectorSources::OpenedChest(before,mode,same))RollEvent(CollectorStatues::Source::Chest,game,player,current);
        }
    }
    return result;
}
void* RackDrop(RackDropFn original,void* game,void* room,void* coordinates,int quality,unsigned flags,void* item) noexcept {
    auto result=original?original(game,room,coordinates,quality,flags,item):nullptr;
    UnitHead head;
    if(rackEnabled.load()&&rackScope.game==game&&CurrentGame(game)&&Head(result,head)&&head.type==4
        &&FindUnit(game,4,head.id)==result)rackScope.produced=true;
    return result;
}
extern "C" void* __fastcall CollectorStatuesRackArmor(void* game,void* room,void* coordinates,int quality,unsigned flags,void* item) noexcept {
    return RackDrop(originalRackArmor,game,room,coordinates,quality,flags,item);
}
extern "C" void* __fastcall CollectorStatuesRackWeapon(void* game,void* room,void* coordinates,int quality,unsigned flags,void* item) noexcept {
    return RackDrop(originalRackWeapon,game,room,coordinates,quality,flags,item);
}
// The exact native caller has already checked class/range/mode 0 and
// changed the child to mode 1. Observe the recursive operation, leaving
// that activation and the mode setter itself entirely native.
extern "C" int __fastcall CollectorStatuesChainExplosion(void* operation) noexcept {
    if(!originalChainExplosion)return 0;
    UnitHead before;unsigned mode{},operationClass{};void *game{},*object{},*player{};
    const auto scope=explosionScope;const auto generation=epoch.load();
    const bool observe=breakableEnabled.load()&&scope.game&&CurrentGame(scope.game)
        &&Read(operation,0,game)&&game==scope.game&&Read(operation,8,object)
        &&Read(operation,16,player)&&player==scope.player&&LocalServerPlayer(game)==player
        &&Read(operation,32,operationClass)&&operationClass==11
        &&Head(object,before)&&before.type==2&&before.classId==11&&before.id!=scope.sourceId
        &&FindUnit(game,2,before.id)==object&&Read(object,12,mode)&&mode==1;
    const auto result=originalChainExplosion(operation);
    if(observe&&generation==epoch.load()&&CurrentGame(game)) {
        auto current=FindUnit(game,2,before.id);UnitHead after;unsigned next{};
        if(current==object&&Head(current,after)&&after.type==2&&after.classId==before.classId&&after.id==before.id
            &&Read(current,12,next)&&next==1)RollEvent(CollectorStatues::Source::Breakable,game,player,current);
    }
    return result;
}
bool ItemFlags(void* game,unsigned id,UnitHead& head,void*& item,void*& data,unsigned& flags) noexcept {
    item=FindUnit(game,4,id);
    return Head(item,head)&&head.type==4&&head.id==id&&Read(item,0x10,data)&&Read(data,0x18,flags);
}
// The adapter supplies the manual caller's player from R14. The game has
// already inserted the rune; this observes only its native apply operation.
extern "C" int __fastcall CollectorStatuesApplyRuneword(void* target,void* inserted,unsigned argument,void* player) noexcept {
    if(!originalApplyRuneword)return 0;
    const auto generation=epoch.load();UnitHead before,rune;void* game{};void* data{};unsigned beforeFlags{};
    const bool observe=!observingRuneword&&runewordEnabled.load()
        &&Read(reinterpret_cast<void*>(activeGameSlot),0,game)&&CurrentGame(game)&&LocalServerPlayer(game)==player
        &&Head(target,before)&&before.type==4&&FindUnit(game,4,before.id)==target
        &&Head(inserted,rune)&&rune.type==4&&FindUnit(game,4,rune.id)==inserted
        &&Read(target,0x10,data)&&Read(data,0x18,beforeFlags)&&!(beforeFlags&0x04000000u);
    const auto previous=observingRuneword;observingRuneword=true;
    const auto result=originalApplyRuneword(target,inserted,argument);
    observingRuneword=previous;
    if(observe&&generation==epoch.load()&&CurrentGame(game)&&LocalServerPlayer(game)==player) {
        UnitHead after;void *current{},*currentData{};unsigned afterFlags{};
        const bool same=ItemFlags(game,before.id,after,current,currentData,afterFlags)&&current==target&&currentData==data
            &&after.id==before.id&&after.classId==before.classId;
        if(CollectorSources::CompletedRuneword(beforeFlags,afterFlags,result,same)) {
            const bool first=ClaimRunewordCompletion(generation,before.id,rune.id);
            if(first)RollEvent(CollectorStatues::Source::Runeword,game,player);
        }
    }
    return result;
}
extern "C" void* __fastcall CollectorStatuesCube(void* game,void* player,void* recipe,void* matches) noexcept {
    if(!originalCube)return nullptr;
    const auto data=catalog.load();const auto bank=ActiveBank(game,data);UnitHead playerHead;
    CubeSnapshot before,after;
    const bool observe=!observingCube&&cubeEnabled.load()&&CurrentGame(game)&&bank&&bank->currencyReady
        &&Head(player,playerHead)&&playerHead.type==0&&FindUnit(game,0,playerHead.id)==player
        &&ReadCube(game,player,*bank,before);
    const auto previous=observingCube;observingCube=true;
    auto result=originalCube(game,player,recipe,matches);
    observingCube=previous;
    if(observe&&CurrentGame(game)&&ReadCube(game,player,*bank,after)) {
        UnitHead output;
        const bool known=Head(result,output)&&output.type==4&&FindUnit(game,4,output.id)==result;
        const auto outcome=CollectorSources::EvaluateCube(before.Items(),after.Items(),known,
            known&&bank->currencies.contains(output.classId));
        if(outcome.completed&&!outcome.currencyConversion)RollEvent(CollectorStatues::Source::Cube,game,player);
    }
    return result;
}
extern "C" void __fastcall CollectorStatuesGambleFull(void* game,void* npc,void* player,void* vendor) noexcept {
    if(!originalGambleFull)return;
    auto previous=gambleGeneration;gambleGeneration={};
    if(gambleEnabled.load()&&CurrentGame(game)) {
        const auto data=catalog.load();UnitHead who;uint8_t difficulty{};
        if(ActiveBank(game,data)&&Head(player,who)&&who.type==0&&FindUnit(game,0,who.id)==player
            &&Read(game,0x104,difficulty)&&difficulty<=2) {
            gambleGeneration.game=game;gambleGeneration.npc=npc;gambleGeneration.generation=epoch.load();
            for(const auto& definition:CollectorStatues::Definitions) {
                const auto& rule=definition.drop;
                if(rule.source!=CollectorStatues::Source::Gamble||(rule.hellOnly&&difficulty!=2))continue;
                Observe(Observation::Eligible,Category::Gamble);
                if(WinChance(Category::Gamble,rule.denominator)) {
                    Observe(Observation::Won,Category::Gamble);
                    gambleGeneration.pending[gambleGeneration.count++]=definition.id;
                }
            }
        }
    }
    originalGambleFull(game,npc,player,vendor);
    gambleGeneration=previous;
}
extern "C" void* __fastcall CollectorStatuesGambleOffer(void* game,void* npc,int cls,int level,void* rng) noexcept {
    auto& generation=gambleGeneration;
    if(gambleEnabled.load()&&CurrentGame(game)&&generation.game==game&&generation.npc==npc
        &&generation.generation==epoch.load()&&generation.next<generation.count) {
        const auto id=generation.pending[generation.next++];
        const auto data=catalog.load();
        if(const auto bank=ActiveBank(game,data))
            if(auto result=CreateGambleOffer(game,npc,id,*bank)) {Observe(Observation::Created,Category::Gamble);return result;}
    }
    return originalGambleOffer?originalGambleOffer(game,npc,cls,level,rng):nullptr;
}
extern "C" int __fastcall CollectorStatuesPrice(void* player,void* item,unsigned difficulty,void* quests,unsigned npc,unsigned operation) noexcept {
    // Gambling stock conceals its rolled quality from the client. Price the
    // registered base consistently in both domains; the server's native quote
    // comparison rejects a client/server difference as an already-traded item.
    // Creation and purchase-identification guards still require a real Unique.
    if(gambleEnabled.load()&&operation==2&&Offline())
        if(const auto definition=GambleDefinition(item,false))return static_cast<int>(definition->drop.goldPrice);
    return originalPrice?originalPrice(player,item,difficulty,quests,npc,operation):0;
}
extern "C" void __fastcall CollectorStatuesGambleIdentify(void* game,void* player,void* item,unsigned argument) noexcept {
    // The purchase already transferred and published this item as a box.
    // Skip only the gambler's automatic reveal; authoritative right-click
    // identification continues to use the SDK and is unaffected.
    if(gambleEnabled.load()&&CurrentGame(game)&&GambleDefinition(item))return;
    if(originalIdentify)originalIdentify(game,player,item,argument);
}
extern "C" bool __fastcall CollectorStatuesSkipGambleRefill(void* game,void* item) noexcept {
    // The purchased item has already been transferred and charged. Custom
    // statue bases are absent from the normal Gamble table; its refill search
    // would build an empty candidate list and crash. Resume at the existing
    // success acknowledgement instead. Ordinary gambles keep native refill.
    UnitHead head;
    return gambleEnabled.load()&&CurrentGame(game)&&Head(item,head)&&head.type==4
        &&FindUnit(game,4,head.id)==item&&GambleDefinition(item)!=nullptr;
}

extern "C" void __fastcall CollectorStatuesObserveDeath(void* game,void* monster,void* killer,unsigned) noexcept {
    if(!CurrentGame(game)||!monster)return;
    try {
        const auto data=catalog.load();
        uint8_t bank{},difficulty{};UnitHead head;
        if(!data||!Read(game,0x106,bank)||bank<1||bank>3||!data->banks[bank-1].ready
            ||!Read(game,0x104,difficulty)||difficulty>2||!Head(monster,head)||head.type!=1)return;
        if(PlayerOwner(monster,game))return; // Player-owned pets/mercenaries are not loot targets.
        const auto level=Level(monster);
        const auto found=data->areas.find(level);
        if(found==data->areas.end())return;
        int playerClass=-1;
        if(auto credited=PlayerOwner(killer,game)) {
            UnitHead player;
            if(Head(credited,player)&&player.classId<8)playerClass=static_cast<int>(player.classId);
        }
        const auto& bosses=data->banks[bank-1].checkpointFloors;
        const auto boss=bosses.find(head.classId);
        const auto& sourceBank=data->banks[bank-1];
        bool actBoss{},superunique{};
        if(monsterSourcesEnabled.load()&&sourceBank.monsterSourcesReady&&!found->second.descent) {
            actBoss=sourceBank.actBosses.contains(head.classId);
            void* monsterData{};uint16_t flags{},superId{};
            if(!actBoss&&Read(monster,0x10,monsterData)&&Read(monsterData,0x1a,flags)&&(flags&2)
                &&Read(monsterData,0x2a,superId)) {
                const auto named=sourceBank.superuniques.find(superId);
                superunique=named!=sourceBank.superuniques.end()&&named->second==head.classId;
            }
        }
        const Kill kill{found->second,difficulty,playerClass,
            boss!=bosses.end()&&boss->second==found->second.floor&&found->second.floor!=0,IsTerrorized(monster),actBoss,superunique};
        const auto chances=Eligible(kill);
        for(unsigned i=0;i<chances.count;++i)Observe(Observation::Eligible,chances.values[i].category);
        for(unsigned i=0;i<chances.count;++i) {
            const auto& chance=chances.values[i];
            if(!WinChance(chance.category,chance.denominator))continue;
            Observe(Observation::Won,chance.category);
            void* path{};uint16_t x{},y{};
            if(!Read(monster,0x38,path)||!Read(path,2,x)||!Read(path,6,y)) {x=0;y=0;}
            Award award{game,epoch.load(),level,x,y,chance.statue,chance.category};
            award.sourceId=head.id;award.sourceClass=head.classId;QueueAward(award);
        }
    } catch(...) {
        // A failed observation must never prevent the original treasure call.
        Observe(Observation::Failed);
    }
}

namespace {
bool InstallBreakables(const PluginContext* c,const MutationService* mutations) noexcept {
    using namespace CollectorExpansionProfile;
    using namespace CollectorBreakableProfile;
    if(!HasMutationServiceField(mutations,MutationServiceRequiredSize)||!mutations->beginTransaction
        ||!mutations->stageInlineHook||!mutations->commit||!mutations->cancelTransaction
        ||!Match(c,ObjectDamageWindowRva,ObjectDamageWindow)||!Match(c,BreakableOperationRva,BreakableOperation)
        ||!Match(c,ExplodingOperationRva,ExplodingOperation)||!Match(c,ChainExplosionRva,ChainExplosion)
        ||!Match(c,ChainCallerRva,ChainCaller)||!Match(c,ChainExplosionCallRva,ChainExplosionCall))return false;
    explodingOperation=Native<ChestFn>(ExplodingOperationRva);
    originalChainExplosion=Native<decltype(originalChainExplosion)>(ChainExplosionRva);
    CollectorStatuesObjectDamageReturn=c->exeBase+ObjectDamageDispatchRva+ObjectDamageDispatch.size();
    CollectorStatuesChainReturn=c->exeBase+ChainExplosionCallRva+ChainExplosionCall.size();
    Mutations::TransactionHandle transaction{};
    if(mutations->beginTransaction(c,&transaction)!=Mutations::Result::Success)return false;
    auto stage=[&](uintptr_t rva,const auto& bytes,void* target)->bool {
        Mutations::OperationHandle operation{};
        const Mutations::InlineHookRequest request{.structSize=Mutations::InlineHookRequestSize,.rva=rva,
            .expected=bytes.data(),.expectedSize=static_cast<uint32_t>(bytes.size()),.target=target};
        return mutations->stageInlineHook(c,transaction,&request,&operation)==Mutations::Result::Success;
    };
    if(!stage(ObjectDamageDispatchRva,ObjectDamageDispatch,reinterpret_cast<void*>(CollectorStatuesObjectDamageBridge))
        ||!stage(ChainExplosionCallRva,ChainExplosionCall,reinterpret_cast<void*>(CollectorStatuesChainBridge))) {
        (void)mutations->cancelTransaction(c,transaction);return false;
    }
    Mutations::CommitResult result{.structSize=Mutations::CommitResultSize};
    return mutations->commit(c,transaction,&result)==Mutations::Result::Success;
}

bool InstallRuneword(const PluginContext* c,const MutationService* mutations) noexcept {
    using namespace CollectorExpansionProfile;
    using namespace CollectorRunewordProfile;
    if(!HasMutationServiceField(mutations,MutationServiceRequiredSize)||!mutations->beginTransaction
        ||!mutations->stageInlineHook||!mutations->commit||!mutations->cancelTransaction
        ||!Match(c,SocketBodyRva,SocketBody)||!Match(c,ApplyRunewordRva,ApplyRuneword)
        ||!Match(c,ApplyTailRva,ApplyTail)||!Match(c,RunewordRecordRva,RunewordRecord)
        ||!Match(c,ApplyCallerRva,ApplyCaller))return false;
    originalApplyRuneword=Native<ApplyRunewordFn>(ApplyRunewordRva);
    CollectorStatuesRunewordReturn=c->exeBase+ApplyCallRva+ApplyCall.size();
    Mutations::TransactionHandle transaction{};Mutations::OperationHandle operation{};
    if(mutations->beginTransaction(c,&transaction)!=Mutations::Result::Success)return false;
    const Mutations::InlineHookRequest request{.structSize=Mutations::InlineHookRequestSize,.rva=ApplyCallRva,
        .expected=ApplyCall.data(),.expectedSize=static_cast<uint32_t>(ApplyCall.size()),.target=reinterpret_cast<void*>(CollectorStatuesRunewordBridge)};
    if(mutations->stageInlineHook(c,transaction,&request,&operation)!=Mutations::Result::Success) {
        (void)mutations->cancelTransaction(c,transaction);return false;
    }
    Mutations::CommitResult result{.structSize=Mutations::CommitResultSize};
    return mutations->commit(c,transaction,&result)==Mutations::Result::Success;
}

bool InstallSources(const PluginContext* c) noexcept {
    using namespace CollectorSourceProfile;
    const MutationService* mutations{};
    if(c->QueryService(&mutations)!=ServiceQueryResult::Success||!HasMutationServiceField(mutations,MutationServiceRequiredSize)
        ||!mutations->getInlineHookOriginal)return false;
    terrorEnabled.store(Match(c,TerrorizedRva,Terrorized)&&Match(c,StateTestRva,StateTest)
        &&Match(c,TerrorConditionRva,TerrorCondition)&&Match(c,TerrorConditionTableRva,TerrorConditionTable));
    if(terrorEnabled.load())nativeTerrorized=Native<decltype(nativeTerrorized)>(TerrorizedRva);
    else c->LogWarn("Collector Statues: Terror Zone rewards unavailable; the native Desecrated condition did not match.");

    auto entry=[&](uintptr_t rva,const auto& expected,void* target,void** original)->bool {
        Mutations::TransactionHandle transaction{};Mutations::OperationHandle operation{};
        if(mutations->beginTransaction(c,&transaction)!=Mutations::Result::Success)return false;
        const Mutations::InlineHookRequest request{.structSize=Mutations::InlineHookRequestSize,.rva=rva,
            .expected=expected.data(),.expectedSize=static_cast<uint32_t>(expected.size()),.target=target};
        if(mutations->stageInlineHook(c,transaction,&request,&operation)!=Mutations::Result::Success) {
            (void)mutations->cancelTransaction(c,transaction);return false;
        }
        Mutations::CommitResult result{.structSize=Mutations::CommitResultSize};
        return mutations->commit(c,transaction,&result)==Mutations::Result::Success
            &&mutations->getInlineHookOriginal(c,transaction,operation,original)==Mutations::Result::Success&&*original;
    };
    auto pair=[&](uintptr_t first,const auto& firstBytes,void* firstTarget,
        uintptr_t second,const auto& secondBytes,void* secondTarget)->bool {
        Mutations::TransactionHandle transaction{};
        if(mutations->beginTransaction(c,&transaction)!=Mutations::Result::Success)return false;
        auto stage=[&](uintptr_t rva,const auto& bytes,void* target)->bool {
            Mutations::OperationHandle operation{};
            const Mutations::InlineHookRequest request{.structSize=Mutations::InlineHookRequestSize,.rva=rva,
                .expected=bytes.data(),.expectedSize=static_cast<uint32_t>(bytes.size()),.target=target};
            return mutations->stageInlineHook(c,transaction,&request,&operation)==Mutations::Result::Success;
        };
        if(!stage(first,firstBytes,firstTarget)||!stage(second,secondBytes,secondTarget)) {
            (void)mutations->cancelTransaction(c,transaction);return false;
        }
        Mutations::CommitResult result{.structSize=Mutations::CommitResultSize};
        return mutations->commit(c,transaction,&result)==Mutations::Result::Success;
    };
    if(Match(c,ChestDispatchWindowRva,ChestDispatchWindow)&&Match(c,ObjectRecordRva,ObjectRecord)
        &&Match(c,CoordinateXRva,CoordinateX)&&Match(c,CoordinateYRva,CoordinateY)) {
        Mutations::TransactionHandle transaction{};Mutations::OperationHandle operation{};
        CollectorStatuesChestReturn=c->exeBase+ChestDispatchRva+ChestDispatch.size();
        if(mutations->beginTransaction(c,&transaction)==Mutations::Result::Success) {
            const Mutations::InlineHookRequest request{.structSize=Mutations::InlineHookRequestSize,.rva=ChestDispatchRva,
                .expected=ChestDispatch.data(),.expectedSize=static_cast<uint32_t>(ChestDispatch.size()),.target=reinterpret_cast<void*>(CollectorStatuesChestBridge)};
            if(mutations->stageInlineHook(c,transaction,&request,&operation)==Mutations::Result::Success) {
                Mutations::CommitResult result{.structSize=Mutations::CommitResultSize};
                chestEnabled.store(mutations->commit(c,transaction,&result)==Mutations::Result::Success);
            } else (void)mutations->cancelTransaction(c,transaction);
        }
    }
    if(!chestEnabled.load())c->LogWarn("Collector Statues: chest rewards unavailable; the native chest-opening contract did not match or its hook was refused.");
    shrineEnabled.store(chestEnabled.load()&&Match(c,ShrineOperationRva,ShrineOperation)&&Match(c,ShrineRecordRva,ShrineRecord));
    if(shrineEnabled.load())shrineOperation=Native<ChestFn>(ShrineOperationRva);
    else c->LogWarn("Collector Statues: shrine rewards unavailable; the native activation handler did not match or the object hook was refused.");

    {
        using namespace CollectorExpansionProfile;
        monsterSourcesEnabled.store(Match(c,MonsterFlagsRva,MonsterFlags)&&Match(c,SuperuniqueIdRva,SuperuniqueId)
            &&Match(c,SuperuniqueRestoreRva,SuperuniqueRestore));
        if(!monsterSourcesEnabled.load())c->LogWarn("Collector Statues: act-boss/superunique rewards unavailable; the native classification contract did not match.");
        if(chestEnabled.load()&&Match(c,RackArmorOperationRva,RackArmorOperation)&&Match(c,RackWeaponOperationRva,RackWeaponOperation)
            &&Match(c,DropArmorRva,DropArmor)&&Match(c,DropWeaponRva,DropWeapon)) {
            rackArmorOperation=Native<ChestFn>(RackArmorOperationRva);rackWeaponOperation=Native<ChestFn>(RackWeaponOperationRva);
            originalRackArmor=Native<RackDropFn>(DropArmorRva);originalRackWeapon=Native<RackDropFn>(DropWeaponRva);
            CollectorStatuesRackArmorReturn=c->exeBase+RackArmorCallRva+5;
            CollectorStatuesRackWeaponReturn=c->exeBase+RackWeaponCallRva+5;
            rackEnabled.store(pair(RackArmorCallRva,RackArmorCall,reinterpret_cast<void*>(CollectorStatuesRackArmorBridge),
                RackWeaponCallRva,RackWeaponCall,reinterpret_cast<void*>(CollectorStatuesRackWeaponBridge)));
        }
        if(!rackEnabled.load())c->LogWarn("Collector Statues: rack rewards unavailable; the native equipment-drop contract did not match or its hooks were refused.");
        breakableEnabled.store(chestEnabled.load()&&InstallBreakables(c,mutations));
        if(!breakableEnabled.load())c->LogWarn("Collector Statues: breakable rewards unavailable; the native destruction contract did not match or its hooks were refused.");
        runewordEnabled.store(InstallRuneword(c,mutations));
        if(!runewordEnabled.load())c->LogWarn("Collector Statues: runeword rewards unavailable; the native manual-insertion contract did not match or its hook was refused.");
    }

    if(Match(c,CubeApplyRva,CubeApply)&&Match(c,CubeCommitCallerRva,CubeCommitCaller)
        &&Match(c,UnitInventoryRva,UnitInventory)&&Match(c,FirstItemRva,FirstItem)&&Match(c,NextItemRva,NextItem)
        &&Match(c,ItemPageRva,ItemPage)&&Match(c,ItemStatRva,ItemStat)) {
        unitInventory=Native<decltype(unitInventory)>(UnitInventoryRva);
        firstItem=Native<decltype(firstItem)>(FirstItemRva);nextItem=Native<decltype(nextItem)>(NextItemRva);
        itemStat=Native<decltype(itemStat)>(ItemStatRva);
        cubeEnabled.store(entry(CubeEntryRva,CubeEntry,reinterpret_cast<void*>(CollectorStatuesCube),reinterpret_cast<void**>(&originalCube)));
    }
    if(!cubeEnabled.load())c->LogWarn("Collector Statues: Cube rewards unavailable; the native transmutation/ownership contract did not match or its hook was refused.");

    if(!Match(c,GambleFullWindowRva,GambleFullWindow)||!Match(c,GambleFullEntryRva,GambleFullEntry)
        ||!Match(c,GambleOfferWindowRva,GambleOfferWindow)||!Match(c,GambleFactoryEntryRva,GambleFactoryEntry)
        ||!Match(c,GambleFactoryCreateRva,GambleFactoryCreate)||!Match(c,GambleInsertRva,GambleInsert)
        ||!Match(c,GambleIdentifyWindowRva,GambleIdentifyWindow)||!Match(c,IdentifyEntryRva,IdentifyEntry)
        ||!Match(c,GambleRefillWindowRva,GambleRefillWindow)||!Match(c,GambleRefillCandidatesRva,GambleRefillCandidates)
        ||!Match(c,GambleRefillAckRva,GambleRefillAck)||!Match(c,GambleCodeGetterRva,GambleCodeGetter)
        ||!Match(c,PriceEntryRva,PriceEntry)||!Match(c,PriceBodyEntryRva,PriceBodyEntry)||!Match(c,GamblePriceCallerRva,GamblePriceCaller)) {
        c->LogWarn("Collector Statues: gambling rewards unavailable; the stock-generation/purchase/price contract did not match.");return false;
    }
    originalGambleFull=Native<GambleFullFn>(0x541880);originalGambleOffer=Native<GambleOfferFn>(0x541ab0);
    originalIdentify=Native<IdentifyFn>(IdentifyEntryRva);
    CollectorStatuesGambleFullReturn=c->exeBase+GambleFullCallRva+5;
    CollectorStatuesGambleOfferReturn=c->exeBase+GambleOfferCallRva+5;
    CollectorStatuesGambleIdentifyReturn=c->exeBase+GambleIdentifyCallRva+5;
    CollectorStatuesGambleRefillReturn=c->exeBase+GambleRefillGateRva+GambleRefillGate.size();
    CollectorStatuesGambleRefillSkip=c->exeBase+GambleRefillAckRva;
    CollectorStatuesGambleCodeEntry=c->exeBase+GambleCodeGetterRva;
    Mutations::TransactionHandle transaction{};
    if(mutations->beginTransaction(c,&transaction)!=Mutations::Result::Success)return false;
    auto stage=[&](uintptr_t rva,const auto& bytes,void* target,Mutations::OperationHandle& op)->bool {
        const Mutations::InlineHookRequest request{.structSize=Mutations::InlineHookRequestSize,.rva=rva,
            .expected=bytes.data(),.expectedSize=static_cast<uint32_t>(bytes.size()),.target=target};
        return mutations->stageInlineHook(c,transaction,&request,&op)==Mutations::Result::Success;
    };
    Mutations::OperationHandle full{},offer{},identify{},price{},refill{};
    if(!stage(GambleFullCallRva,GambleFullCall,reinterpret_cast<void*>(CollectorStatuesGambleFullBridge),full)
        ||!stage(GambleOfferCallRva,GambleOfferCall,reinterpret_cast<void*>(CollectorStatuesGambleOfferBridge),offer)
        ||!stage(GambleIdentifyCallRva,GambleIdentifyCall,reinterpret_cast<void*>(CollectorStatuesGambleIdentifyBridge),identify)
        ||!stage(PriceEntryRva,PriceEntry,reinterpret_cast<void*>(CollectorStatuesPrice),price)
        ||!stage(GambleRefillGateRva,GambleRefillGate,reinterpret_cast<void*>(CollectorStatuesGambleRefillBridge),refill)) {
        (void)mutations->cancelTransaction(c,transaction);return false;
    }
    Mutations::CommitResult result{.structSize=Mutations::CommitResultSize};
    if(mutations->commit(c,transaction,&result)!=Mutations::Result::Success
        ||mutations->getInlineHookOriginal(c,transaction,price,reinterpret_cast<void**>(&originalPrice))!=Mutations::Result::Success||!originalPrice) {
        c->LogWarn("Collector Statues: gambling hooks could not be installed together; no gambling offers enabled.");return false;
    }
    gambleEnabled.store(true);
    c->LogInfo("Collector Statues: gambling, chest and Cube source checks initialized; each feature also requires its validated item data.");
    return true;
}
}

namespace CollectorDrops {
void GameLeft() noexcept {
    ++epoch;
    {std::lock_guard lock(queueMutex);queueSize=0;queued=false;}
    {std::lock_guard lock(completionMutex);runewordCompletions.clear();}
#ifdef COLLECTOR_STATUES_UNIT_TEST
    for(auto& count:eligible)count.store(0);
    for(auto& count:won)count.store(0);
    for(auto& count:created)count.store(0);
    failed.store(0);
#endif
}
void Stop() noexcept {
    chestEnabled.store(false);cubeEnabled.store(false);gambleEnabled.store(false);terrorEnabled.store(false);shrineEnabled.store(false);
    rackEnabled.store(false);breakableEnabled.store(false);runewordEnabled.store(false);monsterSourcesEnabled.store(false);
    installed.store(false);GameLeft();catalog.store(nullptr);
}

bool Install(const PluginContext* c) noexcept {
    using namespace CollectorDropProfile;
    dropOwner=c;
    const MutationService* mutations{};const LifecycleService* life{};
    if(c->QueryService(&dropInventory)!=ServiceQueryResult::Success||!HasInventoryServiceField(dropInventory,InventoryServiceRequiredSize)||!dropInventory->getLocalPlayer
        ||c->QueryService(&dropThreads)!=ServiceQueryResult::Success||!HasThreadServiceField(dropThreads,ThreadServiceRequiredSize)||!dropThreads->runOnGameThread
        ||c->QueryService(&dropTables)!=ServiceQueryResult::Success||!HasDataTableServiceField(dropTables,DataTableServiceRequiredSize)
        ||!dropTables->getTable||!dropTables->findRowByCode||!dropTables->findRowById
        ||c->QueryService(&life)!=ServiceQueryResult::Success||!HasLifecycleServiceField(life,LifecycleServiceRequiredSize)||!life->registerDataTablesLoadedListener
        ||c->QueryService(&mutations)!=ServiceQueryResult::Success||!HasMutationServiceField(mutations,MutationServiceRequiredSize)
        ||!mutations->beginTransaction||!mutations->stageInlineHook||!mutations->commit||!mutations->cancelTransaction) {
        c->LogWarn("Collector Statues: natural drops disabled because required SDK services are unavailable.");return false;
    }
    if(!Match(c,DeathWindowRva,DeathWindow)||!Match(c,GameBankRva,GameBank)||!Match(c,GameDifficultyRva,GameDifficulty)
        ||!Match(c,UnitTypeRva,UnitType)||!Match(c,CollectorProfile::ClassLayoutRva,CollectorProfile::ClassLayout)
        ||!Match(c,UnitRoomRva,UnitRoom)||!Match(c,RoomLevelRva,RoomLevel)||!Match(c,LevelIdRva,LevelId)
        ||!Match(c,DynamicPathRva,DynamicPath)||!Match(c,PathXRva,PathX)||!Match(c,PathYRva,PathY)
        ||!Match(c,SinglePlayerRva,SinglePlayer)||!Match(c,MonsterOwnerRva,MonsterOwner)||!Match(c,FindServerUnitRva,FindServerUnit)
        ||!Match(c,LocalContextRva,LocalContext)||!Match(c,LocalPlayerRva,LocalPlayer)||!Match(c,ActiveGameStoreRva,ActiveGameStore)
        ||!Match(c,CreateItemRva,CreateItem)||!Match(c,PlaceItemRva,PlaceItem)||!Match(c,SetItemFlagRva,SetItemFlag)
        ||!Match(c,ItemQualityRva,ItemQuality)||!Match(c,ItemDataRva,ItemData)||!Match(c,RoomContainsRva,RoomContains)
        ||!Match(c,StaticPathLayoutRva,StaticPathLayout)) {
        c->LogWarn("Collector Statues: natural drops disabled because native death/ownership/ground-placement witnesses did not match.");return false;
    }
    uint64_t seed{};
    if(BCryptGenRandom(nullptr,reinterpret_cast<PUCHAR>(&seed),sizeof(seed),BCRYPT_USE_SYSTEM_PREFERRED_RNG)!=0) {
        c->LogWarn("Collector Statues: natural drops disabled because a private random seed was unavailable.");return false;
    }
    randomEngine.seed(seed);
    singlePlayer=Native<decltype(singlePlayer)>(SinglePlayerRva);
    findServerUnit=Native<decltype(findServerUnit)>(FindServerUnitRva);
    unitRoom=Native<decltype(unitRoom)>(UnitRoomRva);
    roomLevel=Native<decltype(roomLevel)>(RoomLevelRva);
    localContext=Native<decltype(localContext)>(LocalContextRva);
    localPlayer=Native<decltype(localPlayer)>(LocalPlayerRva);
    createNativeItem=Native<CreateItemFn>(CreateItemRva);
    placeNativeItem=Native<PlaceItemFn>(PlaceItemRva);
    setNativeItemFlag=Native<decltype(setNativeItemFlag)>(SetItemFlagRva);
    roomContains=Native<decltype(roomContains)>(RoomContainsRva);
    int32_t displacement{};std::memcpy(&displacement,ActiveGameStore.data()+3,4);
    activeGameSlot=c->exeBase+ActiveGameStoreRva+7+displacement;
    CollectorStatuesDropEntry=c->exeBase+0x441300;
    CollectorStatuesDropReturn=c->exeBase+DeathCallRva+5;
    const Lifecycle::DataTablesLoadedListener listener{.structSize=Lifecycle::DataTablesLoadedListenerSize,.callback=Refresh};
    Lifecycle::ListenerHandle handle{};
    if(life->registerDataTablesLoadedListener(c,&listener,&handle)!=Lifecycle::Result::Success)return false;
    Mutations::TransactionHandle transaction{};
    if(mutations->beginTransaction(c,&transaction)!=Mutations::Result::Success)return false;
    const Mutations::InlineHookRequest hook{.structSize=Mutations::InlineHookRequestSize,.rva=DeathCallRva,
        .expected=DeathCall.data(),.expectedSize=static_cast<uint32_t>(DeathCall.size()),.target=reinterpret_cast<void*>(CollectorStatuesDeath)};
    Mutations::OperationHandle operation{};
    if(mutations->stageInlineHook(c,transaction,&hook,&operation)!=Mutations::Result::Success) {
        (void)mutations->cancelTransaction(c,transaction);return false;
    }
    Mutations::CommitResult result{.structSize=Mutations::CommitResultSize};
    if(mutations->commit(c,transaction,&result)!=Mutations::Result::Success) {
        c->LogWarn("Collector Statues: natural drop observer could not be committed; original treasure retained.");return false;
    }
    installed.store(true);
    (void)InstallSources(c);
    c->LogInfo("Collector Statues: drops enabled for local offline games.");
    return true;
}
}
