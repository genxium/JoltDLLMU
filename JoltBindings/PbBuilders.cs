using System.Collections.Generic;
using Google.Protobuf.Collections;

namespace jtshared {
    public class PbBuilders {
        public static int EncodePatternForCancelTransit(int patternId, bool currEffInAir, bool currCrouching, bool currOnWall, bool currDashing, bool currWalking) {
            /*
            For simplicity,
            - "currSliding" = "currCrouching" + "currDashing"
            */
            int encodedPatternId = patternId;
            if (currEffInAir) {
                encodedPatternId += (1 << 16);
            }
            if (currCrouching) {
                encodedPatternId += (1 << 17);
            }
            if (currOnWall) {
                encodedPatternId += (1 << 18);
            }
            if (currDashing) {
                encodedPatternId += (1 << 19);
            }
            if (currWalking) {
                encodedPatternId += (1 << 20);
            }
            return encodedPatternId;
        }

        public static int EncodePatternForInitSkill(int patternId, bool currEffInAir, bool currCrouching, bool currOnWall, bool currDashing, bool currWalking, bool currInBlockStun, bool currAtked, bool currParalyzed) {
            int encodedPatternId = EncodePatternForCancelTransit(patternId, currEffInAir, currCrouching, currOnWall, currDashing, currWalking);
            if (currInBlockStun) {
                encodedPatternId += (1 << 21);
            }
            if (currAtked) {
                encodedPatternId += (1 << 22);
            }
            if (currParalyzed) {
                encodedPatternId += (1 << 23);
            }
            return encodedPatternId;
        }
    }

    public sealed partial class CharacterConfig {
        public CharacterConfig SetColliderDensity(float val) {
            this.ColliderDensity = val;
            return this;
        }
    }
    
    public sealed partial class BulletConfig {

        public BulletConfig UpsertCancelTransit(int patternId, uint skillId) {
            if (this.CancelTransit.ContainsKey(patternId)) {
                this.CancelTransit.Remove(patternId);
            }
            this.CancelTransit.Add(patternId, skillId);
            return this;
        }

        public BulletConfig SetAllowsWalking(bool val) {
            this.AllowsWalking = val;
            return this;
        }

        public BulletConfig SetAllowsCrouching(bool val) {
            this.AllowsCrouching = val;
            return this;
        }

        public BulletConfig SetStartupFrames(int val) {
            this.StartupFrames = val;
            return this;
        }

        public BulletConfig SetStartupInvincibleFrames(int val) {
            this.StartupInvincibleFrames = val;
            return this;
        }

        public BulletConfig SetActiveFrames(int val) {
            this.ActiveFrames = val;
            return this;
        }

        public BulletConfig SetHitStunFrames(int val) {
            this.HitStunFrames = val;
            return this;
        }

        public BulletConfig SetBlockStunFrames(int val) {
            this.BlockStunFrames = val;
            return this;
        }

        public BulletConfig SetHitInvincibleFrames(int val) {
            this.HitInvincibleFrames = val;
            return this;
        }

        public BulletConfig SetCooldownFrames(int val) {
            this.CooldownFrames = val;
            return this;
        }

        public BulletConfig SetFinishingFrames(int val) {
            this.FinishingFrames = val;
            return this;
        }

        public BulletConfig SetSpeed(int val) {
            this.Speed = val;
            return this;
        }

        public BulletConfig SetSpeedIfNotHit(int val) {
            this.SpeedIfNotHit = val;
            return this;
        }

        public BulletConfig SetHitboxOffsets(float hitboxOffsetX, float hitboxOffsetY) {
            this.HitboxOffsetX = hitboxOffsetX;
            this.HitboxOffsetY = hitboxOffsetY;
            return this;
        }

        public BulletConfig SetHitboxHalfSizes(float hitboxHalfSizeX, float hitboxHalfSizeY) {
            this.HitboxHalfSizeX = hitboxHalfSizeX;
            this.HitboxHalfSizeY = hitboxHalfSizeY;
            return this;
        }

        public BulletConfig SetOmitSoftPushback(bool val) {
            this.OmitSoftPushback = val;
            return this;
        }

        public BulletConfig SetEmissionInduced(bool val) {
            this.EmissionInduced = val;
            return this;
        }

        public BulletConfig SetSelfLockVel(float x, float y, float yWhenFlying) {
            this.SelfLockVelX = x;
            this.SelfLockVelY = y;
            this.SelfLockVelYWhenFlying = yWhenFlying;
            return this;
        }

        public BulletConfig SetDamage(int val) {
            this.Damage = val;
            return this;
        }

        public BulletConfig SetCancellableFrames(int st, int ed) {
            this.CancellableStFrame = st;
            this.CancellableEdFrame = ed;
            return this;
        }

        public BulletConfig SetPushbacks(float pushbackVelX, float pushbackVelY) {
            this.PushbackVelX = pushbackVelX;
            this.PushbackVelY = pushbackVelY;
            return this;
        }

        public BulletConfig SetAirLinearDamping(float val) {
            this.AirLinearDamping = val;
            return this;
        }

        public BulletConfig SetHopperMissile(bool val) {
            this.HopperMissile = val;
            return this;
        }

        public BulletConfig SetMissileAngularSpeed(float radiansPerSecond) {
            this.MissileAngularSpeed = radiansPerSecond;
            return this;
        }

        public BulletConfig SetMissileSearchIntervalPow2Minus1(uint pow2Minus1) {
            this.MissileSearchIntervalPow2Minus1 = pow2Minus1;
            return this;
        }

        public BulletConfig SetMissileVision(float offsetX, float offsetY, float halfHeight, float topRadius, float bottomRadius) {
            this.MissileVisionOffsetX = offsetX;
            this.MissileVisionOffsetY = offsetY;
            this.MissileVisionHalfHeight = halfHeight;
            this.MissileVisionTopRadius = topRadius;
            this.MissileVisionBottomRadius = bottomRadius;
            return this;
        }

        public BulletConfig SetSimultaneousMultiHitCnt(uint simultaneousMultiHitCnt) {
            this.SimultaneousMultiHitCnt = simultaneousMultiHitCnt;
            return this;
        }

        public BulletConfig SetRenderRotationAlongVelocity(bool yesOrNo) {
            RenderRotationAlongVelocity = yesOrNo;
            return this;
        }

        public BulletConfig SetMhType(MultiHitType mhType) {
            MhType = mhType;
            return this;
        }

        public BulletConfig SetRemainsUponHit(bool val) {
            RemainsUponHit = val;
            return this;
        }

        public BulletConfig SetAnimName(string val) {
            AnimName = val;
            return this;
        }

        public BulletConfig SetVanishingAnimRdfCnt(int val) {
            VanishingAnimRdfCnt = val;
            return this;
        }

        public BulletConfig SetBlowUp(bool val) {
            BlowUp = val;
            return this;
        }

        public BulletConfig SetBlowUpOnAirHitOnly(bool val) {
            BlowUpOnAirHitOnly = val;
            return this;
        }

        public BulletConfig SetMhInheritsSpin(bool val) {
            MhInheritsSpin = val;
            return this;
        }

        public BulletConfig SetElementalAttrs(uint val) {
            ElementalAttrs = val;
            return this;
        }

        public BulletConfig SetActiveAnimLoopingRdfOffset(int val) {
            ActiveAnimLoopingRdfOffset = val;
            return this;
        }

        public BulletConfig SetMeleeHitSelfStunFrames(int val) {
            MeleeHitSelfStunFrames = val;
            return this;
        }

        public BulletConfig SetDelaySelfVelToActive(bool val) {
            DelaySelfVelToActive = val;
            return this;
        }
    }

    public sealed partial class Skill {
        
        public Skill AddHit(BulletConfig val) {
            Hits.Add(val);
            return this;
        }
    }

    public sealed partial class StoryPointStep {
        public StoryPointStep AddLine(StoryPointDialogLine val) {
            Lines.Add(val);
            return this;
        }
    }

    public sealed partial class StoryPoint {
        public StoryPoint AddStep(StoryPointStep val) {
            Steps.Add(val);
            return this;
        }
    }

    public sealed partial class BuffConfig {
        public BuffConfig AddAssociatedDebuff(uint val) {
            AssociatedDebuffs.Add(val);
            return this;
        }
    }

    public sealed partial class SerializableConvexPolygon {
        public SerializableConvexPolygon AddPoints(List<PbVec2> points) {
            Points.Add(points);
            return this;
        }

        public SerializableConvexPolygon AddPoints(RepeatedField<PbVec2> points) {
            Points.Add(points);
            return this;
        }

        public SerializableConvexPolygon SetBox(bool isBox, float qx, float qy, float qz, float qw) {
            IsBox = isBox;
            BoxQX = qx;
            BoxQY = qy;
            BoxQZ = qz;
            BoxQW = qw;
            return this;
        }
    }
}
