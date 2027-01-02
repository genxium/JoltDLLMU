using System.Collections.Generic;
using Google.Protobuf.Collections;
using JoltCSharp;

namespace jtshared {
    public class PbBuilders {
        /*
        Both encoders delegate to the engine ("BaseBattleCollisionFilter::EncodePatternFor*", exposed as
        "APP_EncodePatternFor*"), because the keys they produce are looked up verbatim inside the battle: keeping a second
        copy of the bit layout here would let a new state bit engine-side silently orphan every authored cell (a lookup that
        never matches falls back to the baseline, so nothing crashes and nothing is logged).

        The managed fallbacks below exist for one consumer only: "PbConstsWriter" builds the checked-in "@*.pb" payloads and
        runs before (and without) any engine binary, so it cannot P/Invoke. It falls into the fallback automatically once the
        probe in "NativeEncodersAvailable" proves the native library is unloadable.
        */
        public static int EncodePatternForCancelTransit(int patternId, bool currEffInAir, bool currCrouching, bool currOnWall, bool currDashing, bool currWalking) {
            if (NativeEncodersAvailable) {
                return Bindings.APP_EncodePatternForCancelTransit(patternId, currEffInAir, currCrouching, currOnWall, currDashing, currWalking);
            }
            return EncodePatternForCancelTransitManaged(patternId, currEffInAir, currCrouching, currOnWall, currDashing, currWalking);
        }

        public static int EncodePatternForInitSkill(int patternId, bool currEffInAir, bool currCrouching, bool currOnWall, bool currDashing, bool currWalking, bool currInBlockStun, bool currAtked, bool currParalyzed) {
            if (NativeEncodersAvailable) {
                return Bindings.APP_EncodePatternForInitSkill(patternId, currEffInAir, currCrouching, currOnWall, currDashing, currWalking, currInBlockStun, currAtked, currParalyzed);
            }
            return EncodePatternForInitSkillManaged(patternId, currEffInAir, currCrouching, currOnWall, currDashing, currWalking, currInBlockStun, currAtked, currParalyzed);
        }

        private static bool? s_nativeEncodersAvailable = null;
        private static bool NativeEncodersAvailable {
            get {
                if (s_nativeEncodersAvailable.HasValue) {
                    return s_nativeEncodersAvailable.Value;
                }
                try {
                    Bindings.APP_EncodePatternForCancelTransit(0, false, false, false, false, false);
                    s_nativeEncodersAvailable = true;
                } catch (System.DllNotFoundException) {
                    s_nativeEncodersAvailable = false;
                } catch (System.EntryPointNotFoundException) {
                    s_nativeEncodersAvailable = false;
                } catch (System.BadImageFormatException) {
                    s_nativeEncodersAvailable = false;
                }
                return s_nativeEncodersAvailable.Value;
            }
        }

        private static int EncodePatternForCancelTransitManaged(int patternId, bool currEffInAir, bool currCrouching, bool currOnWall, bool currDashing, bool currWalking) {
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

        private static int EncodePatternForInitSkillManaged(int patternId, bool currEffInAir, bool currCrouching, bool currOnWall, bool currDashing, bool currWalking, bool currInBlockStun, bool currAtked, bool currParalyzed) {
            int encodedPatternId = EncodePatternForCancelTransitManaged(patternId, currEffInAir, currCrouching, currOnWall, currDashing, currWalking);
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

        /*
        Thin adapters over the engine's own resolution. The rules -- which cell claims what, how the claim key is
        derived, what the slot shape is -- exist only in C++ now ("APP_ResolveInventorySlotShape" /
        "APP_CalcChdDerivedConfig"), so the badge name and the gauge divisor cannot drift from what the battle used.
        */
        public const int cSlotBadgeNameCapacity = 64;

        public static InventorySlotConfig? ResolveAtk1Magazine(CharacterConfig cc, ulong skillTreeState) {
            return ResolveInventorySlotConfig(cc.SpeciesId, skillTreeState, false);
        }

        public static InventorySlotConfig? ResolveSuperAtkGauge(CharacterConfig cc, ulong skillTreeState) {
            return ResolveInventorySlotConfig(cc.SpeciesId, skillTreeState, true);
        }

        /// The air-jump quota keyed off the airborne plain-A cell ("pattern_a"); it replaced "default_air_jump_quota".
        public static uint AirJumpQuotaCap(CharacterConfig cc, ulong skillTreeState) {
            Bindings.APP_CalcChdDerivedConfig(cc.SpeciesId, 0, 0UL, skillTreeState, out _, out _, out uint jumpQuotaCap, out _);
            return jumpQuotaCap;
        }

        public static uint AirDashQuotaCap(CharacterConfig cc, ulong skillTreeState) {
            Bindings.APP_CalcChdDerivedConfig(cc.SpeciesId, 0, 0UL, skillTreeState, out _, out _, out _, out uint dashQuotaCap);
            return dashQuotaCap;
        }

        private static InventorySlotConfig? ResolveInventorySlotConfig(uint speciesId, ulong skillTreeState, bool forSuperAtkGauge) {
            byte[] badgeNameBytes = new byte[cSlotBadgeNameCapacity];
            Bindings.APP_ResolveInventorySlotShape(speciesId, skillTreeState, forSuperAtkGauge ? 1 : 0,
                out int found, out int stockType, out uint quota, out int framesToRecover, out int gaugeRequired,
                badgeNameBytes, badgeNameBytes.Length, out int badgeNameLen);
            if (0 == found) return null;
            var ret = new InventorySlotConfig {
                StockType = (InventorySlotStockType)stockType,
                Quota = quota,
                FramesToRecover = framesToRecover,
                GaugeRequired = gaugeRequired,
            };
            if (0 < badgeNameLen) {
                // "badgeNameLen" is the full UTF-8 length; the engine truncates to the buffer and always terminates it.
                int copyLen = (badgeNameLen < badgeNameBytes.Length) ? badgeNameLen : badgeNameBytes.Length - 1;
                ret.BadgeName = System.Text.Encoding.UTF8.GetString(badgeNameBytes, 0, copyLen);
            }
            return ret;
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

        public BulletConfig SetDodgeableEdFrame(int val) {
            this.DodgeableEdFrame = val;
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

        public BulletConfig SetStartupCarriesHitboxOffset(bool val) {
            this.StartupCarriesHitboxOffset = val;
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

        public BulletConfig SetIgnoreSlipJumpablePlatforms(bool val) {
            this.IgnoreSlipJumpablePlatforms = val;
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
