#include "Data/GameplayTags.h"

namespace GameplayTags::Combat
{
    // Keep for a flat damage amount
    // UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_Damage, "Combat.Data.Damage", "Set By Caller Data Tag For Combat");

    namespace DamageTypes
    {
        UE_DEFINE_GAMEPLAY_TAG_COMMENT(DamageTypeParent, "Combat.DamageType", "Primary Parent For Damage Types");
        UE_DEFINE_GAMEPLAY_TAG_COMMENT(Physical, "Combat.DamageType.Physical", "Physical damage, reduces all child DamageTypes by DamageNegation on heroes");
        UE_DEFINE_GAMEPLAY_TAG_COMMENT(Bleed, "Combat.DamageType.Physical.Bleed", "Bleed damage");
        UE_DEFINE_GAMEPLAY_TAG_COMMENT(Poison, "Combat.DamageType.Physical.Poison", "Poison damage");
        
        UE_DEFINE_GAMEPLAY_TAG_COMMENT(Hybrid, "Combat.DamageType.Hybrid", "Physical damage and Elemental Damage, reduces all child DamageTypes by DamageNegation on heroes");
        UE_DEFINE_GAMEPLAY_TAG_COMMENT(Nature, "Combat.DamageType.Hybrid.Nature", "Nature damage");
        
        UE_DEFINE_GAMEPLAY_TAG_COMMENT(Elemental, "Combat.DamageType.Elemental", "Primary Parent for Elemental damage, reduces all child DamageTypes by DamageNegation on heroes");
        UE_DEFINE_GAMEPLAY_TAG_COMMENT(Lightning, "Combat.DamageType.Elemental.Lightning", "Lightning damage");
        UE_DEFINE_GAMEPLAY_TAG_COMMENT(Fire, "Combat.DamageType.Elemental.Fire", "Fire damage");
        UE_DEFINE_GAMEPLAY_TAG_COMMENT(Frost, "Combat.DamageType.Elemental.Frost", "Frost damage");
        UE_DEFINE_GAMEPLAY_TAG_COMMENT(Celestial, "Combat.DamageType.Elemental.Celestial", "Celestial damage");
    }
}
