// Included after the other real-source fixtures, before wmain.
namespace {
bool recursiveChain{};
unsigned chainMutation{};
int __fastcall RecursiveExplosionFake(void* operation) {
    ++chainCalls;void* object{};Check(Read(operation,8,object),"native chain receives its operation argument");
    if(recursiveChain) {
        if(object==chest.data())(void)TestChainActivation(chainChild,operation);
        else if(object==chainChild.data())(void)TestChainActivation(chainGrandchild,operation);
    }
    if(chainMutation==1)Put(chainChild,4,12u);
    if(chainMutation==2)Put(chainChild,8,123u);
    if(chainMutation==3)Put(chainChild,12,2u);
    if(chainMutation==4)++epoch;
    if(chainMutation==5)offline=false;
    if(chainMutation==6)chainLookupReplace=true;
    return 37;
}
int __fastcall RootExplosionFake(void* operation) {
    Put(chest,12,1u);(void)RecursiveExplosionFake(operation);return 1;
}
void FreshChain() {
    Reset();breakableEnabled=chestEnabled=true;
    chest={};chestData={};chestRecord={};chestPath={};operationMemory={};
    Put(chest,0,UnitHead{2,11,88});Put(chest,0x10,static_cast<void*>(chestData.data()));
    Put(chestData,0,static_cast<void*>(chestRecord.data()));Put(chestRecord,0x15e,uint8_t{7});
    Put(chest,0x38,static_cast<void*>(chestPath.data()));Put(chestPath,8,1234u);Put(chestPath,12,5678u);
    Put(operationMemory,0,static_cast<void*>(game.data()));Put(operationMemory,8,static_cast<void*>(chest.data()));
    Put(operationMemory,16,static_cast<void*>(server.data()));Put(operationMemory,32,11u);
    chainChild={};chainGrandchild={};chainLookupReplace=recursiveChain=false;chainMutation=chainCalls=0;
    Identity(chainChild,2,11,89);Identity(chainGrandchild,2,11,90);
    Put(chainChild,0x38,static_cast<void*>(chestPath.data()));Put(chainGrandchild,0x38,static_cast<void*>(chestPath.data()));
    originalChainExplosion=RecursiveExplosionFake;explodingOperation=RootExplosionFake;
    explosionScope={game.data(),server.data(),88};
}
void BreakableRuntimeTests() {
    for(unsigned difficulty=0;difficulty<3;++difficulty) {
        FreshChain();Put(game,0x104,static_cast<uint8_t>(difficulty));recursiveChain=true;
        Check(CollectorStatuesChestDispatch(operationMemory.data(),RootExplosionFake)==1&&chainCalls==3&&eligible[12]==3,
            "one parent and two recursively activated children receive exactly one roll each on all difficulties");
        (void)CollectorStatuesChestDispatch(operationMemory.data(),RootExplosionFake);
        Check(eligible[12]==3&&chainCalls==4,"repeated root and already active descendants cannot reroll");
        Check(explosionScope.sourceId==88&&!observingChest,"dispatcher restores its outer explosion/observation scope");
    }
    for(unsigned invalid=0;invalid<12;++invalid) {
        FreshChain();Put(chainChild,12,1u);Put(operationMemory,8,static_cast<void*>(chainChild.data()));
        switch(invalid) {
        case 0:explosionScope={};break;
        case 1:breakableEnabled=false;break;
        case 2:offline=false;break;
        case 3:Put(operationMemory,0,static_cast<void*>(dataA.data()));break;
        case 4:Put(operationMemory,16,static_cast<void*>(client.data()));break;
        case 5:explosionScope.player=client.data();Put(operationMemory,16,static_cast<void*>(client.data()));break;
        case 6:Put(operationMemory,32,12u);break;
        case 7:Put(chainChild,4,12u);break;
        case 8:explosionScope.sourceId=89;break;
        case 9:Put(chainChild,12,0u);break;
        case 10:Put(chainChild,12,2u);break;
        case 11:chainLookupReplace=true;break;
        }
        Check(CollectorTestChainBridge(operationMemory.data())==37&&chainCalls==1&&eligible[12]==0&&!work,
            "invalid scope/game/player/class/identity/mode still forwards original once, preserving result without a roll");
    }
    for(unsigned mutation=1;mutation<=6;++mutation) {
        FreshChain();Put(chainChild,12,1u);Put(operationMemory,8,static_cast<void*>(chainChild.data()));chainMutation=mutation;
        Check(CollectorTestChainBridge(operationMemory.data())==37&&chainCalls==1&&eligible[12]==0&&!work,
            "identity/mode/session/game changes during native explosion reject stale observations");
    }
    FreshChain();WinningSeed(100000);
    Check(TestChainActivation(chainChild,operationMemory.data())==37&&eligible[12]==1&&won[12]==1&&work,
        "natural winning child roll queues the registered breakable box");
    Run();Check(specifications.size()==1&&specifications[0].code==StatueCode(29)&&specifications[0].stateFlags==0,
        "natural child reward is an unopened breakable box");
    explosionScope={};breakableEnabled=false;
    std::puts("PASS: production recursive-chain adapter, native call/result, parent/children once, all difficulties, repeat and identity/session/player guards, natural probability and closed-box creation.");
}

std::vector<uint8_t> breakableImage;
std::vector<Mutations::InlineHookRequest> breakableRequests;
unsigned breakableBegins{},breakableStages{},breakableCommits{},breakableCancels{},refuseBreakableStage{};
bool refuseBreakableCommit{};
bool __cdecl BreakableBytes(const PluginContext* c,uint64_t rva,const void* bytes,uint32_t size) noexcept {
    return c==&context&&rva<=breakableImage.size()&&size<=breakableImage.size()-rva
        &&!std::memcmp(breakableImage.data()+rva,bytes,size);
}
Mutations::Result __cdecl BreakableBegin(const PluginContext*,Mutations::TransactionHandle* transaction) noexcept {
    ++breakableBegins;breakableRequests.clear();*transaction=1;return Mutations::Result::Success;
}
Mutations::Result __cdecl BreakableStage(const PluginContext* c,Mutations::TransactionHandle transaction,const Mutations::InlineHookRequest* request,Mutations::OperationHandle* operation) noexcept {
    ++breakableStages;Check(transaction==1&&request&&request->structSize==Mutations::InlineHookRequestSize,"breakable installer submits SDK hook ABI");
    const auto index=breakableRequests.size();
    Check((index==0&&request->rva==0x592cbf&&request->expectedSize==11&&request->target==reinterpret_cast<void*>(CollectorStatuesObjectDamageBridge))
        ||(index==1&&request->rva==0x593bf3&&request->expectedSize==5&&request->target==reinterpret_cast<void*>(CollectorStatuesChainBridge)),
        "only the alternate dispatcher and recursive CALL are staged together");
    Check(BreakableBytes(c,request->rva,request->expected,request->expectedSize),"each hook has its exact byte guard");
    breakableRequests.push_back(*request);*operation=index+1;
    return refuseBreakableStage==index+1?Mutations::Result::Conflict:Mutations::Result::Success;
}
Mutations::Result __cdecl BreakableCommit(const PluginContext*,Mutations::TransactionHandle,Mutations::CommitResult*) noexcept {
    ++breakableCommits;Check(breakableRequests.size()==2,"both hooks commit in one transaction");
    if(refuseBreakableCommit)return Mutations::Result::CommitFailed;
    for(const auto& request:breakableRequests) {
        std::fill_n(breakableImage.begin()+request.rva,request.expectedSize,uint8_t{0xcc});breakableImage[request.rva]=0xe9;
    }
    return Mutations::Result::Success;
}
Mutations::Result __cdecl BreakableCancel(const PluginContext*,Mutations::TransactionHandle) noexcept {
    ++breakableCancels;return Mutations::Result::Success;
}
void BreakableInstallerTests() {
    using namespace CollectorExpansionProfile;using namespace CollectorBreakableProfile;
    MutationService service{.serviceSize=MutationServiceSize,.serviceVersion=MutationService::AbiVersion,.beginTransaction=BreakableBegin,
        .stageInlineHook=BreakableStage,.commit=BreakableCommit,.cancelTransaction=BreakableCancel};
    const auto oldBase=context.exeBase;const auto oldCheck=fakeApi.checkExpectedBytes;
    const auto oldExplosion=originalChainExplosion;const auto oldOperation=explodingOperation;
    const auto oldChainReturn=CollectorStatuesChainReturn,oldDamageReturn=CollectorStatuesObjectDamageReturn;
    breakableImage.assign(0x600000,0);
    auto copy=[&](uintptr_t rva,const auto& bytes){std::copy(bytes.begin(),bytes.end(),breakableImage.begin()+rva);};
    copy(ObjectDamageWindowRva,ObjectDamageWindow);copy(BreakableOperationRva,BreakableOperation);
    copy(ExplodingOperationRva,ExplodingOperation);copy(ChainExplosionRva,ChainExplosion);
    // Deliberately different from the historical foreign detour. The plugin
    // must not inspect, overwrite or call this mode-setter entry directly.
    std::fill_n(breakableImage.begin()+0x34e5f0,32,uint8_t{0x42});
    const auto original=breakableImage;
    context.exeBase=reinterpret_cast<uintptr_t>(breakableImage.data());fakeApi.checkExpectedBytes=BreakableBytes;
    Check(InstallBreakables(&context,&service)&&breakableBegins==1&&breakableStages==2&&breakableCommits==1,
        "actual installer accepts full native explosion contract despite unrelated mode-setter entry bytes");
    Check(CollectorStatuesChainReturn==context.exeBase+0x593bf8&&CollectorStatuesObjectDamageReturn==context.exeBase+0x592cca
        &&reinterpret_cast<uintptr_t>(originalChainExplosion)==context.exeBase+0x593ab0,"helper and original return addresses match native ABI");
    for(size_t i=0;i<original.size();++i)if(!(i>=0x592cbf&&i<0x592cca)&&!(i>=0x593bf3&&i<0x593bf8))
        Check(original[i]==breakableImage[i],"all bytes outside the two exact spans remain unchanged, including mode setter and original activation CALL");
    for(const auto rva:{size_t{0x593c8b},size_t{0x593b81},size_t{0x593bf3},size_t{0x592c40},size_t{0x58e890},size_t{0x58ea20}}) {
        breakableImage=original;breakableImage[rva]^=1;const auto begins=breakableBegins;
        Check(!InstallBreakables(&context,&service)&&breakableBegins==begins,"unknown full body/caller/CALL/handler/dispatcher refuses before mutation");
    }
    for(unsigned stage=1;stage<=2;++stage) {
        breakableImage=original;refuseBreakableStage=stage;const auto cancels=breakableCancels,commits=breakableCommits;
        Check(!InstallBreakables(&context,&service)&&breakableCancels==cancels+1&&breakableCommits==commits&&breakableImage==original,
            "either refused hook cancels the pair without installing partial support");
    }
    refuseBreakableStage=0;refuseBreakableCommit=true;
    Check(!InstallBreakables(&context,&service)&&breakableImage==original,"failed atomic commit does not claim support or change bytes");
    refuseBreakableCommit=false;context.exeBase=oldBase;fakeApi.checkExpectedBytes=oldCheck;
    originalChainExplosion=oldExplosion;explodingOperation=oldOperation;
    CollectorStatuesChainReturn=oldChainReturn;CollectorStatuesObjectDamageReturn=oldDamageReturn;
    std::puts("PASS: real breakable installer accepts unrelated mode-setter bytes, mutates exactly the two intended spans, guards the complete helper through RET and rejects/cancels unknown or refused contracts.");
}
}
