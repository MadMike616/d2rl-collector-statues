// Exercises the real observer, catalog, SDK queue and native creation path with
// native/SDK doubles. Reads active data read-only; never starts the game.
#define COLLECTOR_STATUES_UNIT_TEST
#include "../src/statue_drops.cpp"
#include <cstdlib>
#include <iostream>
#include <sstream>
extern "C" void* CollectorTestGambleOfferBridge(void*,void*,int,int,void*);
extern "C" int CollectorTestChestBridge(void*,void*,void*,unsigned,ChestFn);

extern "C" void* CollectorTestRackBridge(void*,void*,void*,int,unsigned,void*);
extern "C" int CollectorTestObjectDamageBridge(void*,void*,void*,unsigned,ChestFn);

extern "C" int CollectorTestRunewordBridge(void*,void*,unsigned,void*);
extern "C" int CollectorTestChainBridge(void*);

namespace {
void Check(bool condition,const char* text) {
    if(!condition) {std::fprintf(stderr,"FAIL: %s\n",text);std::exit(1);}
}
template<class F> void Reject(F&& action,const char* text) {
    try {action();}catch(const std::exception&) {return;}
    Check(false,text);
}
std::vector<char> monstats;
bool badStride{},badBoss{},offline=true,rejectCreation{};
unsigned edits{},warnings{};
struct NativeRecord { uint32_t code{};Items::Quality quality{};uint32_t stateFlags{};struct {unsigned x{},y{};} destination;void* room{}; };
std::vector<NativeRecord> specifications;
struct FakeNativeItem {std::array<char,0x200> unit{};std::array<char,0x100> data{};std::array<char,0x40> staticPath{};};
std::vector<std::unique_ptr<FakeNativeItem>> nativeItems;
unsigned nativeCreates{},nativePlacements{},nativeFlagEdits{};
bool sourceMissing{},separateRooms{},noValidRoom{},badQuality{},badIdentification{},badPlacement{};
Threads::Callback work{};
void* workData{};
bool scheduleAvailable=true;
std::array<char,0x200> game{},source{},server{},client{},pet{},summon{},ownerA{},ownerB{},dataA{},dataB{},path{},playerPath{};
unsigned playerLevel=138,sourceLevel=138;
void* active{};
std::array<char,0x200> chest{},chestPath{},chestData{},chestRecord{},operationMemory{},inventoryMemory{};
std::array<char,0x200> chainChild{},chainGrandchild{};
std::array<char,0x200> insertedRune{};
bool chainLookupReplace{};
std::vector<void*> cubeContents;
unsigned chestCalls{},cubeCalls{},factoryCalls{},identifyCalls{};
bool chestSucceeds{},currencyRecipe{},failedRecipe{},terrorMonster{};
bool shrineSucceeds{},replaceShrineIdentity{};
template<class T,size_t N> void Put(std::array<char,N>& bytes,size_t offset,const T& value) {
    std::memcpy(bytes.data()+offset,&value,sizeof(value));
}
void Identity(std::array<char,0x200>& bytes,unsigned type,unsigned cls,unsigned id) {
    Put(bytes,0,UnitHead{type,cls,id});Put(bytes,0x38,static_cast<void*>((&bytes==&source?path:playerPath).data()));
}
void __cdecl Log(const PluginContext*,const char* text) noexcept {std::puts(text);}
void __cdecl Warn(const PluginContext*,const char* text) noexcept {++warnings;std::puts(text);}
bool __fastcall Single() {return offline;}
unsigned __fastcall ContextIndex() {return 0;}
void* __fastcall Client(unsigned) {return client.data();}
void* __fastcall Find(void* g,unsigned type,unsigned id) {
    if(g!=game.data())return nullptr;
    if(type==0&&id==1)return server.data();
    if(type==1&&id==2)return pet.data();
    if(type==1&&id==3)return summon.data();
    if(type==1&&id==5&&!sourceMissing)return source.data();
    if(type==2&&id==88)return chest.data();
    if(type==2&&id==89)return chainLookupReplace?dataB.data():chainChild.data();
    if(type==2&&id==90)return chainGrandchild.data();
    UnitHead runeHead;
    if(type==4&&Head(insertedRune.data(),runeHead)&&runeHead.id==id)return insertedRune.data();
    if(type==4)for(auto& item:nativeItems) {UnitHead head;if(Head(item->unit.data(),head)&&head.id==id)return item->unit.data();}
    return nullptr;
}
void* __fastcall Room(void* unit) {
    for(auto& item:nativeItems)if(unit==item->unit.data()) {void* room{};Read(item->staticPath.data(),0,room);return room;}
    return unit==source.data()?&sourceLevel:&playerLevel;
}
unsigned __fastcall RoomId(void* room) {return *static_cast<unsigned*>(room);}
int __fastcall Contains(void* room,int x,int y) {
    if(noValidRoom||!room||y<5600||y>=5800)return 0;
    if(room==&sourceLevel)return x>=1200&&x<1250;
    if(room==&playerLevel)return separateRooms?(x>=1250&&x<1350):(x>=1200&&x<1250);
    return 0;
}
Inventory::Result __cdecl Player(const PluginContext*,PlayerHandle* player) noexcept {*player=55;return Inventory::Result::Success;}
void* __fastcall NativeCreateFake(void* player,unsigned cls,void* g,int target,int quality,int noSockets,int noEth,int level,int seed1,int seed2,int seed3) {
    ++nativeCreates;
    Check(player==server.data()&&g==game.data()&&target==4&&quality==7&&noSockets==1&&noEth==1&&level==99
        &&seed1==0&&seed2==0&&seed3==0,"native creator ABI: authoritative player, numeric class, unplaced unique, no sockets/ethereal, level 99");
    if(rejectCreation)return nullptr;
    Check(cls>=901&&cls<=900+CollectorStatues::Count,"native creator receives resolved numeric class ID, not packed item code");
    auto item=std::make_unique<FakeNativeItem>();
    Put(item->unit,0,UnitHead{4,cls,1000+static_cast<unsigned>(nativeItems.size())});
    Put(item->unit,0x10,static_cast<void*>(item->data.data()));Put(item->unit,0x38,static_cast<void*>(item->staticPath.data()));
    Put(item->data,0,badQuality?6u:7u);Put(item->data,0x18,0x10u);
    auto result=item->unit.data();nativeItems.push_back(std::move(item));return result;
}
void __fastcall NativeFlagFake(void* unit,unsigned flag,int enabled) {
    ++nativeFlagEdits;Check(flag==0x10&&enabled==0,"native identification is cleared before publication");
    void* data{};uint32_t flags{};Read(unit,0x10,data);Read(data,0x18,flags);
    if(!badIdentification) {flags&=~flag;std::memcpy(static_cast<char*>(data)+0x18,&flags,4);}
}
void __fastcall NativePlaceFake(void* g,void* optionalPlayer,void* unit,void* room,int x,int y) {
    ++nativePlacements;
    Check(g==game.data()&&!optionalPlayer&&room&&Contains(room,x,y),"native placement receives a real matching room and positive in-room coordinates");
    UnitHead head;void* data{};void* pathPointer{};uint32_t flags{},quality{};
    Head(unit,head);Read(unit,0x10,data);Read(unit,0x38,pathPointer);Read(data,0,quality);Read(data,0x18,flags);
    Check(!(flags&0x10),"box must be unidentified at the instant it is published");
    if(badPlacement)return;
    std::memcpy(pathPointer,&room,sizeof(room));std::memcpy(static_cast<char*>(pathPointer)+0x10,&x,4);std::memcpy(static_cast<char*>(pathPointer)+0x14,&y,4);
    specifications.push_back({StatueCode(head.classId-900),static_cast<Items::Quality>(quality),0,{static_cast<unsigned>(x),static_cast<unsigned>(y)},room});++edits;
}
Threads::Result __cdecl Schedule(const PluginContext*,Threads::Callback callback,void* data) noexcept {
    if(!scheduleAvailable)return Threads::Result::Unavailable;
    work=callback;workData=data;return Threads::Result::Success;
}
DataTables::Result __cdecl Table(const PluginContext*,DataTables::Bank bank,DataTables::TableId table,DataTables::TableView* output) noexcept {
    if(bank!=DataTables::Bank::Rotw||table!=DataTables::TableId::MonStats)return DataTables::Result::NotFound;
    *output={.structSize=DataTables::TableViewSize,.tableId=table,.bank=bank,.revision=1,.rows=monstats.data(),
        .rowCount=static_cast<unsigned>(monstats.size()/0x1fc),.rowSize=badStride?0x1fbu:0x1fcu};
    if(badBoss)output->rowCount=1000;
    return DataTables::Result::Success;
}
DataTables::Result __cdecl ByCode(const PluginContext*,DataTables::Bank bank,DataTables::TableId table,uint32_t code,DataTables::RowView* row) noexcept {
    if(bank!=DataTables::Bank::Rotw)return DataTables::Result::NotFound;
    const auto statue=(((code>>8)&255)-'0')*10+((code>>16)&255)-'0';
    *row={.structSize=DataTables::RowViewSize,.tableId=table,.bank=bank,.rowIndex=900+statue,.rowSize=0x100};
    return DataTables::Result::Success;
}
DataTables::Result __cdecl ById(const PluginContext*,DataTables::Bank bank,DataTables::TableId table,uint32_t id,DataTables::RowView* row) noexcept {
    if(id>198)return DataTables::Result::NotFound;
    *row={.structSize=DataTables::RowViewSize,.tableId=table,.bank=bank,.rowIndex=id,.rowSize=0x18c};
    return DataTables::Result::Success;
}
InventoryService fakeInventory{.serviceSize=InventoryServiceSize,.serviceVersion=InventoryService::AbiVersion,.getLocalPlayer=Player};
ThreadService fakeThreads{.serviceSize=ThreadServiceSize,.serviceVersion=ThreadService::AbiVersion,.runOnGameThread=Schedule};
DataTableService fakeTables{.serviceSize=DataTableServiceSize,.serviceVersion=DataTableService::AbiVersion,.getTable=Table,.findRowById=ById,.findRowByCode=ByCode};
PluginApi fakeApi{.apiSize=PluginApiSize,.logInfo=Log,.logWarn=Warn,.logError=Warn
};
PluginContext context{.contextSize=PluginContextSize,.api=&fakeApi};

void LoadMonstats(const std::filesystem::path& file) {
    std::ifstream input(file);std::string line;
    Check(static_cast<bool>(std::getline(input,line)),"read active monstats");
    const auto header=Fields(line);
    const auto name=std::find(header.begin(),header.end(),"Id")-header.begin();
    const auto index=std::find(header.begin(),header.end(),"*hcIdx")-header.begin();
    monstats.resize(65536*0x1fc);
    unsigned maximum{},bosses{};
    for(unsigned i=0;i<65536;++i) {const auto id=static_cast<uint16_t>(i);std::memcpy(monstats.data()+i*0x1fc,&id,2);}
    while(std::getline(input,line)) {
        const auto row=Fields(line);
        if(row.size()!=header.size()||row[index].empty())continue;
        const auto id=Number(row[index]);
        Check(id<65536&&row[name].size()<48,"runtime monster fixture bounds");
        std::memcpy(monstats.data()+id*0x1fc+2,row[name].c_str(),row[name].size()+1);
        maximum=std::max(maximum,id);
        if(row[name].starts_with("descent")) {
            Check(CheckpointFloor(row[name])!=0,"all real checkpoint models recognized");++bosses;
        }
    }
    Check(bosses==324,"324 real checkpoint models across six sections");
    monstats.resize((static_cast<size_t>(maximum)+1)*0x1fc);
}
void Reset() {
    GameLeft();edits=warnings=0;specifications.clear();work=nullptr;workData=nullptr;offline=true;rejectCreation=false;scheduleAvailable=true;
    installed.store(true);nativeItems.clear();nativeCreates=nativePlacements=nativeFlagEdits=0;
    sourceMissing=separateRooms=noValidRoom=badQuality=badIdentification=badPlacement=false;
    game={};source={};server={};client={};pet={};summon={};ownerA={};ownerB={};dataA={};dataB={};path={};
    Put(game,0x104,uint8_t{2});Put(game,0x106,uint8_t{3});
    Identity(source,1,30,5);Identity(server,0,4,1);Identity(client,0,4,1);Identity(pet,1,271,2);Identity(summon,1,289,3);
    insertedRune={};Identity(insertedRune,4,111,42);
    Put(path,2,uint16_t{1234});Put(path,6,uint16_t{5678});playerPath=path;
    active=game.data();activeGameSlot=reinterpret_cast<uintptr_t>(&active);
    playerLevel=sourceLevel=138;
    randomEngine.seed(567);
}
void Owned(std::array<char,0x200>& unit,std::array<char,0x200>& data,std::array<char,0x200>& owner,unsigned type,unsigned id) {
    Put(unit,0x10,static_cast<void*>(data.data()));Put(data,0x30,static_cast<void*>(owner.data()));
    Put(owner,0x60,static_cast<void*>(game.data()));Put(owner,0x68,id);Put(owner,0x6c,type);
}
void Run() {Check(work!=nullptr,"authoritative work queued");const auto callback=work;const auto data=workData;work=nullptr;workData=nullptr;callback(&context,data);}
void WinningSeed(unsigned denominator) {
    std::mt19937_64 scan(123);
    for(unsigned i=0;i<10000000;++i) {
        const auto before=scan;
        if(std::uniform_int_distribution<unsigned>(0,denominator-1)(scan)==0) {randomEngine=before;return;}
    }
    Check(false,"find deterministic winning RNG state");
}
bool __fastcall TerrorFake(void*) {return terrorMonster;}
int __fastcall ChestFake(void*) {++chestCalls;if(chestSucceeds)Put(chest,12,2u);return 17;}
int __fastcall ShrineFake(void*) {
    unsigned mode{};Read(chest.data(),12,mode);
    if(!shrineSucceeds||mode!=0)return 0;
    Put(chest,12,1u);
    if(replaceShrineIdentity)Put(chest,8,89u);
    return 1;
}
int __fastcall ChestBridgeFake(void* operation) {
    void *g{},*object{},*player{};unsigned cls{};
    Check(Read(operation,0,g)&&g==game.data()&&Read(operation,8,object)&&object==chest.data()
        &&Read(operation,16,player)&&player==server.data()&&Read(operation,0x20,cls)&&cls==5,
        "production chest bridge restores the native operation structure and class register");
    return ChestFake(operation);
}
void* __fastcall InventoryFake(void*) {return inventoryMemory.data();}
void* __fastcall FirstFake(void*) {return cubeContents.empty()?nullptr:cubeContents.front();}
void* __fastcall NextFake(void* item) {
    const auto found=std::find(cubeContents.begin(),cubeContents.end(),item);
    return found==cubeContents.end()||found+1==cubeContents.end()?nullptr:*(found+1);
}
int __fastcall QuantityFake(void*,int,int) {return 1;}
void* NewInventoryItem(unsigned cls) {
    auto item=NativeCreateFake(server.data(),cls,game.data(),4,7,1,1,99,0,0,0);
    auto& record=*nativeItems.back();Put(record.data,0x55,uint8_t{3});Put(record.unit,0x1bd,uint8_t{3});
    return item;
}
void* __fastcall CubeFake(void*,void*,void*,void*) {
    ++cubeCalls;if(failedRecipe)return nullptr;
    auto output=NewInventoryItem(currencyRecipe?902u:903u);cubeContents={output};return output;
}
void* __fastcall GambleCreatorFake(void* npc,unsigned cls,void* g,int target,int quality,int sockets,int eth,int level,int a,int b,int c) {
    Check(npc==source.data(),"gamble creator preserves the native NPC parent");
    return NativeCreateFake(server.data(),cls,g,target,quality,sockets,eth,level,a,b,c);
}
void* __fastcall FactoryFake(void* g,void* npc,int cls,int level,void* rng) {
    ++factoryCalls;
    Check(g==game.data()&&npc==source.data()&&cls==77&&level==35&&rng==path.data(),"production offer bridge forwards all five original arguments");
    return path.data();
}
void __fastcall FullFake(void* g,void* npc,void*,void*) {
    for(unsigned i=0;i<32;++i)(void)CollectorStatuesGambleOffer(g,npc,77,35,path.data());
}
void __fastcall IdentifyFake(void*,void*,void*,unsigned) {++identifyCalls;}
int __fastcall PriceFake(void*,void*,unsigned,void*,unsigned,unsigned) {return 123;}
bool rackProduces{},socketCompletes{},socketSucceeds{},socketReplaces{};
unsigned rackCalls{},socketCalls{};
void* __fastcall RackFake(void* g,void* room,void* coords,int quality,unsigned flags,void* item) {
    ++rackCalls;
    Check(g==game.data()&&room==&playerLevel&&coords==path.data()&&quality==-1&&flags==123&&item==dataB.data(),
        "production rack adapter forwards six arguments including both stack arguments");
    return rackProduces?NewInventoryItem(901):nullptr;
}
int __fastcall RackHandler(void*) {
    (void)CollectorTestRackBridge(game.data(),&playerLevel,path.data(),-1,123,dataB.data());
    Put(chest,12,2u);return 1;
}
int __fastcall BreakHandler(void*) {if(chestSucceeds)Put(chest,12,1u);return chestSucceeds?1:0;}
unsigned alternateBreakCalls{};
int __fastcall AlternateBreakHandler(void* operation) {++alternateBreakCalls;return BreakHandler(operation);}
unsigned chainCalls{};
int __fastcall ChainExplosionFake(void* operation) {
    ++chainCalls;void *g{},*object{},*player{};unsigned cls{};
    Check(Read(operation,0,g)&&g==game.data()&&Read(operation,8,object)&&object==chest.data()
        &&Read(operation,16,player)&&player==server.data()&&Read(operation,32,cls)&&cls==11,
        "production chain adapter forwards the complete original operation pointer");
    return 37;
}
int TestChainActivation(std::array<char,0x200>& object,void* parentOperation) {
    unsigned mode{};Read(object.data(),12,mode);
    if(mode!=0)return 0; // Exact native caller requires an unactivated child.
    Put(object,12,1u);
    std::array<char,0x200> next{};std::memcpy(next.data(),parentOperation,40);
    Put(next,8,static_cast<void*>(object.data()));
    return CollectorTestChainBridge(next.data());
}
int __fastcall ApplyRunewordFake(void* target,void* inserted,unsigned arg) {
    ++socketCalls;UnitHead head;void* data{};
    Check(Head(target,head)&&head.type==4&&Find(game.data(),4,head.id)==target&&inserted==insertedRune.data()&&arg==177,
        "production runeword adapter forwards native target, inserted rune and argument unchanged");
    Read(target,0x10,data);
    if(socketCompletes) {unsigned flags{};Read(data,0x18,flags);flags|=0x04000000u;std::memcpy(static_cast<char*>(data)+0x18,&flags,4);}
    if(socketReplaces) {unsigned cls{};Read(target,4,cls);++cls;std::memcpy(static_cast<char*>(target)+4,&cls,4);}
    return socketSucceeds?1:0;
}
int TestManualApply(void* g,void* player,unsigned inserted,unsigned target,unsigned arg) {
    UnitHead rune;Head(insertedRune.data(),rune);
    Check(g==game.data()&&inserted==rune.id,"manual test operation uses the current game and inserted-rune identity");
    return CollectorTestRunewordBridge(Find(g,4,target),insertedRune.data(),arg,player);
}
void ExpansionRuntimeTests() {
    Check(catalog.load()->banks[2].monsterSourcesReady&&!catalog.load()->banks[2].superuniques.empty(),"active named-monster catalog resolved");
    const auto bossClass=*catalog.load()->banks[2].actBosses.begin();
    const auto named=*catalog.load()->banks[2].superuniques.begin();
    for(unsigned difficulty=0;difficulty<3;++difficulty) {
        Reset();monsterSourcesEnabled=true;Put(game,0x104,static_cast<uint8_t>(difficulty));sourceLevel=playerLevel=2;
        Put(source,4,bossClass);WinningSeed(2000);
        // In Hell act/class draws precede this source: test eligibility there,
        // and deterministic native awards on the other two difficulties.
        CollectorStatuesObserveDeath(game.data(),source.data(),server.data(),0);
        Check(eligible[9]==1&&eligible[10]==0,"normal act boss receives one boss roll and no superunique roll on every difficulty");
        if(difficulty!=2) {Run();Check(specifications.back().code==StatueCode(26),"boss creates Crown of Ruin");}
        Reset();Put(game,0x104,static_cast<uint8_t>(difficulty));sourceLevel=playerLevel=2;
        Put(source,4,named.second);Put(source,0x10,static_cast<void*>(dataA.data()));Put(dataA,0x1a,uint16_t{2});Put(dataA,0x2a,static_cast<uint16_t>(named.first));
        WinningSeed(10000);CollectorStatuesObserveDeath(game.data(),source.data(),server.data(),0);
        Check(eligible[10]==1&&eligible[9]==0,"actual superunique flag/index/class receives one named-monster roll on every difficulty");
        if(difficulty!=2) {Run();Check(specifications.back().code==StatueCode(27),"named enemy creates Black Sigil statue");}
        Put(dataA,0x1a,uint16_t{8});CollectorStatuesObserveDeath(game.data(),source.data(),server.data(),0);
        Check(eligible[10]==1,"random unique/champion/minion flags cannot roll superunique statue");
        Put(dataA,0x1a,uint16_t{2});Put(dataA,0x2a,uint16_t{65535});CollectorStatuesObserveDeath(game.data(),source.data(),server.data(),0);
        Check(eligible[10]==1,"unknown superunique index fails closed");
        Put(dataA,0x2a,static_cast<uint16_t>(named.first));Put(source,4,bossClass);CollectorStatuesObserveDeath(game.data(),source.data(),server.data(),0);
        Check(eligible[10]==1,"act boss cannot roll superunique even when its native flag is present");
        sourceLevel=playerLevel=138;CollectorStatuesObserveDeath(game.data(),source.data(),server.data(),0);
        Check(eligible[9]==1&&eligible[10]==1,"Descent excludes both new monster sources");
        monsterSourcesEnabled=false;

        Reset();Put(game,0x104,static_cast<uint8_t>(difficulty));
        rackEnabled=breakableEnabled=true;originalRackArmor=RackFake;rackArmorOperation=RackHandler;
        Put(chest,0,UnitHead{2,104,88});Put(chest,12,0u);Put(chestRecord,0x15e,uint8_t{19});rackProduces=false;rackCalls=0;
        WinningSeed(2000);(void)CollectorStatuesChestDispatch(operationMemory.data(),RackHandler);
        Check(rackCalls==1&&eligible[11]==0,"empty equipment rack produces no roll");
        Put(chest,12,0u);rackProduces=true;(void)CollectorStatuesChestDispatch(operationMemory.data(),RackHandler);
        Check(rackCalls==2&&eligible[11]==1&&won[11]==1,"successful rack drop performs one roll and preserves native result");Run();
        Check(specifications.back().code==StatueCode(28),"rack creates Quartermaster box");
        (void)CollectorStatuesChestDispatch(operationMemory.data(),RackHandler);Check(eligible[11]==1,"used rack cannot reroll");
        for(const auto cls:{4u,7u,9u,208u,443u,467u}) {
            Put(chest,4,cls);Put(chest,12,0u);Put(chestRecord,0x15e,static_cast<uint8_t>(cls==7?5:3));
            chestSucceeds=false;const auto before=eligible[12].load();
            const auto handler=cls==7?BreakHandler:AlternateBreakHandler;
            (void)CollectorStatuesChestDispatch(operationMemory.data(),handler);Check(eligible[12]==before,"failed destruction does not roll");
            chestSucceeds=true;WinningSeed(100000);(void)CollectorStatuesChestDispatch(operationMemory.data(),handler);
            Check(eligible[12]==before+1&&won[12]>=1,"barrels and urn/basket/jar handlers need not alias; each successful breakable gets one roll");Run();
            Check(specifications.back().code==StatueCode(29),"breakable creates Scavenger box");
            (void)CollectorStatuesChestDispatch(operationMemory.data(),BreakHandler);Check(eligible[12]==before+1,"destroyed object cannot reroll");
        }
        Put(chest,4,7u);Put(chest,12,0u);Put(chestRecord,0x15e,uint8_t{5});
        const auto count=eligible[12].load();
        Check(CollectorTestObjectDamageBridge(game.data(),chest.data(),server.data(),7,BreakHandler)==1&&eligible[12]==count+1,
            "alternate native dispatcher production adapter observes skill/attack activation");
        Put(chest,4,11u);Put(chest,12,0u);Put(operationMemory,32,11u);
        originalChainExplosion=ChainExplosionFake;explosionScope={game.data(),server.data(),999};chainCalls=0;
        Check(TestChainActivation(chest,operationMemory.data())==37&&chainCalls==1&&eligible[12]==count+2,
            "new child gets one roll after native activation; production adapter preserves arguments and result");
        (void)TestChainActivation(chest,operationMemory.data());
        Check(chainCalls==1&&eligible[12]==count+2,"native caller mode guard prevents repeat child calls and rolls");explosionScope={};
        rackEnabled=breakableEnabled=false;

        Reset();Put(game,0x104,static_cast<uint8_t>(difficulty));runewordEnabled=true;originalApplyRuneword=ApplyRunewordFake;socketCalls=0;
        auto target=NewInventoryItem(901);UnitHead head;Head(target,head);socketCompletes=false;socketSucceeds=true;socketReplaces=false;
        WinningSeed(1000);(void)TestManualApply(game.data(),server.data(),42,head.id,177);
        Check(socketCalls==1&&eligible[13]==0,"partial rune insertion does not roll");
        socketCompletes=true;Check(TestManualApply(game.data(),server.data(),42,head.id,177)==1&&eligible[13]==1&&won[13]==1,"valid final insertion gets one 1/1000 roll on every difficulty");Run();
        Check(specifications.back().code==StatueCode(30)&&specifications.back().destination.x==1234,"runeword reward drops closed box at player feet");
        (void)TestManualApply(game.data(),server.data(),42,head.id,177);Check(eligible[13]==1,"existing or loaded runeword cannot reroll");
        // A later native refresh can clear the flag before reporting the same
        // final rune again. It is still the same craft, even when non-nested.
        void* targetData{};Read(target,0x10,targetData);unsigned flags{};Read(targetData,0x18,flags);
        flags&=~0x04000000u;std::memcpy(static_cast<char*>(targetData)+0x18,&flags,4);
        WinningSeed(1000);(void)TestManualApply(game.data(),server.data(),42,head.id,177);
        Check(eligible[13]==1&&specifications.size()==1&&!work,"same final-rune completion cannot roll or create a second Runebinder after a flag refresh");
        // A genuinely new final rune on the same base is a new craft.
        flags&=~0x04000000u;std::memcpy(static_cast<char*>(targetData)+0x18,&flags,4);Put(insertedRune,8,43u);
        WinningSeed(1000);(void)TestManualApply(game.data(),server.data(),43,head.id,177);
        Check(eligible[13]==2&&won[13]==2,"new final rune permits another craft on a reused base");Run();
        Check(specifications.size()==2,"separate crafts may each create one Runebinder");Put(insertedRune,8,42u);
        auto fresh=NewInventoryItem(901);Head(fresh,head);socketSucceeds=false;
        (void)TestManualApply(game.data(),server.data(),42,head.id,177);Check(eligible[13]==2,"failed insertion return cannot award despite a flag change");
        fresh=NewInventoryItem(901);Head(fresh,head);socketSucceeds=true;socketReplaces=true;
        (void)TestManualApply(game.data(),server.data(),42,head.id,177);Check(eligible[13]==2,"changed target identity cannot award");
        runewordEnabled=false;
    }
    // Losing natural rolls must also be claimed: a repeated notification must
    // not turn a single craft into extra lottery attempts.
    Reset();runewordEnabled=true;originalApplyRuneword=ApplyRunewordFake;
    socketCompletes=socketSucceeds=true;socketReplaces=false;
    auto losingTarget=NewInventoryItem(901);UnitHead losingHead;Head(losingTarget,losingHead);
    std::mt19937_64 losingEngine(567);Check(std::uniform_int_distribution<unsigned>(0,999)(losingEngine)!=0,"known losing natural roll fixture");
    randomEngine.seed(567);(void)TestManualApply(game.data(),server.data(),42,losingHead.id,177);
    Check(eligible[13]==1&&won[13]==0&&!work,"normal probability remains in force for a new completion");
    void* losingData{};Read(losingTarget,0x10,losingData);unsigned zeroFlags=0;std::memcpy(static_cast<char*>(losingData)+0x18,&zeroFlags,4);
    WinningSeed(1000);(void)TestManualApply(game.data(),server.data(),42,losingHead.id,177);
    Check(eligible[13]==1&&won[13]==0&&!work,"duplicate completion cannot retry a losing roll");
    GameLeft();std::memcpy(static_cast<char*>(losingData)+0x18,&zeroFlags,4);WinningSeed(1000);
    (void)TestManualApply(game.data(),server.data(),42,losingHead.id,177);
    Check(eligible[13]==1&&won[13]==1,"completion claims reset for a new game epoch");Run();
    runewordEnabled=false;
    Check(alternateBreakCalls>0,"distinct urn/jar handler was forwarded");
    std::puts("PASS: five expansion sources, all difficulties, native classification/ABI, failed/repeat guards, chain barrels, final insertion and closed-box placement.");
}

void SourceRuntimeTests() {
    auto mutableCatalog=std::make_shared<Catalog>(*catalog.load());
    mutableCatalog->banks[2].currencyReady=true;mutableCatalog->banks[2].currencies={901,902};catalog.store(mutableCatalog);
    Reset();chest={};chestPath={};operationMemory={};chestCalls=0;chestSucceeds=false;
    Put(chest,0,UnitHead{2,5,88});Put(chest,0x38,static_cast<void*>(chestPath.data()));
    Put(chest,0x10,static_cast<void*>(chestData.data()));Put(chestData,0,static_cast<void*>(chestRecord.data()));Put(chestRecord,0x15e,uint8_t{4});
    Put(chestPath,8,1234u);Put(chestPath,12,5678u);
    Put(operationMemory,0,static_cast<void*>(game.data()));Put(operationMemory,8,static_cast<void*>(chest.data()));Put(operationMemory,16,static_cast<void*>(server.data()));
    chestEnabled=true;
    WinningSeed(10000);Check(CollectorStatuesChestDispatch(operationMemory.data(),ChestFake)==17&&!work&&eligible[5]==0,"locked chest failure preserves native result and performs no roll");
    chestSucceeds=true;Check(CollectorStatuesChestDispatch(operationMemory.data(),ChestFake)==17&&chestCalls==2,"successful chest calls original exactly once");
    Check(eligible[5]==1&&won[5]==1,"one successful opening gets exactly one chest roll");Run();
    Check(edits==1&&specifications[0].code==StatueCode(22),"chest reward uses the new registered statue");
    (void)CollectorStatuesChestDispatch(operationMemory.data(),ChestFake);Check(eligible[5]==1,"repeat opened-chest click cannot reroll");
    for(const auto operationKind:{14,30,39,40,41,57,58,59}) {
        const unsigned objectClass=operationKind==14?372:operationKind==30?454:operationKind==39?354:operationKind==40?355:operationKind==41?356:operationKind==57?405:operationKind==58?407:406;
        Put(chest,4,objectClass);Put(chestRecord,0x15e,static_cast<uint8_t>(operationKind));Put(chest,12,0u);
        const auto previousCount=eligible[5].load();
        (void)CollectorStatuesChestDispatch(operationMemory.data(),ChestFake);
        Check(eligible[5]==previousCount+1,"bone, trapped and quest chests each receive one opening roll");
    }
    Put(chestRecord,0x15e,uint8_t{19});Put(chest,12,0u);const auto chestCount=eligible[5].load();
    (void)CollectorStatuesChestDispatch(operationMemory.data(),ChestFake);Check(eligible[5]==chestCount,"armor racks cannot roll the chest statue");
    Put(chest,4,5u);Put(chestRecord,0x15e,uint8_t{4});Put(chest,12,0u);
    Check(CollectorTestChestBridge(game.data(),chest.data(),server.data(),5,ChestBridgeFake)==17
        &&eligible[5]==chestCount+1,"production chest adapter forwards handler result and observes one opening");
    for(const auto cls:{418u,448u,477u,485u,500u,541u,544u}) {
        Put(chest,4,cls);Put(chest,12,0u);Put(chestRecord,0x15e,uint8_t{4});
        const auto count=eligible[5].load();(void)CollectorStatuesChestDispatch(operationMemory.data(),ChestFake);
        Check(eligible[5]==count,"barrels, rock piles, corpses, tombs and generic objects sharing chest code are excluded");
    }
    for(const auto cls:{46u,54u,125u,126u,142u,169u,182u,203u,419u,450u}) {
        Put(chest,4,cls);Put(chest,12,0u);Put(chestRecord,0x15e,uint8_t{14});
        const auto count=eligible[5].load();(void)CollectorStatuesChestDispatch(operationMemory.data(),ChestFake);
        Check(eligible[5]==count,"corpses, hidden stashes, hollow logs, coffins and breakables sharing bone-chest code are excluded");
    }
    Put(chest,4,5u);
    Reset();cubeCalls=0;cubeEnabled=true;originalCube=CubeFake;
    unitInventory=InventoryFake;firstItem=FirstFake;nextItem=NextFake;itemStat=QuantityFake;
    Put(inventoryMemory,0,0x01020304u);cubeContents={NewInventoryItem(901)};currencyRecipe=true;failedRecipe=false;
    WinningSeed(10000);(void)CollectorStatuesCube(game.data(),server.data(),nullptr,nullptr);
    Check(cubeCalls==1&&eligible[6]==0&&!work,"real Cube observer excludes a successful currency upgrade");
    cubeContents={NewInventoryItem(901),NewInventoryItem(903)};currencyRecipe=false;
    (void)CollectorStatuesCube(game.data(),server.data(),nullptr,nullptr);
    Check(eligible[6]==1&&won[6]==1,"crafting consumes currency but receives one independent Cube roll");Run();
    Check(edits==1&&specifications[0].code==StatueCode(23)&&specifications[0].destination.x==1234,"Cube reward is a closed statue at the player's feet");
    failedRecipe=true;WinningSeed(10000);(void)CollectorStatuesCube(game.data(),server.data(),nullptr,nullptr);
    Check(eligible[6]==1&&!work,"failed native transmutation never awards a box");
    Reset();gambleEnabled=true;originalGambleFull=FullFake;originalGambleOffer=FactoryFake;
    originalIdentify=IdentifyFake;originalPrice=PriceFake;createNativeItem=GambleCreatorFake;factoryCalls=identifyCalls=0;
    WinningSeed(100000);CollectorStatuesGambleFull(game.data(),source.data(),server.data(),nullptr);
    Check(eligible[7]==1&&won[7]==1&&nativeCreates==1&&factoryCalls==31,"32 stock items receive one roll and at most one substituted unique box");
    Check(gambleGeneration.count==0&&gambleGeneration.game==nullptr,"generation scope clears after stock construction");
    (void)CollectorTestGambleOfferBridge(game.data(),source.data(),77,35,path.data());
    Check(factoryCalls==32&&nativeCreates==1&&eligible[7]==1,"production JMP bridge forwards stack argument and partial refills get no additional roll");
    auto& offer=*nativeItems.front();Put(offer.unit,0x1bd,uint8_t{3});
    Check(CollectorStatuesPrice(server.data(),offer.unit.data(),0,nullptr,147,2)==250000,"gamble display/server price is fixed at 250000 in Normal");
    Check(CollectorStatuesSkipGambleRefill(game.data(),offer.unit.data()),"purchased authoritative gambling statue bypasses unsupported native refill");
    Put(offer.data,0,2u);Check(!CollectorStatuesSkipGambleRefill(game.data(),offer.unit.data()),"non-Unique copies cannot bypass native refill");Put(offer.data,0,7u);
    auto ordinaryStatue=NewInventoryItem(922);
    Check(!CollectorStatuesSkipGambleRefill(game.data(),ordinaryStatue),"other statue sources keep native refill");
    offline=false;Check(!CollectorStatuesSkipGambleRefill(game.data(),offer.unit.data()),"refill bypass requires supported offline state");offline=true;
    Check(!CollectorStatuesSkipGambleRefill(nullptr,offer.unit.data()),"refill bypass rejects a foreign or missing game");
    FakeNativeItem concealedOffer;
    Put(concealedOffer.unit,0,UnitHead{4,921,7777});Put(concealedOffer.unit,0x10,static_cast<void*>(concealedOffer.data.data()));
    Put(concealedOffer.unit,0x1bd,uint8_t{3});Put(concealedOffer.data,0,2u);
    Check(!CollectorStatuesSkipGambleRefill(game.data(),concealedOffer.unit.data()),"client-domain copies cannot bypass authoritative refill");
    const auto quoted=CollectorStatuesPrice(client.data(),concealedOffer.unit.data(),0,nullptr,147,2);
    Check(quoted==250000&&quoted==CollectorStatuesPrice(server.data(),offer.unit.data(),0,nullptr,147,2),
        "concealed client gamble quality and authoritative Unique produce the same purchase quote");
    Put(concealedOffer.unit,4,922u);
    Check(CollectorStatuesPrice(client.data(),concealedOffer.unit.data(),0,nullptr,147,2)==123,"other statue sources retain native gambling prices");
    Put(concealedOffer.unit,4,921u);
    Check(CollectorStatuesPrice(server.data(),offer.unit.data(),2,nullptr,147,1)==123,"other transaction kinds preserve native pricing");
    CollectorStatuesGambleIdentify(game.data(),server.data(),offer.unit.data(),0);
    Check(!identifyCalls,"purchase does not automatically reveal the registered gambling statue");
    CollectorStatuesGambleIdentify(game.data(),server.data(),concealedOffer.unit.data(),0);
    Check(identifyCalls==1,"purchase identification bypass still requires authoritative Unique quality");
    identifyCalls=0;
    CollectorStatuesGambleIdentify(game.data(),server.data(),source.data(),0);Check(identifyCalls==1,"ordinary gambles retain their automatic identification");
    createNativeItem=NativeCreateFake;
    Reset();terrorEnabled=true;nativeTerrorized=TerrorFake;terrorMonster=true;Put(game,0x104,uint8_t{0});
    // Force the first draw to miss Descent and the second to win Terror.
    std::mt19937_64 scan(88);for(;;){auto state=scan;(void)std::uniform_int_distribution<unsigned>(0,9999)(scan);
        if(std::uniform_int_distribution<unsigned>(0,99999)(scan)==0){randomEngine=state;break;}}
    CollectorStatuesObserveDeath(game.data(),source.data(),server.data(),0);
    Check(eligible[4]==1&&won[4]==1,"Normal-difficulty terrorized monster receives exactly one Terror Zone roll");Run();
    Check(std::any_of(specifications.begin(),specifications.end(),[](const auto& x){return x.code==StatueCode(24);}),"Terror Zone observer creates the matching unique box");
    terrorEnabled=false;chestEnabled=false;cubeEnabled=false;gambleEnabled=false;
    std::puts("PASS: real source observers, failed/repeat chest clicks, Cube completion/exclusions, player-feet rewards, one-roll gambling, production five-argument bridge, fixed pricing, unopened purchases and Normal Terror drops.");
}
void ShrineRuntimeTests() {
    for(unsigned difficulty=0;difficulty<3;++difficulty) {
        Reset();Put(game,0x104,static_cast<uint8_t>(difficulty));
        shrineEnabled=true;shrineOperation=ShrineFake;shrineSucceeds=false;replaceShrineIdentity=false;
        chest={};chestPath={};operationMemory={};
        Put(chest,0,UnitHead{2,5,88});Put(chest,0x38,static_cast<void*>(chestPath.data()));
        Put(chest,0x10,static_cast<void*>(chestData.data()));Put(chestData,0,static_cast<void*>(chestRecord.data()));Put(chestRecord,0x15e,uint8_t{2});
        Put(chestPath,8,1234u);Put(chestPath,12,5678u);
        Put(operationMemory,0,static_cast<void*>(game.data()));Put(operationMemory,8,static_cast<void*>(chest.data()));Put(operationMemory,16,static_cast<void*>(server.data()));
        WinningSeed(1000);Check(CollectorStatuesChestDispatch(operationMemory.data(),ShrineFake)==0&&!work&&eligible[8]==0,"failed shrine activation has no roll");
        shrineSucceeds=true;
        Check(CollectorStatuesChestDispatch(operationMemory.data(),ShrineFake)==1&&eligible[8]==1&&won[8]==1,"successful shrine activation receives exactly one 1/1000 roll on every difficulty");Run();
        Check(edits==1&&specifications.back().code==StatueCode(25)&&specifications.back().stateFlags==0,"shrine source creates the matching unopened unique statue");
        (void)CollectorStatuesChestDispatch(operationMemory.data(),ShrineFake);
        Check(eligible[8]==1&&!work,"cooling/depleted shrine cannot reroll from repeated clicks");
        Put(chest,12,0u);WinningSeed(1000);(void)CollectorStatuesChestDispatch(operationMemory.data(),ShrineFake);Run();
        Check(eligible[8]==2&&edits==2,"a genuinely recharged shrine can award again on its next activation");
        Put(chestRecord,0x15e,uint8_t{22});Put(chest,12,0u);(void)CollectorStatuesChestDispatch(operationMemory.data(),ShrineFake);
        Check(eligible[8]==2&&!work,"ordinary well operation is not a shrine");
        Put(chestRecord,0x15e,uint8_t{2});Put(chest,12,0u);(void)CollectorStatuesChestDispatch(operationMemory.data(),ChestFake);
        Check(eligible[8]==2&&!work,"unexpected native shrine handler cannot receive an award");
        Put(chest,12,0u);replaceShrineIdentity=true;(void)CollectorStatuesChestDispatch(operationMemory.data(),ShrineFake);
        Check(eligible[8]==2&&!work,"changed object identity is rejected after activation");
        Put(chest,8,88u);Put(chest,12,0u);replaceShrineIdentity=false;offline=false;
        (void)CollectorStatuesChestDispatch(operationMemory.data(),ShrineFake);Check(eligible[8]==2&&!work,"shrine rewards retain offline game restrictions");
        offline=true;Put(chest,12,0u);shrineEnabled=false;(void)CollectorStatuesChestDispatch(operationMemory.data(),ShrineFake);
        Check(eligible[8]==2&&!work,"disabled shrine validation cannot be bypassed");
    }
    std::puts("PASS: real shrine observer, all difficulties, 1/1000 source, successful/failed activation, cooldown, recharge, wells, handler/identity guards and native ground creation.");
}
}

namespace {
std::vector<uint8_t> compatibilityImage;
Mutations::InlineHookRequest compatibilityRequest{};
unsigned compatibilityBegins{},compatibilityStages{},compatibilityCommits{},compatibilityCancels{};
bool rejectRunewordStage{},rejectRunewordCommit{};
bool __cdecl CompatibilityBytes(const PluginContext* c,uint64_t rva,const void* bytes,uint32_t size) noexcept {
    return c==&context&&rva<=compatibilityImage.size()&&size<=compatibilityImage.size()-rva
        &&!std::memcmp(compatibilityImage.data()+rva,bytes,size);
}
Mutations::Result __cdecl CompatibilityBegin(const PluginContext*,Mutations::TransactionHandle* transaction) noexcept {
    ++compatibilityBegins;*transaction=1;return Mutations::Result::Success;
}
Mutations::Result __cdecl CompatibilityStage(const PluginContext* c,Mutations::TransactionHandle transaction,const Mutations::InlineHookRequest* request,Mutations::OperationHandle* operation) noexcept {
    ++compatibilityStages;
    Check(transaction==1&&request&&request->structSize==Mutations::InlineHookRequestSize,"real runeword installer submits the SDK hook ABI");
    Check(request->rva==0x46ee8c&&request->expectedSize==5&&request->target==reinterpret_cast<void*>(CollectorStatuesRunewordBridge),
        "only the internal apply CALL is hooked, never Grail-On's validated socket entry");
    Check(CompatibilityBytes(c,request->rva,request->expected,request->expectedSize),"staged CALL retains an exact expected-byte guard");
    compatibilityRequest=*request;*operation=1;return rejectRunewordStage?Mutations::Result::Conflict:Mutations::Result::Success;
}
Mutations::Result __cdecl CompatibilityCommit(const PluginContext*,Mutations::TransactionHandle,Mutations::CommitResult*) noexcept {
    ++compatibilityCommits;
    if(rejectRunewordCommit)return Mutations::Result::CommitFailed;
    std::fill_n(compatibilityImage.begin()+compatibilityRequest.rva,compatibilityRequest.expectedSize,uint8_t{0xcc});
    compatibilityImage[compatibilityRequest.rva]=0xe9;
    return Mutations::Result::Success;
}
Mutations::Result __cdecl CompatibilityCancel(const PluginContext*,Mutations::TransactionHandle) noexcept {
    ++compatibilityCancels;return Mutations::Result::Success;
}
void RunewordCompatibilityTests() {
    using namespace CollectorExpansionProfile;using namespace CollectorRunewordProfile;
    MutationService service{.serviceSize=MutationServiceSize,.serviceVersion=MutationService::AbiVersion,.beginTransaction=CompatibilityBegin,
        .stageInlineHook=CompatibilityStage,.commit=CompatibilityCommit,.cancelTransaction=CompatibilityCancel};
    const auto oldBase=context.exeBase;const auto oldCheck=fakeApi.checkExpectedBytes;const auto oldApply=originalApplyRuneword;
    compatibilityImage.assign(0x500000,0);
    auto copy=[&](uintptr_t rva,const auto& bytes){std::copy(bytes.begin(),bytes.end(),compatibilityImage.begin()+rva);};
    copy(SocketBodyRva,SocketBody);copy(ApplyRunewordRva,ApplyRuneword);copy(ApplyTailRva,ApplyTail);copy(RunewordRecordRva,RunewordRecord);
    copy(ApplyCallerRva,ApplyCaller);
    const auto original=compatibilityImage;
    // Same 16-byte entry witness that the installed Grail-On source requires.
    constexpr auto grailSocketEntry=CollectorProfile::Hex("405355565741564883ec70488b05b6c7");
    context.exeBase=reinterpret_cast<uintptr_t>(compatibilityImage.data());fakeApi.checkExpectedBytes=CompatibilityBytes;
    Check(CompatibilityBytes(&context,0x46eb00,grailSocketEntry.data(),static_cast<uint32_t>(grailSocketEntry.size())),"Grail-On's socket-entry admission passes before installation");
    Check(InstallRuneword(&context,&service)&&compatibilityBegins==1&&compatibilityStages==1&&compatibilityCommits==1,"actual installer commits exactly one guarded CALL-site hook");
    Check(CompatibilityBytes(&context,0x46eb00,grailSocketEntry.data(),static_cast<uint32_t>(grailSocketEntry.size())),"Grail-On's identical socket-entry admission still passes after installation");
    Check(std::equal(original.begin(),original.begin()+ApplyCallRva,compatibilityImage.begin())
        &&std::equal(original.begin()+ApplyCallRva+5,original.end(),compatibilityImage.begin()+ApplyCallRva+5),"no bytes outside the five-byte apply CALL change");
    Check(CollectorStatuesRunewordReturn==context.exeBase+0x46ee91,"adapter resumes at the original native return address");
    compatibilityImage=original;compatibilityImage[SocketEntryRva]^=1;const auto before=compatibilityBegins;
    Check(!InstallRuneword(&context,&service)&&compatibilityBegins==before,"unknown socket body rejects installation without opening a transaction");
    compatibilityImage=original;rejectRunewordStage=true;
    Check(!InstallRuneword(&context,&service)&&compatibilityCancels==1&&compatibilityImage==original,"refused hook is cancelled and leaves all native bytes unchanged");rejectRunewordStage=false;
    rejectRunewordCommit=true;
    Check(!InstallRuneword(&context,&service)&&compatibilityImage==original,"failed transaction does not claim runeword support");rejectRunewordCommit=false;
    context.exeBase=oldBase;fakeApi.checkExpectedBytes=oldCheck;originalApplyRuneword=oldApply;

    Reset();runewordEnabled=true;originalApplyRuneword=ApplyRunewordFake;socketCompletes=socketSucceeds=true;socketReplaces=false;
    auto target=NewInventoryItem(901);socketCalls=0;
    Check(CollectorTestRunewordBridge(target,insertedRune.data(),177,client.data())==1&&socketCalls==1&&eligible[13]==0&&!work,
        "foreign caller player is not observed; original application and result remain intact");
    Reset();runewordEnabled=false;target=NewInventoryItem(901);socketCalls=0;
    Check(CollectorTestRunewordBridge(target,insertedRune.data(),177,server.data())==1&&socketCalls==1&&!work,"disabled observer still forwards native application once");
    Reset();runewordEnabled=true;target=NewInventoryItem(901);socketCalls=0;offline=false;
    Check(CollectorTestRunewordBridge(target,insertedRune.data(),177,server.data())==1&&socketCalls==1&&!work,"unsupported game state forwards native application without a reward");offline=true;
    runewordEnabled=false;
    std::puts("PASS: Grail-On socket-entry admission unchanged after actual CALL-site installation, exact mutation scope, guarded failures, production R14-player adapter, native ABI/result and observer isolation.");
}
}

#include "breakable_tests.h"

int wmain(int argc,wchar_t** argv) {
    std::setvbuf(stdout,nullptr,_IONBF,0);
    Check(argc==2,"active testing data folder argument");
    const std::filesystem::path dataRoot=argv[1];
    context.modDirectory=argv[1];
    LoadMonstats(dataRoot/L"data/global/excel/monstats.txt");
    std::ifstream levels(dataRoot/L"data/global/excel/levels.txt");
    const auto areas=ReadAreas(levels);
    Check(areas.at(39).cow&&areas.at(198).descent&&!areas.at(198).floor,"Cow and entrance separated from acts");
    for(unsigned floor=1;floor<=60;++floor) {
        const auto area=areas.at(137+floor);
        Check(area.floor==floor&&area.descent,"all real floors mapped");
        for(unsigned difficulty=0;difficulty<3;++difficulty) {
            auto chance=Eligible({area,difficulty,4,false});
            Check(chance.values[0].statue==1+(floor-1)/10&&chance.values[0].denominator==10000,"floor statue and 0.01 percent");
            Check(chance.count==(difficulty==2?2u:1u),"Descent unaffected by act chance or difficulty");
        }
        const auto checkpoint=Eligible({area,2,4,floor%10==0});
        Check(checkpoint.values[0].denominator==(floor%10==0?1000u:10000u),"checkpoint rate only for actual checkpoint boss");
    }
    for(int act=0;act<5;++act)for(int cls=0;cls<8;++cls) {
        const auto chances=Eligible({Area{.act=act},2,cls,false});
        Check(chances.count==2&&chances.values[0].statue==7+static_cast<unsigned>(act)
            &&chances.values[1].statue==13+static_cast<unsigned>(cls),"all five acts and eight matching classes");
        Check(chances.values[0].denominator==1000000&&chances.values[1].denominator==1000000,"0.0001 percent act/class");
        Check(Eligible({Area{.act=act},0,cls,false}).count==0&&Eligible({Area{.act=act},1,cls,false}).count==0,"Hell-only act/class");
    }
    Check(Eligible({areas.at(39),2,1,false}).values[0].statue==12,"Cow replaces act statue");
    Check(Eligible({areas.at(39),0,1,false}).count==0,"Cow requires Hell");
    Check(Eligible({areas.at(198),2,1,false}).count==1,"entrance has class only");
    Check(Eligible({areas.at(138),2,-1,false}).count==1,"unknown class never defaults to local class");
    Check(Eligible({Area{.act=2},2,8,false}).count==1,"unknown future class never maps to another statue");
    unsigned draws{},awards{};
    Roll({Area{.act=0},2,0,false},[&](unsigned denominator) {++draws;return draws==1?denominator-1:0;},
        [&](const Chance& value) {Check(value.statue==13,"class rolls independently when act misses");++awards;});
    Check(draws==2&&awards==1,"one independent draw per eligible category");
    draws=awards=0;
    Roll({Area{.act=0},2,0,false},[&](unsigned) {++draws;return 0;},[&](const Chance&) {++awards;});
    Check(draws==2&&awards==2,"both independent categories can win");
    Check(!CheckpointFloor("descent20_escort")&&!CheckpointFloor("descent20_ismail_2")&&!CheckpointFloor("descent70_diablo"),"escorts and nonexistent variants are not checkpoint bosses");
    for(unsigned statue=1;statue<=20;++statue)
        Check((StatueCode(statue)&255)=='s',"all 20 statue codes remain mapped");
    std::ifstream original(dataRoot/L"data/global/excel/levels.txt");
    std::string contents((std::istreambuf_iterator<char>(original)),{});
    auto missing=contents;missing.replace(missing.find("LevelName"),9,"NoNameKey");
    Reject([&] {std::istringstream input(missing);ReadAreas(input);},"missing required column rejected");
    Reject([&] {std::istringstream input("Id\tAct\tName\tLevelName\tLevelType\tId\n");ReadAreas(input);},"duplicate header rejected");
    Reject([&] {std::istringstream input("Id\tAct\tName\tLevelName\tLevelType\n");ReadAreas(input);},"incomplete catalog rejected");
    std::ostringstream reordered;
    reordered<<"LevelType\tLevelName\tName\tAct\tId\n";
    constexpr unsigned types[]{10,8,4,3,33,35};
    for(unsigned floor=1;floor<=60;++floor)
        reordered<<types[(floor-1)/10]<<"\tGrailerDescentFloor"<<floor<<"\tFloor\t4\t"<<(137+floor)<<'\n';
    reordered<<"10\tGrailerDescentEntrance\tEntrance\t4\t198\n2\tMoo Moo Farm\tAct 1 - Moo Moo Farm\t0\t39\n";
    std::istringstream reorderedInput(reordered.str());
    Check(ReadAreas(reorderedInput).at(197).floor==60,"reordered source columns resolve by exact header name");

    dropOwner=&context;dropInventory=&fakeInventory;dropThreads=&fakeThreads;dropTables=&fakeTables;
    singlePlayer=Single;findServerUnit=Find;unitRoom=Room;roomLevel=RoomId;localContext=ContextIndex;localPlayer=Client;createNativeItem=NativeCreateFake;placeNativeItem=NativePlaceFake;setNativeItemFlag=NativeFlagFake;roomContains=Contains;
    Refresh(&context,nullptr,nullptr);
    Check(catalog.load()&&catalog.load()->banks[2].ready,"actual data resolves compiled catalog");
    badStride=true;Refresh(&context,nullptr,nullptr);Check(!catalog.load(),"unknown compiled layout fails closed");badStride=false;
    badBoss=true;Refresh(&context,nullptr,nullptr);Check(!catalog.load(),"incomplete checkpoint catalog fails closed");badBoss=false;
    Refresh(&context,nullptr,nullptr);installed.store(true);

    Reset();
    Check(PlayerOwner(server.data(),game.data())==server.data(),"direct player credit");
    Owned(pet,dataA,ownerA,0,1);
    Check(PlayerOwner(pet.data(),game.data())==server.data(),"mercenary/summon player owner credit");
    Owned(summon,dataB,ownerB,1,2);
    Check(PlayerOwner(summon.data(),game.data())==server.data(),"nested summon owner credit");
    Put(ownerA,0x6c,1u);Put(ownerA,0x68,3u);
    Check(!PlayerOwner(pet.data(),game.data()),"ownership cycle fails closed");

    Reset();WinningSeed(10000);
    CollectorStatuesObserveDeath(game.data(),source.data(),server.data(),0);
    Check(edits==0&&eligible[0]==1&&eligible[3]==1,"observer queues rather than mutates and counts one kill per category");
    Run();Check(edits==1&&specifications[0].code==Items::MakeItemCode("s01"),"real observer/queue produces matching box");
    Check(created[0]==1&&specifications[0].destination.x==1234&&specifications[0].destination.y==5678,"real native request uses victim position");

    // Choose a deterministic draw that wins 1/1,000 but misses 1/10,000.
    std::mt19937_64 bossEngine(765),bossState;
    for(;;) {
        bossState=bossEngine;auto ordinary=bossState;
        if(std::uniform_int_distribution<unsigned>(0,999)(bossEngine)==0
            &&std::uniform_int_distribution<unsigned>(0,9999)(ordinary)!=0)break;
    }
    const auto& bossMap=catalog.load()->banks[2].checkpointFloors;
    const auto firstBoss=std::find_if(bossMap.begin(),bossMap.end(),[](auto pair) {return pair.second==10;})->first;
    Reset();sourceLevel=playerLevel=147;Put(source,4,firstBoss);randomEngine=bossState;
    CollectorStatuesObserveDeath(game.data(),source.data(),server.data(),0);
    Check(won[0]==1,"actual checkpoint boss uses enhanced 1/1,000 roll");Run();
    Reset();sourceLevel=playerLevel=148;Put(source,4,firstBoss);randomEngine=bossState;
    CollectorStatuesObserveDeath(game.data(),source.data(),server.data(),0);
    Check(won[0]==0,"same boss model outside its checkpoint retains normal rate");
    Reset();sourceLevel=playerLevel=147;randomEngine=bossState;
    CollectorStatuesObserveDeath(game.data(),source.data(),server.data(),0);
    Check(won[0]==0,"checkpoint escorts retain normal rate");

    for(unsigned cls=0;cls<8;++cls) {
        Reset();sourceLevel=playerLevel=2;Put(server,4,cls);Put(client,4,cls);
        Owned(pet,dataA,ownerA,0,1);Owned(summon,dataB,ownerB,1,2);
        WinningSeed(1000000);
        // Unknown act deliberately leaves the real observer only a class roll.
        auto classCatalog=std::make_shared<Catalog>(*catalog.load());classCatalog->areas[2].act=-1;
        const auto previous=catalog.exchange(classCatalog);
        CollectorStatuesObserveDeath(game.data(),source.data(),summon.data(),0);
        Check(eligible[3]==1&&won[3]==1,"all eight classes receive their owned summon kill credit");
        Run();Check(edits==1&&specifications[0].code==StatueCode(13+cls),"actual owned summon class reward matches credited class only");
        catalog.store(previous);
    }

    Reset();sourceLevel=playerLevel=39;
    CollectorStatuesObserveDeath(game.data(),source.data(),server.data(),0);
    Check(eligible[2]==1&&eligible[3]==1&&eligible[1]==0&&eligible[0]==0,"actual observer Cow excludes Act I");
    Reset();sourceLevel=playerLevel=198;
    CollectorStatuesObserveDeath(game.data(),source.data(),server.data(),0);
    Check(eligible[3]==1&&eligible[1]==0&&eligible[0]==0,"actual entrance excludes Act V and floor statue");
    Reset();sourceLevel=playerLevel=2;Put(game,0x104,uint8_t{1});
    CollectorStatuesObserveDeath(game.data(),source.data(),server.data(),0);
    Check(eligible[1]==0&&eligible[3]==0,"actual non-Hell campaign does not roll");
    Reset();offline=false;
    CollectorStatuesObserveDeath(game.data(),source.data(),server.data(),0);
    Check(eligible[0]==0&&eligible[3]==0,"unsupported nonoffline mode untouched");
    Reset();Owned(source,dataA,ownerA,0,1);
    CollectorStatuesObserveDeath(game.data(),source.data(),server.data(),0);
    Check(eligible[0]==0&&eligible[3]==0,"player pet deaths cannot generate statues");

    Reset();QueueAward({game.data(),epoch.load(),138,111,222,20,Category::Class});playerLevel=139;Run();
    Check(edits==0&&failed==1,"level transition cannot place box in wrong map");
    Reset();QueueAward({game.data(),epoch.load(),138,111,222,20,Category::Class});active=nullptr;Run();
    Check(edits==0,"stale game cannot create items");
    Reset();QueueAward({game.data(),epoch.load(),138,111,222,20,Category::Class});GameLeft();
    Check(queueSize==0&&!queued,"game exit clears queued awards");
    Reset();rejectCreation=true;QueueAward({game.data(),epoch.load(),138,111,222,20,Category::Class});Run();
    Check(edits==0&&failed==1&&warnings==1,"native creation failure reported without an inventory fallback");
    Reset();
    QueueAward({game.data(),epoch.load(),138,111,222,20,Category::Class});
    QueueAward({game.data(),epoch.load(),138,111,222,20,Category::Class});Run();
    Check(edits==2&&specifications[0].code==specifications[1].code&&specifications[0].quality==Items::Quality::Unique&&specifications[0].stateFlags==0,"repeated statue wins remain unique and allowed");
    std::ostringstream repeatDefinitions;
    repeatDefinitions<<"code\tnolimit\tindex\n";
    for(unsigned n=1;n<=CollectorStatues::Count;++n)repeatDefinitions<<'s'<<(n/10)<<(n%10)<<"\t1\tStatue "<<n<<'\n';
    std::istringstream repeatInput(repeatDefinitions.str());ValidateRepeatableStatues(repeatInput);
    auto missingRepeat=repeatDefinitions.str();missingRepeat.replace(missingRepeat.find("s01\t1"),5,"s01\t0");
    Reject([&] {std::istringstream input(missingRepeat);ValidateRepeatableStatues(input);},"repeat-unique data must be enabled before native spawning");
    auto sourceAward=[&] {
        Award award{game.data(),epoch.load(),138,1234,5678,1,Category::Descent};
        award.sourceId=5;award.sourceClass=30;return award;
    };
    Reset();separateRooms=true;Put(playerPath,2,uint16_t{1300});
    QueueAward(sourceAward());Run();
    Check(edits==1&&specifications[0].room==&sourceLevel&&specifications[0].destination.x==1234,
        "distant kill uses the freshly resolved corpse room, not the player's different room");
    Reset();separateRooms=true;sourceMissing=true;Put(playerPath,2,uint16_t{1300});
    QueueAward(sourceAward());Run();
    Check(edits==1&&specifications[0].room==&playerLevel&&specifications[0].destination.x==1300,
        "vanished corpse falls back to valid player coordinates and matching room");
    Reset();auto zero=sourceAward();zero.x=0;QueueAward(zero);Run();
    Check(edits==1&&specifications[0].destination.x==1234&&specifications[0].destination.y==5678,
        "zero source coordinate never reaches native placement");
    Reset();noValidRoom=true;QueueAward(sourceAward());Run();
    Check(edits==0&&nativeCreates==0&&nativePlacements==0&&failed==1,
        "invalid rooms are rejected before any native item allocation or publication");
    Reset();badQuality=true;QueueAward(sourceAward());Run();
    Check(edits==0&&nativeCreates==1&&nativePlacements==0&&!installed,
        "unexpected native quality is never published and disables further drops");
    QueueAward(sourceAward());Run();Check(nativeCreates==1,"fail-closed state also stops already queued follow-up awards");
    Reset();badIdentification=true;QueueAward(sourceAward());Run();
    Check(edits==0&&nativeFlagEdits==1&&nativePlacements==0&&!installed,
        "an item that remains identified cannot be published as a box");
    Reset();badPlacement=true;QueueAward(sourceAward());Run();
    Check(edits==0&&nativeCreates==1&&nativePlacements==1&&created[0]==0&&!installed,
        "native return alone is not success: actual room and coordinates must be verified");
    Reset();QueueAward(sourceAward());Run();
    Check(edits==1&&nativeCreates==1&&nativeFlagEdits==1&&nativePlacements==1
        &&specifications[0].quality==Items::Quality::Unique&&specifications[0].stateFlags==0,
        "creation, unidentification and room publication occur in the required order");
    std::puts("PASS: native numeric class IDs, real source rooms, coordinate fallback, pre-publication identification, post-placement verification and fail-closed state.");
    SourceRuntimeTests();
    ShrineRuntimeTests();
    ExpansionRuntimeTests();
    BreakableRuntimeTests();
    BreakableInstallerTests();
    RunewordCompatibilityTests();
    Stop();
    std::puts("PASS: statue probabilities, active floor/boss catalog, exclusions, 8 classes, ownership, RNG, authoritative native room-validated ground creation and lifecycle.");
}
