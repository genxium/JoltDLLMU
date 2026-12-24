#pragma once

#include <Jolt/Jolt.h>
#include <Jolt/Physics/Constraints/Constraint.h>
#include <Jolt/Physics/Constraints/TwoBodyConstraint.h>
#include <Jolt/Physics/Constraints/ConstraintPart/AxisConstraintPart.h>
#include <Jolt/Physics/Constraints/ConstraintPart/DualAxisConstraintPart.h>
#include <Jolt/Physics/Constraints/ConstraintPart/AngleConstraintPart.h>
#include <Jolt/Physics/Constraints/ConstraintPart/HingeRotationConstraintPart.h>
#include <Jolt/Physics/Constraints/ConstraintPart/PointConstraintPart.h>
#include <Jolt/Physics/Constraints/ConstraintPart/RotationEulerConstraintPart.h>
#include <Jolt/Physics/Body/Body.h>
#include <Jolt/Core/StreamIn.h>
#include <Jolt/Core/StreamOut.h>
#ifdef JPH_DEBUG_RENDERER
#include <Jolt/Renderer/DebugRenderer.h>
#endif

JPH_NAMESPACE_BEGIN

class MovementWithSpinConstraintSettings final : public TwoBodyConstraintSettings
{
public:
    bool mHasLinear = false;
    bool mHasSpin = false;
    bool mHasDistance = false;
    bool mHasLinearLimits = false;
    bool mHasSpinLimits = false;
    Vec3 mLinearAxisWorld = Vec3::sAxisX();
    Vec3 mSpinAxisWorld = Vec3::sAxisZ();
    Quat mInitialRot1 = Quat::sIdentity();
    Quat mInitialRot2 = Quat::sIdentity();
    float mLinearLimitMin = -FLT_MAX;
    float mLinearLimitMax = FLT_MAX;
    float mSpinLimitMin = -JPH_PI;
    float mSpinLimitMax = JPH_PI;
    float mDistance = 0.0f;

    virtual TwoBodyConstraint *Create(Body &inBody1, Body &inBody2) const override;
};

/// Linear, distance, and spin motion use independent frames, so linear and spin axes
/// are not restricted to two perpendicular axes of one orthonormal SixDOF frame.
class MovementWithSpinConstraint final : public TwoBodyConstraint
{
public:
    JPH_OVERRIDE_NEW_DELETE

    MovementWithSpinConstraint(Body &inBody1, Body &inBody2, const MovementWithSpinConstraintSettings &inSettings);

    virtual EConstraintSubType GetSubType() const override { return EConstraintSubType::MvSpin; }
    virtual void NotifyShapeChanged(const BodyID &inBodyID, Vec3Arg inDeltaCOM) override;
    virtual void SetupVelocityConstraint(float inDeltaTime) override;
    virtual void ResetWarmStart() override;
    virtual void WarmStartVelocityConstraint(float inWarmStartImpulseRatio) override;
    virtual bool SolveVelocityConstraint(float inDeltaTime) override;
    virtual bool SolvePositionConstraint(float inDeltaTime, float inBaumgarte) override;
#ifdef JPH_DEBUG_RENDERER
    virtual void DrawConstraint(DebugRenderer *inRenderer) const override;
    virtual void DrawConstraintLimits(DebugRenderer *inRenderer) const override;
#endif
    virtual void SaveState(StateRecorder &inStream) const override;
    virtual void RestoreState(StateRecorder &inStream) override;
    virtual Ref<ConstraintSettings> GetConstraintSettings() const override;

    virtual Mat44 GetConstraintToBody1Matrix() const override;
    virtual Mat44 GetConstraintToBody2Matrix() const override;

    float GetCurrentPosition() const;
    float GetCurrentAngle() const;

private:
    void CalculateR1R2U(Mat44Arg inRotation1, Mat44Arg inRotation2);
    void CalculatePositionConstraintProperties(Mat44Arg inRotation1, Mat44Arg inRotation2);
    void CalculateSlidingAxisAndPosition(Mat44Arg inRotation1);
    void CalculatePositionLimitsConstraintProperties(float inDeltaTime);
    void CalculateA1AndTheta();
    void CalculateSpinLimitsConstraintProperties(float inDeltaTime);
    void CalculateDistanceConstraintProperties(float inDeltaTime);

    bool mHasLinear;
    bool mHasSpin;
    bool mHasDistance;
    bool mHasLinearLimits;
    bool mHasSpinLimits;
    Vec3 mLinearAxisWorld;
    Vec3 mSpinAxisWorld;
    Quat mInitialRot1;
    Quat mInitialRot2;
    float mLinearLimitMin;
    float mLinearLimitMax;
    float mSpinLimitMin;
    float mSpinLimitMax;
    float mDistance;

    Vec3 mLocalSpaceLinearAxis1;
    Vec3 mLocalSpaceLinearNormal1;
    Vec3 mLocalSpaceLinearNormal2;
    Vec3 mLocalSpaceSpinAxis1;
    Vec3 mLocalSpaceSpinAxis2;
    Vec3 mLocalSpaceSpinNormal1;
    Vec3 mLocalSpaceSpinNormal2;
    Quat mInvInitialOrientation;

    Vec3 mR1;
    Vec3 mR2;
    Vec3 mU;
    Vec3 mWorldSpaceLinearAxis;
    Vec3 mN1;
    Vec3 mN2;
    float mD = 0.0f;
    Vec3 mWorldSpaceDistanceNormal;

    float mTheta = 0.0f;
    Vec3 mA1;

    DualAxisConstraintPart mPositionConstraintPart;
    AxisConstraintPart mPositionLimitsConstraintPart;
    PointConstraintPart mPointConstraintPart;
    AxisConstraintPart mDistanceConstraintPart;
    HingeRotationConstraintPart mRotationConstraintPart;
    AngleConstraintPart mSpinLimitsConstraintPart;
    RotationEulerConstraintPart mRotationLockConstraintPart;
};

inline MovementWithSpinConstraint::MovementWithSpinConstraint(Body &inBody1, Body &inBody2, const MovementWithSpinConstraintSettings &inSettings)
    : TwoBodyConstraint(inBody1, inBody2, inSettings),
      mHasLinear(inSettings.mHasLinear),
      mHasSpin(inSettings.mHasSpin),
      mHasDistance(inSettings.mHasDistance),
      mHasLinearLimits(inSettings.mHasLinearLimits),
      mHasSpinLimits(inSettings.mHasSpinLimits),
      mLinearAxisWorld(inSettings.mLinearAxisWorld),
      mSpinAxisWorld(inSettings.mSpinAxisWorld),
      mInitialRot1(inSettings.mInitialRot1),
      mInitialRot2(inSettings.mInitialRot2),
      mLinearLimitMin(inSettings.mLinearLimitMin),
      mLinearLimitMax(inSettings.mLinearLimitMax),
      mSpinLimitMin(inSettings.mSpinLimitMin),
      mSpinLimitMax(inSettings.mSpinLimitMax),
      mDistance(inSettings.mDistance)
{
    if (mHasLinear) {
        mLocalSpaceLinearAxis1 = mInitialRot1.Conjugated() * mLinearAxisWorld;
        mLocalSpaceLinearNormal1 = mLocalSpaceLinearAxis1.GetNormalizedPerpendicular();
        mLocalSpaceLinearNormal2 = mLocalSpaceLinearAxis1.Cross(mLocalSpaceLinearNormal1);
    }
    if (mHasSpin) {
        mLocalSpaceSpinAxis1 = mInitialRot1.Conjugated() * mSpinAxisWorld;
        mLocalSpaceSpinAxis2 = mInitialRot2.Conjugated() * mSpinAxisWorld;
        const Vec3 spinNormalWorld = mSpinAxisWorld.GetNormalizedPerpendicular();
        mLocalSpaceSpinNormal1 = mInitialRot1.Conjugated() * spinNormalWorld;
        mLocalSpaceSpinNormal2 = mInitialRot2.Conjugated() * spinNormalWorld;
        mInvInitialOrientation = RotationEulerConstraintPart::sGetInvInitialOrientationXZ(mLocalSpaceSpinNormal1, mLocalSpaceSpinAxis1, mLocalSpaceSpinNormal2, mLocalSpaceSpinAxis2);
    } else {
        mInvInitialOrientation = RotationEulerConstraintPart::sGetInvInitialOrientation(inBody1, inBody2);
    }
}

inline void MovementWithSpinConstraint::NotifyShapeChanged(const BodyID &inBodyID, Vec3Arg inDeltaCOM)
{
    (void)inBodyID;
    (void)inDeltaCOM;
}

inline float MovementWithSpinConstraint::GetCurrentPosition() const
{
    if (!mHasLinear) return 0.0f;
    Vec3 r1 = mBody1->GetRotation() * Vec3::sZero();
    Vec3 r2 = mBody2->GetRotation() * Vec3::sZero();
    Vec3 u = Vec3(mBody2->GetCenterOfMassPosition() - mBody1->GetCenterOfMassPosition()) + r2 - r1;
    return u.Dot(mBody1->GetRotation() * mLocalSpaceLinearAxis1);
}

inline float MovementWithSpinConstraint::GetCurrentAngle() const
{
    if (!mHasSpin) return 0.0f;
    Quat rotation1 = mBody1->GetRotation();
    Quat diff = mBody2->GetRotation() * mInvInitialOrientation * rotation1.Conjugated();
    return diff.GetRotationAngle(rotation1 * mLocalSpaceSpinAxis1);
}

inline void MovementWithSpinConstraint::CalculateR1R2U(Mat44Arg inRotation1, Mat44Arg inRotation2)
{
    mR1 = inRotation1 * Vec3::sZero();
    mR2 = inRotation2 * Vec3::sZero();
    mU = Vec3(mBody2->GetCenterOfMassPosition() - mBody1->GetCenterOfMassPosition()) + mR2 - mR1;
}

inline void MovementWithSpinConstraint::CalculatePositionConstraintProperties(Mat44Arg inRotation1, Mat44Arg inRotation2)
{
    mN1 = inRotation1 * mLocalSpaceLinearNormal1;
    mN2 = inRotation1 * mLocalSpaceLinearNormal2;
    mPositionConstraintPart.CalculateConstraintProperties(*mBody1, inRotation1, mR1 + mU, *mBody2, inRotation2, mR2, mN1, mN2);
}

inline void MovementWithSpinConstraint::CalculateSlidingAxisAndPosition(Mat44Arg inRotation1)
{
    if (mHasLinearLimits) {
        mWorldSpaceLinearAxis = inRotation1 * mLocalSpaceLinearAxis1;
        mD = mU.Dot(mWorldSpaceLinearAxis);
    }
}

inline void MovementWithSpinConstraint::CalculatePositionLimitsConstraintProperties(float inDeltaTime)
{
    bool below_min = mD <= mLinearLimitMin;
    if (mHasLinearLimits && (below_min || mD >= mLinearLimitMax)) {
        mPositionLimitsConstraintPart.CalculateConstraintPropertiesWithSettings(inDeltaTime, *mBody1, mR1 + mU, *mBody2, mR2, mWorldSpaceLinearAxis, 0.0f, mD - (below_min ? mLinearLimitMin : mLinearLimitMax), SpringSettings());
    } else {
        mPositionLimitsConstraintPart.Deactivate();
    }
}

inline void MovementWithSpinConstraint::CalculateA1AndTheta()
{
    if (mHasSpinLimits) {
        Quat rotation1 = mBody1->GetRotation();
        Quat diff = mBody2->GetRotation() * mInvInitialOrientation * rotation1.Conjugated();
        mA1 = rotation1 * mLocalSpaceSpinAxis1;
        mTheta = diff.GetRotationAngle(mA1);
    }
}

inline void MovementWithSpinConstraint::CalculateSpinLimitsConstraintProperties(float inDeltaTime)
{
    if (mHasSpinLimits && (mTheta <= mSpinLimitMin || mTheta >= mSpinLimitMax)) {
        const float dist_to_min = CenterAngleAroundZero(mTheta - mSpinLimitMin);
        const float dist_to_max = CenterAngleAroundZero(mTheta - mSpinLimitMax);
        const float angle_to_limit = std::fabs(dist_to_min) < std::fabs(dist_to_max) ? dist_to_min : dist_to_max;
        mSpinLimitsConstraintPart.CalculateConstraintPropertiesWithSettings(inDeltaTime, *mBody1, *mBody2, mA1, 0.0f, angle_to_limit, SpringSettings());
    } else {
        mSpinLimitsConstraintPart.Deactivate();
    }
}

inline void MovementWithSpinConstraint::CalculateDistanceConstraintProperties(float inDeltaTime)
{
    Vec3 delta = Vec3(mBody2->GetCenterOfMassPosition() - mBody1->GetCenterOfMassPosition());
    const float deltaLength = delta.Length();
    if (deltaLength > 0.0f) {
        mWorldSpaceDistanceNormal = delta / deltaLength;
    }
    const Vec3 r1PlusU = Vec3(mBody2->GetCenterOfMassPosition() - mBody1->GetCenterOfMassPosition());
    mDistanceConstraintPart.CalculateConstraintPropertiesWithSettings(inDeltaTime, *mBody1, r1PlusU, *mBody2, Vec3::sZero(), mWorldSpaceDistanceNormal, 0.0f, deltaLength - mDistance, SpringSettings());
}

inline void MovementWithSpinConstraint::SetupVelocityConstraint(float inDeltaTime)
{
    Mat44 rotation1 = Mat44::sRotation(mBody1->GetRotation());
    Mat44 rotation2 = Mat44::sRotation(mBody2->GetRotation());
    if (mHasLinear) {
        CalculateR1R2U(rotation1, rotation2);
        CalculatePositionConstraintProperties(rotation1, rotation2);
        CalculateSlidingAxisAndPosition(rotation1);
        CalculatePositionLimitsConstraintProperties(inDeltaTime);
    } else if (mHasDistance) {
        CalculateDistanceConstraintProperties(inDeltaTime);
    } else {
        mPointConstraintPart.CalculateConstraintProperties(*mBody1, rotation1, Vec3::sZero(), *mBody2, rotation2, Vec3::sZero());
    }
    if (mHasSpin) {
        mRotationConstraintPart.CalculateConstraintProperties(*mBody1, rotation1, rotation1.Multiply3x3(mLocalSpaceSpinAxis1), *mBody2, rotation2, rotation2.Multiply3x3(mLocalSpaceSpinAxis2));
        CalculateA1AndTheta();
        CalculateSpinLimitsConstraintProperties(inDeltaTime);
    } else {
        mRotationLockConstraintPart.CalculateConstraintProperties(*mBody1, rotation1, *mBody2, rotation2);
    }
}

inline void MovementWithSpinConstraint::ResetWarmStart()
{
    mPositionConstraintPart.Deactivate();
    mPositionLimitsConstraintPart.Deactivate();
    mDistanceConstraintPart.Deactivate();
    mPointConstraintPart.Deactivate();
    mRotationConstraintPart.Deactivate();
    mSpinLimitsConstraintPart.Deactivate();
    mRotationLockConstraintPart.Deactivate();
}

inline void MovementWithSpinConstraint::WarmStartVelocityConstraint(float inWarmStartImpulseRatio)
{
    if (mHasLinear) {
        mPositionConstraintPart.WarmStart(*mBody1, *mBody2, mN1, mN2, inWarmStartImpulseRatio);
        mPositionLimitsConstraintPart.WarmStart(*mBody1, *mBody2, mWorldSpaceLinearAxis, inWarmStartImpulseRatio);
    } else if (mHasDistance) {
        mDistanceConstraintPart.WarmStart(*mBody1, *mBody2, mWorldSpaceDistanceNormal, inWarmStartImpulseRatio);
    } else {
        mPointConstraintPart.WarmStart(*mBody1, *mBody2, inWarmStartImpulseRatio);
    }
    if (mHasSpin) {
        mRotationConstraintPart.WarmStart(*mBody1, *mBody2, inWarmStartImpulseRatio);
        mSpinLimitsConstraintPart.WarmStart(*mBody1, *mBody2, inWarmStartImpulseRatio);
    } else {
        mRotationLockConstraintPart.WarmStart(*mBody1, *mBody2, inWarmStartImpulseRatio);
    }
}

inline bool MovementWithSpinConstraint::SolveVelocityConstraint(float inDeltaTime)
{
    bool result = false;
    if (mHasLinear) {
        result |= mPositionConstraintPart.SolveVelocityConstraint(*mBody1, *mBody2, mN1, mN2);
        if (mPositionLimitsConstraintPart.IsActive()) {
            float min_lambda, max_lambda;
            if (mLinearLimitMin == mLinearLimitMax) {
                min_lambda = -FLT_MAX;
                max_lambda = FLT_MAX;
            } else if (mD <= mLinearLimitMin) {
                min_lambda = 0.0f;
                max_lambda = FLT_MAX;
            } else {
                min_lambda = -FLT_MAX;
                max_lambda = 0.0f;
            }
            result |= mPositionLimitsConstraintPart.SolveVelocityConstraint(*mBody1, *mBody2, mWorldSpaceLinearAxis, min_lambda, max_lambda);
        }
    } else if (mHasDistance) {
        if (mDistanceConstraintPart.IsActive()) {
            result |= mDistanceConstraintPart.SolveVelocityConstraint(*mBody1, *mBody2, mWorldSpaceDistanceNormal, -FLT_MAX, FLT_MAX);
        }
    } else {
        result |= mPointConstraintPart.SolveVelocityConstraint(*mBody1, *mBody2);
    }
    if (mHasSpin) {
        result |= mRotationConstraintPart.SolveVelocityConstraint(*mBody1, *mBody2);
        if (mSpinLimitsConstraintPart.IsActive()) {
            float min_lambda, max_lambda;
            if (mSpinLimitMin == mSpinLimitMax) {
                min_lambda = -FLT_MAX;
                max_lambda = FLT_MAX;
            } else if (mTheta <= mSpinLimitMin) {
                min_lambda = 0.0f;
                max_lambda = FLT_MAX;
            } else {
                min_lambda = -FLT_MAX;
                max_lambda = 0.0f;
            }
            result |= mSpinLimitsConstraintPart.SolveVelocityConstraint(*mBody1, *mBody2, mA1, min_lambda, max_lambda);
        }
    } else {
        result |= mRotationLockConstraintPart.SolveVelocityConstraint(*mBody1, *mBody2);
    }
    return result;
}

inline bool MovementWithSpinConstraint::SolvePositionConstraint(float inDeltaTime, float inBaumgarte)
{
    bool result = false;
    Mat44 rotation1 = Mat44::sRotation(mBody1->GetRotation());
    Mat44 rotation2 = Mat44::sRotation(mBody2->GetRotation());
    if (mHasLinear) {
        CalculateR1R2U(rotation1, rotation2);
        CalculatePositionConstraintProperties(rotation1, rotation2);
        result |= mPositionConstraintPart.SolvePositionConstraint(*mBody1, *mBody2, mU, mN1, mN2, inBaumgarte);
        if (mHasLinearLimits) {
            CalculateSlidingAxisAndPosition(rotation1);
            CalculatePositionLimitsConstraintProperties(inDeltaTime);
            if (mPositionLimitsConstraintPart.IsActive()) {
                if (mD <= mLinearLimitMin) {
                    result |= mPositionLimitsConstraintPart.SolvePositionConstraint(*mBody1, *mBody2, mWorldSpaceLinearAxis, mD - mLinearLimitMin, inBaumgarte);
                } else {
                    JPH_ASSERT(mD >= mLinearLimitMax);
                    result |= mPositionLimitsConstraintPart.SolvePositionConstraint(*mBody1, *mBody2, mWorldSpaceLinearAxis, mD - mLinearLimitMax, inBaumgarte);
                }
            }
        }
    } else if (mHasDistance) {
        Vec3 delta = Vec3(mBody2->GetCenterOfMassPosition() - mBody1->GetCenterOfMassPosition());
        const float deltaLength = delta.Length();
        const float positionError = deltaLength - mDistance;
        if (positionError != 0.0f) {
            CalculateDistanceConstraintProperties(inDeltaTime);
            result |= mDistanceConstraintPart.SolvePositionConstraint(*mBody1, *mBody2, mWorldSpaceDistanceNormal, positionError, inBaumgarte);
        }
    } else {
        mPointConstraintPart.CalculateConstraintProperties(*mBody1, rotation1, Vec3::sZero(), *mBody2, rotation2, Vec3::sZero());
        result |= mPointConstraintPart.SolvePositionConstraint(*mBody1, *mBody2, inBaumgarte);
    }
    if (mHasSpin) {
        rotation1 = Mat44::sRotation(mBody1->GetRotation());
        rotation2 = Mat44::sRotation(mBody2->GetRotation());
        mRotationConstraintPart.CalculateConstraintProperties(*mBody1, rotation1, rotation1.Multiply3x3(mLocalSpaceSpinAxis1), *mBody2, rotation2, rotation2.Multiply3x3(mLocalSpaceSpinAxis2));
        result |= mRotationConstraintPart.SolvePositionConstraint(*mBody1, *mBody2, inBaumgarte);
        if (mHasSpinLimits) {
            CalculateA1AndTheta();
            CalculateSpinLimitsConstraintProperties(inDeltaTime);
            if (mSpinLimitsConstraintPart.IsActive()) {
                const float dist_to_min = CenterAngleAroundZero(mTheta - mSpinLimitMin);
                const float dist_to_max = CenterAngleAroundZero(mTheta - mSpinLimitMax);
                const float angle_to_limit = std::fabs(dist_to_min) < std::fabs(dist_to_max) ? dist_to_min : dist_to_max;
                result |= mSpinLimitsConstraintPart.SolvePositionConstraint(*mBody1, *mBody2, angle_to_limit, inBaumgarte);
            }
        }
    } else {
        mRotationLockConstraintPart.CalculateConstraintProperties(*mBody1, Mat44::sRotation(mBody1->GetRotation()), *mBody2, Mat44::sRotation(mBody2->GetRotation()));
        result |= mRotationLockConstraintPart.SolvePositionConstraint(*mBody1, *mBody2, mInvInitialOrientation, inBaumgarte);
    }
    return result;
}

#ifdef JPH_DEBUG_RENDERER
inline void MovementWithSpinConstraint::DrawConstraint(DebugRenderer *inRenderer) const
{
    (void)inRenderer;
}

inline void MovementWithSpinConstraint::DrawConstraintLimits(DebugRenderer *inRenderer) const
{
    (void)inRenderer;
}
#endif

inline void MovementWithSpinConstraint::SaveState(StateRecorder &inStream) const
{
    // TODO: serialize the active constraint-part state if PhysicsSystem state snapshots are used.
    (void)inStream;
}

inline void MovementWithSpinConstraint::RestoreState(StateRecorder &inStream)
{
    // TODO: restore the active constraint-part state if PhysicsSystem state snapshots are used.
    (void)inStream;
}

inline Ref<ConstraintSettings> MovementWithSpinConstraint::GetConstraintSettings() const
{
    MovementWithSpinConstraintSettings *settings = new MovementWithSpinConstraintSettings;
    settings->mHasLinear = mHasLinear;
    settings->mHasSpin = mHasSpin;
    settings->mHasDistance = mHasDistance;
    settings->mHasLinearLimits = mHasLinearLimits;
    settings->mHasSpinLimits = mHasSpinLimits;
    settings->mLinearAxisWorld = mLinearAxisWorld;
    settings->mSpinAxisWorld = mSpinAxisWorld;
    settings->mInitialRot1 = mInitialRot1;
    settings->mInitialRot2 = mInitialRot2;
    settings->mLinearLimitMin = mLinearLimitMin;
    settings->mLinearLimitMax = mLinearLimitMax;
    settings->mSpinLimitMin = mSpinLimitMin;
    settings->mSpinLimitMax = mSpinLimitMax;
    settings->mDistance = mDistance;
    return settings;
}

inline Mat44 MovementWithSpinConstraint::GetConstraintToBody1Matrix() const
{
    if (mHasLinear) {
        return Mat44(Vec4(mLocalSpaceLinearAxis1, 0), Vec4(mLocalSpaceLinearNormal1, 0), Vec4(mLocalSpaceLinearNormal2, 0), Vec4(0, 0, 0, 1));
    }
    if (mHasSpin) {
        return Mat44(Vec4(mLocalSpaceSpinAxis1, 0), Vec4(mLocalSpaceSpinNormal1, 0), Vec4(mLocalSpaceSpinAxis1.Cross(mLocalSpaceSpinNormal1), 0), Vec4(0, 0, 0, 1));
    }
    return Mat44::sIdentity();
}

inline Mat44 MovementWithSpinConstraint::GetConstraintToBody2Matrix() const
{
    if (mHasSpin) {
        return Mat44(Vec4(mLocalSpaceSpinAxis2, 0), Vec4(mLocalSpaceSpinNormal2, 0), Vec4(mLocalSpaceSpinAxis2.Cross(mLocalSpaceSpinNormal2), 0), Vec4(0, 0, 0, 1));
    }
    return Mat44::sIdentity();
}

inline TwoBodyConstraint *MovementWithSpinConstraintSettings::Create(Body &inBody1, Body &inBody2) const
{
    return new MovementWithSpinConstraint(inBody1, inBody2, *this);
}

JPH_NAMESPACE_END
