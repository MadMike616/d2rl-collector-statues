#include "../src/source_policy.h"
#include "../src/source_catalog.h"
#include <cstdio>
#include <cstdlib>
#include <sstream>
using namespace CollectorSources;
using namespace CollectorStatues;
using namespace CollectorDrops;
void Check(bool good,const char* reason) {if(!good){std::fprintf(stderr,"FAIL: %s\n",reason);std::exit(1);}}
template<class F> void Reject(F&& f,const char* reason) {try{f();}catch(const std::exception&){return;}Check(false,reason);}
int main(int argc,char** argv) {
    if(argc==3) {
        std::ifstream activeMisc(argv[1]),activeTypes(argv[2]);
        const auto actual=CurrencyCodes(activeMisc,activeTypes);
        Check(actual.contains(D2RL::Items::MakeItemCode("r01"))&&actual.contains(D2RL::Items::MakeItemCode("r33"))
            &&actual.contains(D2RL::Items::MakeItemCode("gcv")),"active tables contain standard gem/rune exclusions");
        std::printf("PASS: active gem/rune catalog resolved %zu codes through named type inheritance.\n",actual.size());
    } else Check(argc==1,"optional arguments are active misc.txt and itemtypes.txt");
    const std::array gemBefore{CubeItem{1,100,3,true}},gemAfter{CubeItem{2,101,1,true}};
    auto outcome=EvaluateCube(gemBefore,gemAfter,true,true);
    Check(outcome.completed&&outcome.currencyConversion,"gem upgrades excluded");
    outcome=EvaluateCube(gemAfter,gemBefore,true,true);
    Check(outcome.completed&&outcome.currencyConversion,"gem downgrades excluded");
    const std::array runes{CubeItem{1,200,2,true},CubeItem{2,100,1,true}};
    const std::array runeOut{CubeItem{3,201,1,true}};
    Check(EvaluateCube(runes,runeOut,true,true).currencyConversion,"rune upgrade with a gem catalyst excluded");
    const std::array runeAndScroll{CubeItem{1,200,1,true},CubeItem{2,80,1,false}};
    Check(EvaluateCube(runeAndScroll,runeOut,true,true).currencyConversion,"rune downgrade with noncurrency catalyst excluded");
    const std::array crafting{CubeItem{1,100,1,true},CubeItem{2,200,1,true},CubeItem{3,600,1,false}};
    const std::array crafted{CubeItem{4,600,1,false}};
    outcome=EvaluateCube(crafting,crafted,true,false);
    Check(outcome.completed&&!outcome.currencyConversion,"crafting remains eligible when it consumes gems and runes");
    const std::array repairBefore{CubeItem{1,600,1,false},CubeItem{2,200,2,true}};
    const std::array repairAfter{CubeItem{1,600,1,false},CubeItem{2,200,1,true}};
    Check(EvaluateCube(repairBefore,repairAfter,true,false).completed,"in-place repair with stacked reagent consumption counts");
    Check(!EvaluateCube(repairBefore,repairBefore).completed,"failed/no-change transmute has no roll");
    Check(EvaluateCube(runeAndScroll,std::span<const CubeItem>{}).completed,"consumed portal ingredients count without an item output");
    const std::array unusedCurrency{CubeItem{1,100,1,true},CubeItem{2,600,1,false}};
    const std::array changedOther{CubeItem{1,100,1,true},CubeItem{3,700,1,false}};
    Check(!EvaluateCube(unusedCurrency,changedOther,true,false).currencyConversion,"unused currency does not turn a crafting recipe into an upgrade");
    Check(OpenedChest(0,1,true)&&OpenedChest(0,2,true),"first successful chest transition counts");
    Check(!OpenedChest(0,0,true)&&!OpenedChest(1,2,true)&&!OpenedChest(0,2,false),"locked failures, repeat clicks and changed identities excluded");
    Check(ActivatedShrine(0,1,1,true),"shrine requires a successful ready-to-active transition");
    Check(!ActivatedShrine(0,0,1,true)&&!ActivatedShrine(1,1,1,true)&&!ActivatedShrine(0,1,0,true)
        &&!ActivatedShrine(0,2,1,true)&&!ActivatedShrine(0,1,1,false),"failed, repeated, unknown and changed shrine transitions excluded");
    for(unsigned difficulty=0;difficulty<3;++difficulty) {
        auto kill=Eligible({Area{.act=0},difficulty,4,false,true});
        bool terror{};
        for(unsigned i=0;i<kill.count;++i) {
            const auto chance=kill.values[i];
            terror|=chance.statue==24&&chance.denominator==100000;
            Check(chance.statue!=21&&chance.statue!=22&&chance.statue!=23&&chance.statue!=25,"nonmonster sources never roll from a kill");
        }
        Check(terror,"Terror Zone rate is 1/100000 on every difficulty");
        const auto normal=Eligible({Area{.act=0},difficulty,4,false,false});
        for(unsigned i=0;i<normal.count;++i)Check(normal.values[i].statue!=24,"normal monsters cannot award Terror Zone statue");
    }
    Check(Definitions[IndexById(21)].drop.goldPrice==250000&&Definitions[IndexById(21)].drop.denominator==100000,"one gamble rule and fixed quarter-million price");
    Check(Definitions[IndexById(22)].drop.denominator==10000&&Definitions[IndexById(23)].drop.denominator==10000,"chest and Cube rates are 1/10000");
    Check(Definitions[IndexById(25)].drop.source==Source::Shrine&&Definitions[IndexById(25)].drop.denominator==1000
        &&!Definitions[IndexById(25)].drop.hellOnly,"shrine source is 0.1 percent on every difficulty");
    std::istringstream types("Code\tEquiv1\tEquiv2\ngem\t\t\ngem0\tgem\t\nnewgem\tgem0\t\nrune\t\t\ncustomr\trune\t\nmisc\t\t\n");
    std::istringstream misc("type2\tcode\ttype\n\tgcv\tgem0\n\txgem\tnewgem\n\tr01\trune\ncustomr\tr99\tmisc\n\tbox\tmisc\n");
    const auto codes=CurrencyCodes(misc,types);
    Check(codes.size()==4&&codes.contains(D2RL::Items::MakeItemCode("r99"))&&!codes.contains(D2RL::Items::MakeItemCode("box")),"currency detection follows named columns, type2 and custom inheritance");
    Reject([]{std::istringstream a("code\ttype\ttype2\naaa\ta\t\n"),b("Code\tEquiv1\tEquiv2\na\tb\t\nb\ta\t\n");CurrencyCodes(a,b);},"cyclic currency type hierarchy rejected");
    std::puts("PASS: chest transitions, successful Cube outcomes, gem/rune exclusions, all-difficulty Terror eligibility, source odds and custom currency catalogs.");
}
