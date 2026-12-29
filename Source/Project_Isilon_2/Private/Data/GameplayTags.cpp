#include "Data/GameplayTags.h"

namespace GameplayTags::Combat
{
    // Keep for a flat damage amount
    // UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_Damage, "Combat.Data.Damage", "Set By Caller Data Tag For Combat");

    namespace DamageTypes
    {
        UE_DEFINE_GAMEPLAY_TAG_COMMENT(DamageTypeParent, "Combat.DamageType", "Primary Parent For Damage Types");
        UE_DEFINE_GAMEPLAY_TAG_COMMENT(Physical, "Combat.DamageType.Physical", "Physical damage, reduced by damage negation on heroes");
        UE_DEFINE_GAMEPLAY_TAG_COMMENT(Elemental, "Combat.DamageType.Elemental", "Elemental damage, reduced by damage negation on heroes");
        UE_DEFINE_GAMEPLAY_TAG_COMMENT(Lightning, "Combat.DamageType.Elemental.Lightning", "Lightning damage");
        UE_DEFINE_GAMEPLAY_TAG_COMMENT(Fire, "Combat.DamageType.Elemental.Fire", "Fire damage");
        UE_DEFINE_GAMEPLAY_TAG_COMMENT(Frost, "Combat.DamageType.Elemental.Frost", "Frost damage");
        UE_DEFINE_GAMEPLAY_TAG_COMMENT(Celestial, "Combat.DamageType.Elemental.Celestial", "Celestial damage");
        UE_DEFINE_GAMEPLAY_TAG_COMMENT(Poison, "Combat.DamageType.Elemental.Poison", "Poison damage");
    }
}
