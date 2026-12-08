#pragma once
#include "statue_definitions.h"
#include <span>

namespace CollectorSources {
constexpr bool CampaignBoss(std::string_view name) noexcept {
    return name=="andariel"||name=="duriel"||name=="mephisto"||name=="diablo"||name=="baalcrab";
}
constexpr bool ExcludedMonster(std::string_view name) noexcept {
    return name.starts_with("descent")||name.starts_with("uber")||name=="diabloclone";
}
// Vanilla object identities have native meaning. Unknown/custom objects are
// excluded unless explicitly registered here, and their active operation must
// still match. Quest dummies, corpses, scenery and doors are not breakables.
constexpr bool Breakable(unsigned cls,unsigned operation) noexcept {
    if(operation==4)return cls==418||cls==448;
    if(operation==14)return cls==46||cls==126||cls==142||cls==143||cls==225||cls==419||cls==450;
    if(operation==68)return cls==466;
    if(operation==5)return cls==7;
    if(operation==7)return cls==11;
    if(operation==3) {
        switch(cls) {
        case 4:case 9:case 52:case 94:case 95:case 208:case 209:case 360:case 362:
        case 443:case 444:case 445:case 467:case 468:case 469:case 470:case 471:return true;
        default:return false;
        }
    }
    return false;
}
constexpr bool Chest(unsigned cls,unsigned operation) noexcept {
    if(operation==14)return cls==372; // Bone chest; other operation-14 containers are not chests.
    if(operation==30)return cls==454; // Exploding chest, excluding the exploding-cow trap.
    if(operation==39)return cls==354;
    if(operation==40)return cls==355;
    if(operation==41)return cls==356;
    if(operation==57)return cls==405;
    if(operation==58)return cls==407;
    if(operation==59)return cls==406;
    if(operation!=4)return false;
    switch(cls) {
    case 5:case 6:case 87:case 88:case 139:case 140:case 141:case 144:
    case 146:case 147:case 148:case 176:case 177:case 181:case 183:case 198:
    case 240:case 241:case 242:case 243:case 329:case 330:case 331:case 332:
    case 333:case 334:case 335:case 336:case 387:case 389:case 390:case 391:
    case 397:case 413:case 420:case 424:case 425:case 430:case 431:case 432:
    case 433:case 455:case 501:case 502:case 504:case 505:return true;
    default:return false;
    }
}
constexpr bool CompletedRuneword(unsigned before,unsigned after,int result,bool sameIdentity) noexcept {
    return sameIdentity&&result==1&&!(before&0x04000000u)&&(after&0x04000000u);
}
// Copied identities only. Neither snapshots nor queued rewards retain items.
struct CubeItem { unsigned id{},classId{},quantity{};bool currency{}; };
struct CubeOutcome { bool completed{},currencyConversion{}; };
constexpr CubeOutcome EvaluateCube(std::span<const CubeItem> before,std::span<const CubeItem> after,
    bool outputKnown=false,bool outputCurrency=false) noexcept {
    bool consumed{},currencyInput{},currencyOutput=outputKnown&&outputCurrency;
    bool otherOutput=outputKnown&&!outputCurrency;
    for(const auto& item:before) {
        bool retained{};
        for(const auto& next:after)
            if(next.id==item.id&&next.classId==item.classId&&next.quantity>=item.quantity) {retained=true;break;}
        consumed|=!retained;
        if(!retained)currencyInput|=item.currency;
    }
    for(const auto& item:after) {
        bool unchanged{};
        for(const auto& previous:before)
            if(previous.id==item.id&&previous.classId==item.classId&&previous.quantity>=item.quantity) {unchanged=true;break;}
        if(!unchanged) {currencyOutput|=item.currency;otherOutput|=!item.currency;}
    }
    return {!before.empty()&&(consumed||outputKnown),currencyInput&&currencyOutput&&!otherOutput};
}
constexpr bool OpenedChest(unsigned before,unsigned after,bool sameIdentity) noexcept {
    return sameIdentity&&before==0&&(after==1||after==2);
}
constexpr bool ActivatedShrine(unsigned before,unsigned after,int result,bool sameIdentity) noexcept {
    return sameIdentity&&before==0&&after==1&&result==1;
}
constexpr bool ChestOperation(unsigned operation) noexcept {
    switch(operation) {
    case 4: case 14: case 30: case 39: case 40: case 41: case 57: case 58: case 59:return true;
    default:return false;
    }
}
}
