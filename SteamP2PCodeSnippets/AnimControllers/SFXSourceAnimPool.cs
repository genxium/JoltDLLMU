using Google.Protobuf;
using jtshared;
using System;
using UnityEngine;

public class SFXSourceAnimPool : AbstractCacheableAnimNodePool<IMessage, Enum, IMessage, string, SFXSourceAnimController> {

    public SFXSourceAnimPool(in AbstractJoltMapController joltMap) : base(joltMap, 0, "") {
    }

    protected override GameObject loadPrefab(IMessage insConfig) {
        return joltMap.loadSfxSourcePrefab();
    }

    public string CalcSfxName(in Bullet bullet, in BulletConfig bulletConfig) {
        switch (bullet.BlState) {
            case BulletState.StartUp:
                switch (bulletConfig.BType) {
                    case BulletType.Melee:
                        return bulletConfig.CharacterEmitSfxName;
                    case BulletType.Summon:
                        /*
                        [Summon] A carrier's StartUp is the pure spawn DELAY ("StartupFrames" 8/30/52, staggered by
                        "SimultaneousMultiHitCnt" in "PbSkills.WolverineSummonCarrier*"), NOT an animation -- see the
                        "BulletType.Summon" branch of "JoltBulletAnimController.updateAnimUnderlying". Its emit SFX
                        belongs to the ACTIVE frame where the NPC actually pops in, exactly like the swirl sprite, so
                        stay silent here instead of blaring at the cast frame and holding a node that would be retired.
                        */
                        return "";
                    default:
                        return bulletConfig.FireballEmitSfxName;
                }
            case BulletState.Active:
                // [REMINDER] For a NON-MELEE bullet the emit clip owns the whole StartUp + Active stretch.
                // The SFX node only stays alive while this method returns a non-empty name: the caller skips
                // "GetOrCreateAnimNode" otherwise, and "HideInactiveAnimNodes" then retires the node and calls
                // "audioSource.Stop()". Before this case existed, the emit was cut the moment StartUp ended
                // (StartupFrames = 4 RDFs, ~67 ms), so nothing longer than that ever played past its attack.
                // Melee keeps the old behaviour -- a swing whoosh is meant to be short.
                // [Summon] is the exception to the "whole StartUp + Active stretch" rule: its StartUp is silent
                // (see above), so this Active stretch is the ENTIRE emit -- and it must NOT be offset by
                // "StartupFrames" in "SFXSourceAnimController".
                switch (bulletConfig.BType) {
                    case BulletType.Melee:
                        return "";
                    default:
                        return bulletConfig.FireballEmitSfxName;
                }
            case BulletState.Hit:
                return bulletConfig.HitSfxName;
            default:
                return "";
        }
    }

    public string CalcSfxName(in CharacterDownsync chd, in CharacterConfig chConfig) {
        switch (chd.ChState) {
            case CharacterState.Dashing:
            case CharacterState.BackDashing:
                return chConfig.DashingSfxName;
            case CharacterState.InAirDashing:
            case CharacterState.InAirBackDashing:
                if (!string.IsNullOrEmpty(chConfig.AirDashingSfxName)) {
                    return chConfig.AirDashingSfxName;
                } else {
                    return chConfig.DashingSfxName;
                }
            case CharacterState.Sliding:
                return chConfig.SlidingSfxName;
            case CharacterState.InAirIdle1ByJump:
                return chConfig.JumpingSfxName;
            case CharacterState.InAirIdle1BySlipJump:
                if (!string.IsNullOrEmpty(chConfig.SlipJumpingSfxName)) {
                    return chConfig.SlipJumpingSfxName;
                } else {
                    return chConfig.JumpingSfxName;
                }
            case CharacterState.InAirIdle2ByJump:
                if (!string.IsNullOrEmpty(chConfig.AirJumpingSfxName)) {
                    return chConfig.AirJumpingSfxName;
                } else {
                    return chConfig.JumpingSfxName;
                }
            case CharacterState.InAirIdle1ByWallJump:
                if (!string.IsNullOrEmpty(chConfig.WallJumpingSfxName)) {
                    return chConfig.WallJumpingSfxName;
                } else {
                    return chConfig.JumpingSfxName;
                }
            case CharacterState.Walking:
                return chConfig.WalkingSfxName;
            case CharacterState.InAirWalking:
                if (!string.IsNullOrEmpty(chConfig.AirWalkingSfxName)) {
                    return chConfig.AirWalkingSfxName;
                } else {
                    return chConfig.WalkingSfxName;
                }
            case CharacterState.Dying:
                // Anchored one-shot, replayable per "Dying" period thanks to the anchor reset in "SFXSourceAnimController.hideSelfCleanUp".
                return chConfig.DyingSfxName;
            default:
                if (0 != chd.GroundUd) {
                    if (0 < chd.FallstoppingRdfCountdown) {
                        return chConfig.LandingSfxName;
                    }
                }
                return "";
        }
    }
}
