#ifndef CHARACTER_COLLIDE_SHAPE_COLLECTOR_H_
#define CHARACTER_COLLIDE_SHAPE_COLLECTOR_H_ 1

#include "BaseBattleCollisionFilter.h"
#include <Jolt/Physics/Body/BodyFilter.h>
#include <Jolt/Physics/Body/BodyInterface.h>
#include <Jolt/Physics/Collision/CollideShape.h>

#ifndef NDEBUG
#include "DebugLog.h"
#endif

using namespace jtshared;
using namespace JPH;

class AimingRayBodyFilter : public BodyFilter {
public:
    const CharacterDownsync* mSelfChd;
    const CharacterDownsync* mSelfNextChd;
    BodyID   mSelfBodyID;
    uint64_t mSelfUd;
    uint64_t mSelfUdt;
    const BaseBattleCollisionFilter* mBaseBattleFilter;

    AimingRayBodyFilter(const CharacterDownsync* inSelfChd, const CharacterDownsync* inSelfNextChd, const BodyID& inSelfBodyID, const uint64_t inSelfUd, const uint64_t inSelfUdt, const BaseBattleCollisionFilter* baseBattleFilter) : mSelfChd(inSelfChd), mSelfNextChd(inSelfNextChd), mSelfBodyID(inSelfBodyID), mSelfUd(inSelfUd), mSelfUdt(inSelfUdt), mBaseBattleFilter(baseBattleFilter) {

    }

    virtual bool			ShouldCollide([[maybe_unused]] const BodyID &inBodyID) const {
        return inBodyID != mSelfBodyID;
    }

    virtual bool			ShouldCollideLocked([[maybe_unused]] const Body &inBody) const {
        if (nullptr == mBaseBattleFilter) {
            return true;
        }
        const uint64_t udRhs = inBody.GetUserData();
        const uint64_t udtRhs = mBaseBattleFilter->getUDT(udRhs);
        auto res = mBaseBattleFilter->validateLhsCharacterAimingRayContact(mSelfUdt, mSelfChd, mSelfNextChd, udRhs, udtRhs, inBody);
        if (ValidateResult::AcceptContact != res && ValidateResult::AcceptAllContactsForThisBodyPair != res) {
            return false;
        }
        return true;
    }
};

class VisionBodyFilter : public BodyFilter {
public:
    int mCurrRdfId;
    const AABox* mSelfAABB;
    const CharacterDownsync* mSelfChd;
    const CharacterDownsync* mSelfNextChd;
    BodyID   mSelfBodyID;

    uint64_t mSelfUd;
    uint64_t mSelfUdt;
    const BaseBattleCollisionFilter* mBaseBattleFilter;

    VisionBodyFilter(const int currRdfId, const AABox* inSelfAABB, const CharacterDownsync* inSelfChd, const CharacterDownsync* inSelfNextChd, const BodyID& inSelfBodyID, const uint64_t inSelfUd, const uint64_t inSelfUdt, const BaseBattleCollisionFilter* baseBattleFilter) : mCurrRdfId(currRdfId), mSelfAABB(inSelfAABB), mSelfChd(inSelfChd), mSelfNextChd(inSelfNextChd), mSelfBodyID(inSelfBodyID), mSelfUd(inSelfUd), mSelfUdt(inSelfUdt), mBaseBattleFilter(baseBattleFilter) {

    }

    virtual bool			ShouldCollide([[maybe_unused]] const BodyID &inBodyID) const {
        return inBodyID != mSelfBodyID;
    }

    virtual bool			ShouldCollideLocked([[maybe_unused]] const Body &inBody) const {
        if (nullptr == mBaseBattleFilter) {
            return true;
        }
        const uint64_t udRhs = inBody.GetUserData();
        const uint64_t udtRhs = mBaseBattleFilter->getUDT(udRhs);
        
        if (udtRhs == UDT_TRAP) {
            /*
            [REMINDER] The set of "Trap types" collidable by "UDT_PLAYER/UDT_NPC" might be different from the set of "Trap types" collidable by an NPC vision cone.
            */
            return mBaseBattleFilter->shouldCharacterSeeTrap(mSelfUd, mSelfUdt, mSelfChd, udRhs, inBody);
        }

        auto res = mBaseBattleFilter->validateLhsCharacterContact(mSelfUd, mSelfUdt, mSelfAABB, mSelfChd, mSelfNextChd, udRhs, udtRhs, inBody);
        if (ValidateResult::AcceptContact != res && ValidateResult::AcceptAllContactsForThisBodyPair != res) {
            return false;
        }
        return true;
    }
};

/*
[REMINDER] "VisionRayCastBodyFilter" answers a DIFFERENT question than "VisionBodyFilter" does:

- "VisionBodyFilter" decides which bodies the NPC's vision SHAPE may register at all -- characters of both teams,
  visible traps and terrain must stay accepted, otherwise "extractKeyEntitiesInVision" could no longer track
  "toHandleAllyUd"/"toHandleOppoChUd".
- "VisionRayCastBodyFilter" decides which bodies may HIDE a registered candidate from the per-candidate line-of-sight
  raycast. The rule is TEAM-scoped: a TEAMMATE never hides anything, because a same-team contact is already inert by
  design ("BaseBattle::OnContactCommon" turns it into a sensor) -- it is physically transparent, so it must not be
  optically opaque either. A character of ANOTHER TEAM keeps hiding, otherwise e.g. an opponent body could no longer
  protect an opponent standing behind it.

  Before this filter, "VisionBodyFilter::ShouldCollideLocked" accepted teammates here too, so a big same-team body
  standing next to a small NPC discarded every opponent hit as "blocked by others": the NPC lost its target, fell back
  to "NpcGoal::NIdle" and stood still forever. The Golem made it obvious because its "CPK_TERRAIN_ONLY" legs (which are
  non-colliding for characters) are wide enough to enclose the eye point of a BlackSaber1, but any same-team body could
  trigger it.

  [WARNING] With a null "mBaseBattleFilter" the team of the peer cannot be resolved (the mvBlocker-candidate call site in
  "extractNpcVisionReaction" passes null on purpose, so that call site keeps its historical "anything occludes" rule);
  in that case every character still hides.
*/
class VisionRayCastBodyFilter : public VisionBodyFilter {
public:
    using VisionBodyFilter::VisionBodyFilter;

    /*
    [REMINDER] The team rule itself, as a pure predicate: "true" means "these two are teammates, so the rhs must not
    hide anything from the lhs". Kept static so "TestCase59" can assert it from live downsyncs -- the transient
    ud->chd maps that "isSameTeamCharacter(udt, ud)" reads are already torn down once a step returns.
    */
    inline static bool	isSameTeamChdPair(const CharacterDownsync* lhsChd, const CharacterDownsync* rhsChd) {
        if (nullptr == lhsChd || nullptr == rhsChd) return false;
        return rhsChd->bullet_team_id() == lhsChd->bullet_team_id();
    }

    inline bool			isSameTeamCharacter(const uint64_t udtRhs, const uint64_t udRhs) const {
        if (nullptr == mBaseBattleFilter) return false;
        if (UDT_PLAYER != udtRhs && UDT_NPC != udtRhs) return false;
        return isSameTeamChdPair(mSelfChd, mBaseBattleFilter->immutableCurrChdPtrFromUd(udtRhs, udRhs));
    }

    virtual bool			ShouldCollideLocked([[maybe_unused]] const Body &inBody) const override {
        const uint64_t udRhs = inBody.GetUserData();
        const uint64_t udtRhs = BaseBattleCollisionFilter::getUDT(udRhs);
        if (isSameTeamCharacter(udtRhs, udRhs)) {
            return false; // A teammate is not a barrier.
        }

        return VisionBodyFilter::ShouldCollideLocked(inBody);
    }
};

/*
The three "BlackShooter2Vision..." filters deepen their base filter in exactly one way: when
"mIgnoreSlipJumpablePlatforms" is set, a slip-jumpable platform is transparent to vision. BlackShooter2 and Acrobat1
set the flag true; the other species that reuse these helpers (DefenseTower1) pass false, so their vision is unchanged.
Everything else is still decided by the base filter.

"BlackShooter2VisionBodyFilter" is used for the vision shape query, "BlackShooter2VisionRayCastBodyFilter" for the
per-candidate line-of-sight raycast, and "BlackShooter2VisionBlockerRayCastBodyFilter" for the movement-blocker
raycast, whose base rule (with a null "BaseBattleCollisionFilter") lets every body except self occlude.
*/
class BlackShooter2VisionBodyFilter : public VisionBodyFilter {
public:
    bool mIgnoreSlipJumpablePlatforms;

    BlackShooter2VisionBodyFilter(const int currRdfId, const AABox* inSelfAABB, const CharacterDownsync* inSelfChd, const CharacterDownsync* inSelfNextChd, const BodyID& inSelfBodyID, const uint64_t inSelfUd, const uint64_t inSelfUdt, const BaseBattleCollisionFilter* baseBattleFilter, const bool inIgnoreSlipJumpablePlatforms)
        : VisionBodyFilter(currRdfId, inSelfAABB, inSelfChd, inSelfNextChd, inSelfBodyID, inSelfUd, inSelfUdt, baseBattleFilter), mIgnoreSlipJumpablePlatforms(inIgnoreSlipJumpablePlatforms) {
    }

    virtual bool			ShouldCollideLocked([[maybe_unused]] const Body &inBody) const override {
        if (mIgnoreSlipJumpablePlatforms && nullptr != mBaseBattleFilter && mBaseBattleFilter->isSlipJumpablePlatform(inBody.GetUserData())) {
            return false;
        }
        return VisionBodyFilter::ShouldCollideLocked(inBody);
    }
};

class BlackShooter2VisionRayCastBodyFilter : public VisionRayCastBodyFilter {
public:
    bool mIgnoreSlipJumpablePlatforms;

    BlackShooter2VisionRayCastBodyFilter(const int currRdfId, const AABox* inSelfAABB, const CharacterDownsync* inSelfChd, const CharacterDownsync* inSelfNextChd, const BodyID& inSelfBodyID, const uint64_t inSelfUd, const uint64_t inSelfUdt, const BaseBattleCollisionFilter* baseBattleFilter, const bool inIgnoreSlipJumpablePlatforms)
        : VisionRayCastBodyFilter(currRdfId, inSelfAABB, inSelfChd, inSelfNextChd, inSelfBodyID, inSelfUd, inSelfUdt, baseBattleFilter), mIgnoreSlipJumpablePlatforms(inIgnoreSlipJumpablePlatforms) {
    }

    virtual bool			ShouldCollideLocked([[maybe_unused]] const Body &inBody) const override {
        if (mIgnoreSlipJumpablePlatforms && nullptr != mBaseBattleFilter && mBaseBattleFilter->isSlipJumpablePlatform(inBody.GetUserData())) {
            return false;
        }
        return VisionRayCastBodyFilter::ShouldCollideLocked(inBody);
    }
};

class BlackShooter2VisionBlockerRayCastBodyFilter : public BodyFilter {
public:
    BodyID mSelfBodyID;
    const BaseBattleCollisionFilter* mBaseBattleFilter;
    bool mIgnoreSlipJumpablePlatforms;

    BlackShooter2VisionBlockerRayCastBodyFilter(const BodyID& inSelfBodyID, const BaseBattleCollisionFilter* baseBattleFilter, const bool inIgnoreSlipJumpablePlatforms)
        : mSelfBodyID(inSelfBodyID), mBaseBattleFilter(baseBattleFilter), mIgnoreSlipJumpablePlatforms(inIgnoreSlipJumpablePlatforms) {
    }

    virtual bool			ShouldCollide([[maybe_unused]] const BodyID &inBodyID) const override {
        return inBodyID != mSelfBodyID;
    }

    virtual bool			ShouldCollideLocked([[maybe_unused]] const Body &inBody) const override {
        if (mIgnoreSlipJumpablePlatforms && nullptr != mBaseBattleFilter && mBaseBattleFilter->isSlipJumpablePlatform(inBody.GetUserData())) {
            return false;
        }
        return true;
    }
};

/*
Ground support probe for a targeted tornado wind-up. Unlike "VisionBodyFilter", characters never count
as floor: a player or NPC under the cast point must not intercept the downward ray. Solid static collision
geometry (including stairs and slip-jumpable platforms) and non-sensor traps are ground candidates; triggers,
pickables, bullets and sensors are not.
*/
class GroundSupportRayCastBodyFilter : public BodyFilter {
public:
    virtual bool ShouldCollide([[maybe_unused]] const BodyID& inBodyID) const override {
        return true;
    }

    virtual bool ShouldCollideLocked([[maybe_unused]] const Body& inBody) const override {
        const uint64_t udRhs = inBody.GetUserData();
        const uint64_t udtRhs = BaseBattleCollisionFilter::getUDT(udRhs);
        return UDT_OBSTACLE == udtRhs || (UDT_TRAP == udtRhs && !inBody.IsSensor());
    }
};

/*
[REMINDER] "BulletVisionBodyFilter" serves the same purpose for a "hopper_missile" bullet's line-of-sight "CastRay" as "VisionBodyFilter" does for an NPC's, but a bullet has neither a "CharacterDownsync" nor a tracked ground body, thus there's nothing to validate contact-wise here -- it only has to decide WHICH bodies may occlude the bullet's vision: characters, dynamic traps and terrain obstacles, but NOT sensors (triggers & pickables), other bullets or hurtbox/shieldbox overrides.
*/
class BulletVisionBodyFilter : public BodyFilter {
public:
    BodyID   mSelfBodyID;

    explicit BulletVisionBodyFilter(const BodyID& inSelfBodyID) : mSelfBodyID(inSelfBodyID) {

    }

    virtual bool			ShouldCollide([[maybe_unused]] const BodyID &inBodyID) const {
        return inBodyID != mSelfBodyID;
    }

    virtual bool			ShouldCollideLocked([[maybe_unused]] const Body &inBody) const {
        const uint64_t udRhs = inBody.GetUserData();
        const uint64_t udtRhs = BaseBattleCollisionFilter::getUDT(udRhs);
        switch (udtRhs) {
        case UDT_PLAYER:
        case UDT_NPC:
        case UDT_TRAP:
        case UDT_OBSTACLE:
            return true;
        default:
            return false;
        }
    }
};

class ChdPostPhysicsNarrowPhaseBodyFilter : public BodyFilter {
public:
    const AABox* mSelfAABB;
    const CharacterDownsync* mSelfChd;
    const CharacterDownsync* mSelfNextChd;
    BodyID   mSelfBodyID;
    
    uint64_t mSelfUd;
    uint64_t mSelfUdt;
    const BaseBattleCollisionFilter* mBaseBattleFilter;

    ChdPostPhysicsNarrowPhaseBodyFilter(const AABox* inSelfAABB, const CharacterDownsync* inSelfChd, const CharacterDownsync* inSelfNextChd, const BodyID& inSelfBodyID, const uint64_t inSelfUd, const uint64_t inSelfUdt, const BaseBattleCollisionFilter* baseBattleFilter) : mSelfAABB(inSelfAABB), mSelfChd(inSelfChd), mSelfNextChd(inSelfNextChd), mSelfBodyID(inSelfBodyID), mSelfUd(inSelfUd), mSelfUdt(inSelfUdt), mBaseBattleFilter(baseBattleFilter) {

    }

    virtual bool			ShouldCollide([[maybe_unused]] const BodyID& inBodyID) const {
        return inBodyID != mSelfBodyID;
    }

    virtual bool			ShouldCollideLocked([[maybe_unused]] const Body& inBody) const {
        if (nullptr == mBaseBattleFilter) {
            return true;
        }
        const uint64_t udRhs = inBody.GetUserData();
        const uint64_t udtRhs = mBaseBattleFilter->getUDT(udRhs);

        auto res = mBaseBattleFilter->validateLhsCharacterContact(mSelfUd, mSelfUdt, mSelfAABB, mSelfChd, mSelfNextChd, udRhs, udtRhs, inBody);
        if (ValidateResult::AcceptContact != res && ValidateResult::AcceptAllContactsForThisBodyPair != res) {
            return false;
        }
        return true;
    }
};

using ContactPoints = StaticArray<Vec3, 64>;
class CollisionUdHolder_ThreadSafe {
private:
    std::vector<uint64_t> uds;
    std::vector<SubShapeID> selfSubShapeIDs; // the hitting body's OWN sub-shape (multipart characters)
    std::vector<ContactPoints> contactPointsPerUd;
    std::vector<Vec3> worldSpaceNorms;
    std::vector<BodyID> bodyIDs;
    std::vector<SubShapeID> subShapeIDs;
    std::vector<float> penetrationDepths;
    atomic<int> cnt;
    int size;



public:
    CollisionUdHolder_ThreadSafe(const int inSize) {
        size = inSize;
        uds.reserve(inSize);
        contactPointsPerUd.reserve(inSize);
        for (int i = 0; i < inSize; ++i) {
            uds.push_back(0);
            selfSubShapeIDs.push_back(SubShapeID());
            contactPointsPerUd.push_back(ContactPoints());
            worldSpaceNorms.push_back(Vec3::sZero());
            bodyIDs.push_back(BodyID());
            subShapeIDs.push_back(SubShapeID());
            penetrationDepths.push_back(0.0f);
        }
        cnt = 0;
    }

    // [WARNING] All fields, including "contactPointsPerUd", will be destructed implicitly when "delete holder" is called in "~CollisionUdHolderStockCache_ThreadSafe". See https://github.com/jrouwe/JoltPhysics/blob/v5.3.0/Jolt/Core/StaticArray.h#L44 for more information.

    bool Add_ThreadSafe(const uint64_t inUd, const ContactPoints& inContactPoints, const Vec3& inWorldSpaceNorm, const BodyID& inBodyID, const SubShapeID& inSubShapeID, const SubShapeID& inSelfSubShapeID, const float inPenetrationDepth) {
        int idx = cnt.fetch_add(1);
        if (idx >= size) {
            --cnt;
            return false;
        }
        uds[idx] = inUd;
        selfSubShapeIDs[idx] = inSelfSubShapeID;
        contactPointsPerUd[idx] = inContactPoints; // It does work this way, see https://github.com/jrouwe/JoltPhysics/blob/v5.3.0/Jolt/Core/StaticArray.h#L225.
        worldSpaceNorms[idx] = inWorldSpaceNorm;
        bodyIDs[idx] = inBodyID;
        subShapeIDs[idx] = inSubShapeID;
        penetrationDepths[idx] = inPenetrationDepth;
        return true;
    }


    int GetCnt_Realtime() const {
        return cnt;
    }

    bool GetUd_NotThreadSafe(const int idx, uint64_t& outUd, ContactPoints& outContactPoints, Vec3& outWorldSpaceNorm, BodyID& outBodyID, SubShapeID& outSubShapeID, SubShapeID& outSelfSubShapeID) {
        if (0 > idx || idx >= size) return false;
        uint64_t cand = uds[idx];
        outUd = cand;
        outContactPoints = contactPointsPerUd[idx];
        outWorldSpaceNorm = worldSpaceNorms[idx];
        outBodyID = bodyIDs[idx];
        outSubShapeID = subShapeIDs[idx];
        outSelfSubShapeID = selfSubShapeIDs[idx];
        return true;
    }

    float GetPenetrationDepth_NotThreadSafe(const int idx) const {
        if (0 > idx || idx >= size) return 0.0f;
        return penetrationDepths[idx];
    }

    void Clear_ThreadSafe() {
        cnt = 0;
    }
};

class CollisionUdHolderStockCache_ThreadSafe {
private:
    std::vector<CollisionUdHolder_ThreadSafe*> holders;
    atomic<int> cnt;
    int size;

public:
    CollisionUdHolderStockCache_ThreadSafe(const int inSize, const int holderSize) {
        size = inSize;
        holders.reserve(inSize);
        for (int i = 0; i < inSize; ++i) {
            holders.push_back(new CollisionUdHolder_ThreadSafe(holderSize));
        }
        cnt = 0;
    }

    CollisionUdHolder_ThreadSafe* Take_ThreadSafe() {
        int idx = cnt.fetch_add(1);
        if (idx >= size) {
            --cnt;
            return nullptr;
        }
        CollisionUdHolder_ThreadSafe* holder = holders[idx];
        holder->Clear_ThreadSafe();
        return holder;
    }

    void Clear_ThreadSafe() {
        cnt = 0;
    }

    ~CollisionUdHolderStockCache_ThreadSafe() {
        cnt = 0;
        while (!holders.empty()) {
            CollisionUdHolder_ThreadSafe* holder = holders.back();
            holders.pop_back();
            if (nullptr == holder) {
                continue;
            }
            holder->Clear_ThreadSafe();
            delete holder;
        }
    }
};

class CharacterContactPushbackCollector : public JPH::CollideShapeCollector {
private:
    const JPH::BodyInterface*     mBi;
    const uint64_t                mUd;
    const uint64_t                mUdt;
    const BodyID                  mBodyID;
    const CharacterDownsync* mCurrChd;
    const CharacterConfig* mCc;
    const CharacterDownsync* mNextChd;
    const Vec3 mEffChdFacing;

    Vec3				          mUp;
    Vec3                          mBaseOffset;
    BaseBattleCollisionFilter*    mBaseBattleFilter;
    const InputInducedMotion*     mChdInputInducedMotion;
    float				          mGroundBestDot = 0;
    float				          mWallBestDot = FLT_MAX;

    float                         mGroundVelAlignmentScore = -globalPrimitiveConsts->default_aiming_ray_length();
    float                         mGroundRelativePositionScore = -globalPrimitiveConsts->default_aiming_ray_length();

    Vec3 mInputInducedMotionVelCOMNorm;

public:
    explicit CharacterContactPushbackCollector(const int currRdfId, RenderFrame* nextRdf, const JPH::BodyInterface* bi, const uint64_t ud, const uint64_t udt, const BodyID bodyID, const CharacterDownsync* currChd, const CharacterConfig* cc, CharacterDownsync* nextChd, JPH::Vec3Arg inUp, JPH::Vec3Arg baseOffset, BaseBattleCollisionFilter* filter, const InputInducedMotion* chdInputInducedMotion, const bool currIsFlying, JPH::Vec3Arg effChdFacing) : mCurrRdfId(currRdfId), mNextRdf(nextRdf), mBi(bi), mUd(ud), mUdt(udt), mBodyID(bodyID), mCurrChd(currChd), mCc(cc), mNextChd(nextChd), mBaseOffset(baseOffset), mUp(inUp), mBaseBattleFilter(filter), mChdInputInducedMotion(chdInputInducedMotion), mCurrIsFlying(currIsFlying), mEffChdFacing(effChdFacing) {
        mInputInducedMotionVelCOMNorm = mChdInputInducedMotion->velCOM.IsNearZero() ? mEffChdFacing : mChdInputInducedMotion->velCOM.Normalized();
    }

    int                     mCurrRdfId;
    RenderFrame*            mNextRdf;

    JPH::BodyID				mWallBodyID;
    JPH::Vec3				mWallNormal = JPH::Vec3::sZero();
    uint64_t                mWallUd = 0;

    JPH::BodyID				mGroundBodyID;
    JPH::SubShapeID         mGroundBodySubShapeID;
    JPH::Vec3               mGroundPosition = JPH::Vec3::sZero();
    JPH::Vec3               mGroundRelativePosition = JPH::Vec3::sZero();
    JPH::Vec3				mGroundNormal = JPH::Vec3::sZero();
    uint64_t                mGroundUd = 0;
    uint64_t                mGroundUdt = 0;
    uint64_t                mCrouchForcerUd = 0;
    uint64_t                mCrouchForcerUdt = 0;
    bool                    mCurrIsFlying = false;
    
    virtual void		AddHit(const JPH::CollideShapeResult& inResult) override {
        const uint64_t udRhs = mBi->GetUserData(inResult.mBodyID2);
        const uint64_t udtRhs = mBaseBattleFilter->getUDT(udRhs);
        AddHit(udRhs, udtRhs, inResult.mBodyID2, inResult.mSubShapeID2, mBaseOffset + inResult.mContactPointOn1, inResult.mPenetrationAxis.Normalized(), false, false);
    }

    void		AddHit(const uint64_t udRhs, const uint64_t udtRhs, const BodyID rhsBodyID, const SubShapeID rhsSubShapeID, const Vec3& worldContactPosition, const Vec3& worldSpaceNormalIntoBarrier, const bool shouldSkipGroundServing, const bool shouldSkipWallServing) {
        if (UDT_TRIGGER == udtRhs || UDT_PICKABLE == udtRhs) {
            return;
        }
        const bool currChdNotFlyingAndRisingInProactiveJumping = !mCurrIsFlying && (mCurrChd->ground_vel_y() < mCurrChd->vel_y()) && proactiveJumpingSet.count(mCurrChd->ch_state());
        auto normal = -worldSpaceNormalIntoBarrier;
        float dot = normal.Dot(mUp);
        if (!shouldSkipGroundServing && dot >= cDefaultWallDotThreshold && !currChdNotFlyingAndRisingInProactiveJumping) {
            float incomingTerrainPriority = mBaseBattleFilter->calcTerrainPriority(udRhs, udtRhs, mCurrChd, mChdInputInducedMotion);
            float existingGroundTerrainPriority = mBaseBattleFilter->calcTerrainPriority(mGroundUd, mGroundUdt, mCurrChd, mChdInputInducedMotion);
            const Vec3 incomingRelativePosition = (worldContactPosition - mBaseOffset);
            const float incomingRelativePositionScore = -(incomingRelativePosition.LengthSq()*0.001f);
            const float incomingVelAlignmentScore = incomingRelativePosition.IsNearZero() ? 0 : mInputInducedMotionVelCOMNorm.Dot(incomingRelativePosition.Normalized());

            // Strict ">" keeps the first-arriving manifold when scores tie (accepted rollback trade-off).
            float incomingScore = incomingTerrainPriority + dot + incomingRelativePositionScore /* + incomingVelAlignmentScore */;
            float existingScore = existingGroundTerrainPriority + mGroundBestDot + mGroundRelativePositionScore /* + mGroundVelAlignmentScore */;

#ifndef NDEBUG
            /*
            if (0 != mGroundUd && incomingTerrainPriority != existingGroundTerrainPriority) {
                std::ostringstream oss;
                oss << "@currRdfId=" << mCurrRdfId << ", incoming (udRhs=" << udRhs << ", incomingTerrainPriority=" << incomingTerrainPriority << ", incomingGroundNorm=[" << normal.GetX() << "," << normal.GetY() << "], incomingDot=" << dot << ", incomingRelativePosition=[" << incomingRelativePosition.GetX() << "," << incomingRelativePosition.GetY() << "], incomingRelativePositionScore=" << incomingRelativePositionScore << ", incomingVelAlignmentScore=" << incomingVelAlignmentScore << ") v.s. existing (mGroundUd=" << mGroundUd << ", existingGroundTerrainPriority=" << existingGroundTerrainPriority << ", mGroundNormal=[" << mGroundNormal.GetX() << "," << mGroundNormal.GetY() << "], mGroundBestDot=" << mGroundBestDot << ", mGroundRelativePosition=[" << mGroundRelativePosition.GetX() << "," << mGroundRelativePosition.GetY() << "], mGroundRelativePositionScore=" << mGroundRelativePositionScore << ", mGroundVelAlignmentScore=" << mGroundVelAlignmentScore << ")";
                Debug::Log(oss.str(), DColor::Yellow);
            }
            */
#endif

            if (incomingScore > existingScore) {
/*
#ifndef NDEBUG
                if (0 != mGroundUd) {
                    std::ostringstream oss;
                    oss << "@currRdfId=" << mCurrRdfId << ", accepting incoming (udRhs=" << udRhs << ", incomingTerrainPriority=" << incomingTerrainPriority << ", incomingGroundNorm=[" << normal.GetX() << "," << normal.GetY() << "], incomingDot=" << dot << ", incomingScore=" << incomingScore << ") v.s. existing(mGroundUd=" << mGroundUd << ", existingGroundTerrainPriority=" << existingGroundTerrainPriority << ", mGroundNormal=[" << mGroundNormal.GetX() << "," << mGroundNormal.GetY() << "], mGroundBestDot=" << mGroundBestDot << ", existingScore=" << existingScore << ")";
                    Debug::Log(oss.str(), DColor::Yellow);
                }
#endif
*/
                // Find the hit that is most aligned with the up vector
                mGroundBodyID = rhsBodyID;
                mGroundBodySubShapeID = rhsSubShapeID;
                mGroundPosition = worldContactPosition;
                mGroundRelativePosition = incomingRelativePosition;
                mGroundRelativePositionScore = incomingRelativePositionScore;
                mGroundVelAlignmentScore = incomingVelAlignmentScore;
                mGroundNormal = normal;
                mGroundBestDot = dot;
                mGroundUd = udRhs;
                mGroundUdt = udtRhs;
            }
        }

        if (UDT_PLAYER != udtRhs && UDT_NPC != udtRhs) {
            float absDot = abs(dot);
            if (!shouldSkipWallServing && absDot < cDefaultWallDotThreshold) {
                if (absDot < mWallBestDot || (absDot == mWallBestDot && udRhs < mWallUd)) {
                    mWallBodyID = rhsBodyID;
                    mWallNormal = normal;
                    mWallBestDot = dot;
                    mWallUd = udRhs;
                }
            } else if (!shouldSkipGroundServing) {
                float ceilingDot = -dot;
                if (!mCurrIsFlying) {
                    if (ceilingDot > globalPrimitiveConsts->crouch_forcing_ceiling_dot_threshold()) {
                        const Vec3& lhsIntendedVel = mChdInputInducedMotion->velCOM;
                        Vec3 rhsCOMPosition;
                        Quat rhsQ;
                        mBi->GetPositionAndRotation(rhsBodyID, rhsCOMPosition, rhsQ);
                        Vec3 rhsLinearVelocity, rhsAngularVel;
                        Vec3 contactPointOn2 = (worldContactPosition - rhsCOMPosition);
                        mBi->GetLinearAndAngularVelocity(rhsBodyID, rhsLinearVelocity, rhsAngularVel);
                        Vec3 rhsPointVel = rhsLinearVelocity + rhsAngularVel.Cross(contactPointOn2);
                        
                        if (rhsPointVel.IsNearZero() && mBaseBattleFilter->canForceCrouching(mUd, mUdt, mCurrChd, udRhs)) {
                            // The regular case
                            mCrouchForcerUd = udRhs;
                            mCrouchForcerUdt = udtRhs;
/*
#ifndef NDEBUG
                            std::ostringstream oss;
                            const TransformedShape& lhsTs = mBi->GetTransformedShape(mBodyID);
                            const AABox& lhsAABB = lhsTs.GetWorldSpaceBounds();
                            const TransformedShape& rhsTs = mBi->GetTransformedShape(rhsBodyID);
                            const AABox& rhsAABB = rhsTs.GetWorldSpaceBounds();
                            oss << "@currRdfId=" << mCurrRdfId << ", mCrouchForced is set by lhsAABB=(minX:" << lhsAABB.mMin.GetX() << ", minY:" << lhsAABB.mMin.GetY() << ", maxX:" << lhsAABB.mMax.GetX() << ", maxY:" << lhsAABB.mMax.GetY() << "), rhsAABB=(minX:" << rhsAABB.mMin.GetX() << ", minY: " << rhsAABB.mMin.GetY() << ", maxX:" << rhsAABB.mMax.GetX() << ", maxY:" << rhsAABB.mMax.GetY() << "), (udRhs=" << udRhs << ", ceilingDot=" << ceilingDot << " > threshold=" << globalPrimitiveConsts->crouch_forcing_ceiling_dot_threshold() << "), worldSpaceNormalIntoBarrier=(" << worldSpaceNormalIntoBarrier.GetX() << ", " << worldSpaceNormalIntoBarrier.GetY() << "), worldContactPosition=(" << worldContactPosition.GetX() << ", " << worldContactPosition.GetY() << "), rhsCOMPosition=(" << rhsCOMPosition.GetX() << ", " << rhsCOMPosition.GetY() << "), a near-zero-rhsPointVel=[" << rhsPointVel.GetX() << "," << rhsPointVel.GetY() << "])";
                            Debug::Log(oss.str(), DColor::Yellow);
#endif
*/
                        } else {
                            // float rhsPointVelDotPenetrationIntoSelf = rhsPointVel.Dot(worldSpaceNormalIntoBarrier);
                            bool rhsProactivelySqueezingDown1 = (0 > rhsPointVel.GetY() && 0 < worldSpaceNormalIntoBarrier.GetY());
                            if (rhsProactivelySqueezingDown1) {
                                float rhsPointVelNormDot = rhsPointVel.Normalized().Dot(-mUp);
                                bool rhsProactivelySqueezingDown2 = rhsPointVelNormDot > 0.5;
                                if (rhsProactivelySqueezingDown2 && mBaseBattleFilter->canForceCrouching(mUd, mUdt, mCurrChd, udRhs)) {
                                    mCrouchForcerUd = udRhs;
                                    mCrouchForcerUdt = udtRhs;
/*
#ifndef NDEBUG
                                    std::ostringstream oss;
                                    oss << "@currRdfId=" << mCurrRdfId << ", mCrouchForced is set by (udRhs=" << udRhs << ", ceilingDot=" << ceilingDot << ", a non-zero-rhsPointVel=[" << rhsPointVel.GetX() << "," << rhsPointVel.GetY() << "], worldSpaceNormalIntoBarrier=[" << worldSpaceNormalIntoBarrier.GetX() << "," << worldSpaceNormalIntoBarrier.GetY() << "])";
                                    Debug::Log(oss.str(), DColor::Yellow);
#endif
*/
                                }
                            } else {
                                // bool chdRunningIntoBarrier = (0 < worldSpaceNormalIntoBarrier.Dot(lhsIntendedVel));
                                /*
                                [REMINDER] Otherwise even if "true == chdRunningIntoBarrier" we shouldn't force crouching, because it might cause intermittent "CrouchIdle1 (forced) -> Walking -> ... -> CrouchIdle1 (forced) -> Walking -> ..." transitions if the character keeps running in the same direction.
                                */
                            }
                        }
                    }
                }
            }
        }
    }
};

#endif
