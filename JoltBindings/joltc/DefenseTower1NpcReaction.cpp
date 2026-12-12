#include "DefenseTower1NpcReaction.h"

int DefenseTower1NpcReaction::deriveNpcVisionReactionAgainstOppoChUd(int rdfId, const BaseBattleCollisionFilter* baseBattleFilter, const CH_COLLIDER_T* selfNpcCollider, const BodyID& selfNpcBodyID, const uint64_t selfNpcUd, const CharacterDownsync& currChd, const MassProperties& massProps, const Vec3& currChdFacing, const CharacterConfig* cc, CharacterDownsync* nextChd, const bool cvSupported, const bool cvInAir, const bool cvOnWall, const bool currNotDashing, const bool currEffInAir, const bool currIsFlying, const bool oldNextNotDashing, const bool oldNextEffInAir, const bool inJumpStartupOrJustEnded, CharacterBase::EGroundState cvGroundState, const bool canJumpWithinInertia, const Vec3& visionDirection, const uint64_t toHandleOppoChUd, const Vec3& selfNpcPositionDiffForOppoChUd, bool& outOpponentBehindMe, bool& outOpponentAboveMe, bool& outOpponentIsAttacking, bool& outOpponentIsFacingMe) {
    /*
    "BlackShooter2NpcReaction" indexes its "PatternB" trigger with "Map::at", which throws for a species whose
    trigger table lacks that key. The tower's binding is added by "PbCharactersOverride", so a config loaded from
    "ConfigConsts.pb" alone -- the CppTests -- reaches this reaction with an empty table. Stand the pass down
    instead of aborting the whole step.
    */
    const int encodedPattern = BaseBattleCollisionFilter::EncodePatternForInitSkill(globalPrimitiveConsts->pattern_b(), currEffInAir, false, false, false, false, false, false, false);
    if (0 == cc->init_skill_transit().count(encodedPattern)) {
        return TARGET_CH_REACTION_UNCHANGED;
    }

    int newVisionReaction = BlackShooter2NpcReaction::deriveNpcVisionReactionAgainstOppoChUd(rdfId, baseBattleFilter, selfNpcCollider, selfNpcBodyID, selfNpcUd, currChd, massProps, currChdFacing, cc, nextChd, cvSupported, cvInAir, cvOnWall, currNotDashing, currEffInAir, currIsFlying, oldNextNotDashing, oldNextEffInAir, inJumpStartupOrJustEnded, cvGroundState, canJumpWithinInertia, visionDirection, toHandleOppoChUd, selfNpcPositionDiffForOppoChUd, outOpponentBehindMe, outOpponentAboveMe, outOpponentIsAttacking, outOpponentIsFacingMe);

    /*
    The parent answers "FOLLOW" for any opponent beyond melee reach, which the carrier turns into a walk toward
    the target. A tower must hold its ground, so that case becomes an attack -- except against an opponent
    behind it, where "FOLLOW" is what makes the parent turn around first.
    */
    if (TARGET_CH_REACTION_FOLLOW == newVisionReaction && !outOpponentBehindMe) {
        newVisionReaction = TARGET_CH_REACTION_USE_MELEE;
    }
    return newVisionReaction;
}
