// Exercise the production mid-purchase assembly adapter with hostile callback
// clobbers. No native game code or game process is used by this test.
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
extern "C" {
uintptr_t CollectorStatuesRunewordReturn{};
void CollectorStatuesApplyRuneword() {std::abort();}
uintptr_t CollectorStatuesGambleFullReturn{},CollectorStatuesGambleOfferReturn{},CollectorStatuesGambleIdentifyReturn{},CollectorStatuesChestReturn{};
uintptr_t CollectorStatuesObjectDamageReturn{},CollectorStatuesRackArmorReturn{},CollectorStatuesRackWeaponReturn{},CollectorStatuesChainReturn{};
void CollectorStatuesRackArmor() {std::abort();}
void CollectorStatuesRackWeapon() {std::abort();}
void CollectorStatuesChainExplosion() {std::abort();}
uintptr_t CollectorStatuesGambleRefillReturn{},CollectorStatuesGambleRefillSkip{},CollectorStatuesGambleCodeEntry{};
void CollectorStatuesGambleFull() {std::abort();}
void CollectorStatuesGambleOffer() {std::abort();}
void CollectorStatuesGambleIdentify() {std::abort();}
void CollectorStatuesChestDispatch() {std::abort();}
uint64_t RefillCapture[32]{},RefillExpectedFlags{},RefillPredicateArgs[2]{};
unsigned RefillSkip{},RefillGetterCalls{};
int RunRefillBridge(unsigned);
}
void Check(bool good,const char* message) {if(!good){std::fprintf(stderr,"FAIL: %s\n",message);std::exit(1);}}
int main() {
    for(unsigned skip:{0u,1u}) {
        RefillGetterCalls=0;
        Check(RunRefillBridge(skip)==static_cast<int>(skip),"correct native refill/success continuation selected");
        Check(RefillGetterCalls==(skip?0u:1u),"statue bypass makes no native refill call; ordinary item calls original exactly once");
        Check(RefillPredicateArgs[0]==0x1111&&RefillPredicateArgs[1]==0x2222,"native R13 game and R12 purchased item passed to predicate");
        const std::array<uint64_t,7> expected{0x123456789abcdef,skip?0x3333u:0x2222u,0x4444,0x5555,0x6666,0x7777,0x8888};
        for(size_t i=0;i<expected.size();++i)Check(RefillCapture[i]==expected[i],"live volatile registers restored before native continuation");
        Check(RefillCapture[7]==RefillExpectedFlags,"live flags restored after callback");
        Check(RefillCapture[8]==0x1111&&RefillCapture[9]==0x2222,"nonvolatile native game/item registers preserved");
        for(size_t i=10;i<22;++i)Check(RefillCapture[i]==UINT64_MAX,"XMM0 through XMM5 restored after hostile predicate");
        for(size_t i=22;i<26;++i)Check(RefillCapture[i]==90+i,"native caller stack arguments preserved");
        if(!skip)Check(RefillCapture[26]==CollectorStatuesGambleRefillReturn,"native code getter receives the original CALL return address");
    }
    std::puts("PASS: production gambling-refill adapter, statue success acknowledgement, ordinary original call, native return address, GPR/flags/XMM preservation and caller stack.");
}
