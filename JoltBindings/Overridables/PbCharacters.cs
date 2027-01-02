using Google.Protobuf.Collections;
using jtshared;
using System;
using static JoltCSharp.PbPrimitives;
using static jtshared.PbBuilders;

namespace JoltCSharp {
    public class PbCharacters {
        private PrimitiveConsts primitiveConsts;
        public PbCharacters(PrimitiveConsts primitiveConsts) {
            this.primitiveConsts = primitiveConsts;
        }

        protected MapField<uint, CharacterConfig>? underlying;

        protected virtual bool lazyInit() {
            if (null != underlying) return true;
            underlying = new MapField<uint, CharacterConfig>() { };

            /*
            Skill-tree growth is authored on the "CharacterConfig" itself rather than in a separate table: each
            species' "InitSkillTransit" below is the starter kit, and "EncodedPatternSkillTreeClaimMask" paired with
            "TreeMaskSkillTransit" holds the ladders that rewrite one of those cells once a mask bit is earned. See
            the field comment in "serializable_data.proto" for the keying rule and for the clone recipe used to add
            a cancel route, which belongs to a cloned "Skill" rather than to "BulletConfig.CancelTransit".
            */

            /**
         [WARNING] 

         The "CapsuleHalfHeight" component of "BlownUp/LayDown/Dying" MUST be smaller or equal to that of "Shrinked", such that when a character is blown up and falled onto a "slip-jump provider", it wouldn't trigger an unexpected slip-jump.

         Reference value for "JumpStartupFrames" -- Ibuki in Street Figher IV/V has a pre-jump frame count of 4, according to https://streetfighter.fandom.com/wiki/Jump. I also counted that of Ken in Street Fighter VI by 60fps recording and got the same result.

         In the current jumping implementation, "descending time t_desc" is proportional to "lambda = jump_acc_mag_y/gravity_y_magnitude", i.e. 

         ```
         t_desc = jump_ascending_seconds*sqrt{(lambda)*(1+lambda)}

         where 

         jump_ascending_seconds = (jump_startup_frames+1)*estimated_seconds_per_rdf
         ``` 
         */
            CharacterConfig BLADEGIRL = new CharacterConfig {
                SpeciesId = SPECIES_BLADEGIRL,
                SpeciesName = "BladeGirl",
                Hp = 150,
                LayDownFramesToRecover = 12,
                GetUpInvincibleFrames = 19,
                GetUpFramesToRecover = 14,
                Speed = 2.3f * BATTLE_DYNAMICS_FPS,
                JumpAccMagY = 4.4f * GRAVITY_Y_MAGNITUDE,
                JumpStartupFrames = 3,
                AccMagX = 0.13f * BATTLE_DYNAMICS_FPS * BATTLE_DYNAMICS_FPS,
                AngYSpeed = StdYAxisAngularSpeedPerRdf * BATTLE_DYNAMICS_FPS,
                OnWallEnabled = true,
                CrouchingEnabled = true,
                CrouchingAtkEnabled = true, // It's actually weird to have "false == CrouchingAtkEnabled && true == CrouchingEnabled", but flexibility provided anyway
                WallJumpFramesToRecover = 8,
                WallJumpAccMagX = 0.25f * BATTLE_DYNAMICS_FPS * BATTLE_DYNAMICS_FPS,
                WallJumpAccMagY = 1.5f * GRAVITY_Y_MAGNITUDE,
                WallSlideVelY = (-1f) * BATTLE_DYNAMICS_FPS,
                WallAngYSpeed = OnWallYAxisAngularSpeedPerRdf * BATTLE_DYNAMICS_FPS,
                WallJumpFreeSpeed = 3.0f * BATTLE_DYNAMICS_FPS,

                CapsuleRadius = (8.0f), // [WARNING] Being too "wide" can make "CrouchIdle1" bouncing on slopes!
                CapsuleHalfHeight = (16.0f),
                ShrinkedCapsuleRadius = (8.0f),
                ShrinkedCapsuleHalfHeight = (10.0f),
                LayDownCapsuleRadius = (8.0f),
                LayDownCapsuleHalfHeight = (8.0f),
                DyingCapsuleRadius = (8.0f),
                DyingCapsuleHalfHeight = (8.0f),
                Hardness = 5,
                MinFallingVelY = DEFAULT_MIN_FALLING_VEL_Y * BATTLE_DYNAMICS_FPS,
                DodgedFramesInvincible = 12,
                DodgeRewardGaugeInc = 15,
                GaugeIncWhenExhausted = 80,
                Ifc = IfaceCat.Flesh,
                TransformIntoSpeciesIdUponDeath = SPECIES_NONE_CH,
                InplacePromptYOffset = (28.0f),

                AirJumpSkillId = PbPrimitives.DefaultAirJumpSkillId,
            };

            CharacterConfig BOUNTY_HUNTER = new CharacterConfig {
                SpeciesId = SPECIES_BOUNTYHUNTER,
                SpeciesName = "BountyHunter",
                Hp = 150,
                LayDownFramesToRecover = 16,
                GetUpInvincibleFrames = 34,
                GetUpFramesToRecover = 30,
                Speed = 2.3f * BATTLE_DYNAMICS_FPS,
                JumpAccMagY = 4.4f * GRAVITY_Y_MAGNITUDE,
                JumpStartupFrames = 3,
                AccMagX = 0.13f * BATTLE_DYNAMICS_FPS * BATTLE_DYNAMICS_FPS,
                AngYSpeed = StdYAxisAngularSpeedPerRdf * BATTLE_DYNAMICS_FPS,
                OnWallEnabled = true,
                CrouchingEnabled = true,
                CrouchingAtkEnabled = true,
                WallJumpFramesToRecover = 8,
                WallJumpAccMagX = 0.25f * BATTLE_DYNAMICS_FPS * BATTLE_DYNAMICS_FPS,
                WallJumpAccMagY = 1.5f * GRAVITY_Y_MAGNITUDE,
                WallSlideVelY = (-1) * BATTLE_DYNAMICS_FPS,
                WallAngYSpeed = OnWallYAxisAngularSpeedPerRdf * BATTLE_DYNAMICS_FPS,
                WallJumpFreeSpeed = 3.0f * BATTLE_DYNAMICS_FPS,

                CapsuleRadius = (8.0f), // [WARNING] Being too "wide" can make "CrouchIdle1" bouncing on slopes!
                CapsuleHalfHeight = (16.0f),
                ShrinkedCapsuleRadius = (8.0f),
                ShrinkedCapsuleHalfHeight = (10.0f),
                LayDownCapsuleRadius = (8.0f),
                LayDownCapsuleHalfHeight = (8.0f),
                DyingCapsuleRadius = (8.0f),
                DyingCapsuleHalfHeight = (8.0f),
                Hardness = 5,
                MinFallingVelY = DEFAULT_MIN_FALLING_VEL_Y * BATTLE_DYNAMICS_FPS,
                DodgedFramesInvincible = 12,
                DodgeRewardGaugeInc = 15,
                Atk1UsesMagazine = true,
                Atk1Magazine = new InventorySlotConfig {
                    StockType = InventorySlotStockType.TimedMagazineIv,
                    Quota = 16,
                    FramesToRecover = 25,
                    BadgeName = "Pistol"
                },
                SuperAtkGauge = new InventorySlotConfig {
                    StockType = InventorySlotStockType.GaugedMagazineIv,
                    Quota = 3,
                    GaugeRequired = 120,
                    FramesToRecover = 60,
                },
                GaugeIncWhenExhausted = 80,
                HasBtnBCharging = true,
                Ifc = IfaceCat.Flesh,
                TransformIntoSpeciesIdUponDeath = SPECIES_NONE_CH,
                TrailingRdfChargeableChStates = {
                    {(int)CharacterState.InAirIdle2ByJump, 25},
                    {(int)CharacterState.InAirIdle1ByWallJump, 25},
                },
                InplacePromptYOffset = (28.0f),

                AirJumpSkillId = PbPrimitives.DefaultAirJumpSkillId,
            };

            CharacterConfig BLACKSABER1 = new CharacterConfig {
                SpeciesId = SPECIES_BLACKSABER1,
                SpeciesName = "BlackSaber1",
                Hp = 40,
                LayDownFramesToRecover = 12,
                GetUpInvincibleFrames = 19,
                GetUpFramesToRecover = 14,
                Speed = 0.6f * BATTLE_DYNAMICS_FPS,
                JumpAccMagY = 4.6f * GRAVITY_Y_MAGNITUDE,
                JumpStartupFrames = 2,
                AccMagX = 0.05f * BATTLE_DYNAMICS_FPS * BATTLE_DYNAMICS_FPS,
                AngYSpeed = StdYAxisAngularSpeedPerRdf * BATTLE_DYNAMICS_FPS,
                VisionOffsetX = (16.0f),
                VisionOffsetY = (10.0f),
                VisionHalfHeight = (96.0f),
                VisionTopRadius = (32.0f),
                VisionBottomRadius = (48.0f),
                HasVisionReaction = true,
                VisionSearchIntervalPow2Minus1U = VISION_SEARCH_INTERVAL_IMMEDIATE_U - 1,
                VisionSearchIntervalPow2Minus1 = VISION_SEARCH_INTERVAL_IMMEDIATE - 1,
                CapsuleRadius = (6.0f), 
                CapsuleHalfHeight = (8.0f),
                ShrinkedCapsuleRadius = (6.0f),
                ShrinkedCapsuleHalfHeight = (8.0f),
                LayDownCapsuleRadius = (6.0f),
                LayDownCapsuleHalfHeight = (4.0f),
                DyingCapsuleRadius = (6.0f),
                DyingCapsuleHalfHeight = (4.0f),
                Hardness = 6,
                MinFallingVelY = DEFAULT_MIN_FALLING_VEL_Y * BATTLE_DYNAMICS_FPS,
                GaugeIncWhenExhausted = 50,
                Ifc = IfaceCat.Metal,
                TransformIntoSpeciesIdUponDeath = SPECIES_NONE_CH,
                InplacePromptYOffset = (12.0f),
            };

            CharacterConfig BLACKSABER1_TEST_NO_VISION = new CharacterConfig {
                IsTestCh = true,
                SpeciesId = SPECIES_BLACKSABER1_TEST_NO_VISION,
                SpeciesName = "BlackSaber1",
                Hp = 10,
                LayDownFramesToRecover = 12,
                GetUpInvincibleFrames = 19,
                GetUpFramesToRecover = 14,
                Speed = 0.8f * BATTLE_DYNAMICS_FPS,
                JumpAccMagY = 0,
                AccMagX = 0.1f * BATTLE_DYNAMICS_FPS * BATTLE_DYNAMICS_FPS,
                AngYSpeed = StdYAxisAngularSpeedPerRdf * BATTLE_DYNAMICS_FPS,
                CapsuleRadius = (6.0f), 
                CapsuleHalfHeight = (8.0f),
                ShrinkedCapsuleRadius = (6.0f),
                ShrinkedCapsuleHalfHeight = (8.0f),
                LayDownCapsuleRadius = (6.0f),
                LayDownCapsuleHalfHeight = (4.0f),
                DyingCapsuleRadius = (6.0f),
                DyingCapsuleHalfHeight = (4.0f),
                Hardness = 6,
                MinFallingVelY = DEFAULT_MIN_FALLING_VEL_Y * BATTLE_DYNAMICS_FPS,
                GaugeIncWhenExhausted = 50,
                Ifc = IfaceCat.Metal,
                TransformIntoSpeciesIdUponDeath = SPECIES_NONE_CH,
                InplacePromptYOffset = (12.0f),
            };

            CharacterConfig BLACKSABER1_TEST_WITH_VISION = new CharacterConfig {
                IsTestCh = true,
                SpeciesId = SPECIES_BLACKSABER1_TEST_WITH_VISION,
                SpeciesName = "BlackSaber1",
                Hp = 10,
                LayDownFramesToRecover = 12,
                GetUpInvincibleFrames = 19,
                GetUpFramesToRecover = 14,
                Speed = 0.6f * BATTLE_DYNAMICS_FPS,
                JumpAccMagY = 4.6f * GRAVITY_Y_MAGNITUDE,
                JumpStartupFrames = 2,
                AccMagX = 0.05f * BATTLE_DYNAMICS_FPS * BATTLE_DYNAMICS_FPS,
                AngYSpeed = StdYAxisAngularSpeedPerRdf * BATTLE_DYNAMICS_FPS,
                VisionOffsetX = (16.0f),
                VisionOffsetY = (10.0f),
                VisionHalfHeight = (30.0f),
                VisionTopRadius = (32.0f),
                VisionBottomRadius = (48.0f),
                HasVisionReaction = true,
                VisionSearchIntervalPow2Minus1U = VISION_SEARCH_INTERVAL_IMMEDIATE_U - 1,
                VisionSearchIntervalPow2Minus1 = VISION_SEARCH_INTERVAL_IMMEDIATE - 1,
                CapsuleRadius = (6.0f), 
                CapsuleHalfHeight = (8.0f),
                ShrinkedCapsuleRadius = (6.0f),
                ShrinkedCapsuleHalfHeight = (8.0f),
                LayDownCapsuleRadius = (6.0f),
                LayDownCapsuleHalfHeight = (4.0f),
                DyingCapsuleRadius = (6.0f),
                DyingCapsuleHalfHeight = (4.0f),
                Hardness = 6,
                MinFallingVelY = DEFAULT_MIN_FALLING_VEL_Y * BATTLE_DYNAMICS_FPS,
                GaugeIncWhenExhausted = 50,
                Ifc = IfaceCat.Metal,
                TransformIntoSpeciesIdUponDeath = SPECIES_NONE_CH,
                InplacePromptYOffset = (12.0f),
            };

            CharacterConfig BLACKSHOOTER1 = new CharacterConfig {
                SpeciesId = SPECIES_BLACKSHOOTER1,
                SpeciesName = "BlackShooter1",
                Hp = 40,
                Mp = 300,
                MpRegenPerInterval = 60,
                MpRegenInterval = 70,
                LayDownFramesToRecover = 12,
                GetUpInvincibleFrames = 19,
                GetUpFramesToRecover = 14,
                Speed = 0.6f * BATTLE_DYNAMICS_FPS,
                JumpAccMagY = 4.6f * GRAVITY_Y_MAGNITUDE,
                JumpStartupFrames = 2,
                AccMagX = 0.05f * BATTLE_DYNAMICS_FPS * BATTLE_DYNAMICS_FPS,
                AngYSpeed = StdYAxisAngularSpeedPerRdf * BATTLE_DYNAMICS_FPS,
                VisionOffsetX = (32.0f),
                VisionOffsetY = (10.0f),
                VisionHalfHeight = (96.0f),
                VisionTopRadius = (32.0f),
                VisionBottomRadius = (48.0f),
                HasVisionReaction = true,
                VisionSearchIntervalPow2Minus1U = VISION_SEARCH_INTERVAL_IMMEDIATE_U - 1,
                VisionSearchIntervalPow2Minus1 = VISION_SEARCH_INTERVAL_IMMEDIATE - 1,
                CapsuleRadius = (6.0f), 
                CapsuleHalfHeight = (8.0f),
                ShrinkedCapsuleRadius = (6.0f),
                ShrinkedCapsuleHalfHeight = (8.0f),
                LayDownCapsuleRadius = (6.0f),
                LayDownCapsuleHalfHeight = (4.0f),
                DyingCapsuleRadius = (6.0f),
                DyingCapsuleHalfHeight = (4.0f),
                Hardness = 6,
                ColliderDensity = 10.0f,
                MinFallingVelY = DEFAULT_MIN_FALLING_VEL_Y * BATTLE_DYNAMICS_FPS,
                GaugeIncWhenExhausted = 50,
                Ifc = IfaceCat.Metal,
                TransformIntoSpeciesIdUponDeath = SPECIES_NONE_CH,
                InplacePromptYOffset = (12.0f),
            };

            /*
            ACROBAT1: the 3D rigged "Acrobat A" jester. It ships an FBX prefab with the same ten playable
            CharacterState clips as BlackShooter1, so it clones BlackShooter1's gameplay config and skill wiring.
            */
            CharacterConfig ACROBAT1 = new CharacterConfig {
                SpeciesId = SPECIES_ACROBAT1,
                SpeciesName = "Acrobat1",
                Hp = 40,
                // One full bar pays for one ThunderBolt (260 MP); 30 MP per 60 rdf cannot refill it before 8 s.
                Mp = 260,
                MpRegenPerInterval = 30,
                MpRegenInterval = 60,
                LayDownFramesToRecover = 12,
                GetUpInvincibleFrames = 19,
                GetUpFramesToRecover = 14,
                Speed = 0.6f * BATTLE_DYNAMICS_FPS,
                JumpAccMagY = 4.6f * GRAVITY_Y_MAGNITUDE,
                JumpStartupFrames = 2,
                AccMagX = 0.05f * BATTLE_DYNAMICS_FPS * BATTLE_DYNAMICS_FPS,
                AngYSpeed = StdYAxisAngularSpeedPerRdf * BATTLE_DYNAMICS_FPS,
                VisionOffsetX = (32.0f),
                VisionOffsetY = (10.0f),
                VisionHalfHeight = (96.0f),
                VisionTopRadius = (32.0f),
                VisionBottomRadius = (48.0f),
                HasVisionReaction = true,
                VisionSearchIntervalPow2Minus1U = VISION_SEARCH_INTERVAL_IMMEDIATE_U - 1,
                VisionSearchIntervalPow2Minus1 = VISION_SEARCH_INTERVAL_IMMEDIATE - 1,
                // The 3D rigged jester is scaled to a BladeGirl-sized humanoid (see Acrobat1.prefab's visual children,
                // scale 1.95 -> ~2.44 world units tall; the runtime root scale is forced to +-1 by the anim controller).
                // Its capsule matches that silhouette instead of the 6/8 starter enemy box (which left it "too small").
                CapsuleRadius = (8.0f),
                CapsuleHalfHeight = (16.0f),
                ShrinkedCapsuleRadius = (8.0f),
                ShrinkedCapsuleHalfHeight = (16.0f),
                LayDownCapsuleRadius = (8.0f),
                LayDownCapsuleHalfHeight = (8.0f),
                DyingCapsuleRadius = (8.0f),
                DyingCapsuleHalfHeight = (8.0f),
                // A Dimmed Acrobat is either not yet awakened by its trigger or an already-fallen body. The default
                // fallback to the standing 8/16 capsule made the dormant Wave-2 Acrobat at x=71 in the Gate Hall an
                // invisible wall that the enlarged player-sized jump could no longer clear. Keep the dimmed body tiny
                // so it never blocks a live encounter; it becomes solid again the moment it awakes.
                DimmedCapsuleRadius = (2.0f),
                DimmedCapsuleHalfHeight = (4.0f),
                Hardness = 6,
                ColliderDensity = 10.0f,
                MinFallingVelY = DEFAULT_MIN_FALLING_VEL_Y * BATTLE_DYNAMICS_FPS,
                GaugeIncWhenExhausted = 50,
                Ifc = IfaceCat.Metal,
                TransformIntoSpeciesIdUponDeath = SPECIES_NONE_CH,
                InplacePromptYOffset = (12.0f),
                // First 12 rdf (0.2 s, clip frames 0..8) are the slow-walk intro, then the last 28 frames
                // (0.7 s) loop as the regular walk cycle — same scheme as BladeGirl's Walking entry.
                LoopingChStates = {
                    {(int)CharacterState.Walking, 12},
                },
            };

            CharacterConfig BLACKTHROWER1 = new CharacterConfig {
                SpeciesId = SPECIES_BLACKTHROWER1,
                SpeciesName = "BlackThrower1",
                Hp = 40,
                Mp = 300,
                MpRegenPerInterval = 60,
                MpRegenInterval = 80,
                LayDownFramesToRecover = 12,
                GetUpInvincibleFrames = 19,
                GetUpFramesToRecover = 14,
                Speed = 0.6f * BATTLE_DYNAMICS_FPS,
                JumpAccMagY = 4.6f * GRAVITY_Y_MAGNITUDE,
                JumpStartupFrames = 2,
                AccMagX = 0.05f * BATTLE_DYNAMICS_FPS * BATTLE_DYNAMICS_FPS,
                AngYSpeed = StdYAxisAngularSpeedPerRdf * BATTLE_DYNAMICS_FPS,
                VisionOffsetX = (32.0f),
                VisionOffsetY = (10.0f),
                VisionHalfHeight = (96.0f),
                VisionTopRadius = (32.0f),
                VisionBottomRadius = (48.0f),
                HasVisionReaction = true,
                VisionSearchIntervalPow2Minus1U = VISION_SEARCH_INTERVAL_IMMEDIATE_U - 1,
                VisionSearchIntervalPow2Minus1 = VISION_SEARCH_INTERVAL_IMMEDIATE - 1,
                CapsuleRadius = (6.0f), 
                CapsuleHalfHeight = (8.0f),
                ShrinkedCapsuleRadius = (6.0f),
                ShrinkedCapsuleHalfHeight = (8.0f),
                LayDownCapsuleRadius = (6.0f),
                LayDownCapsuleHalfHeight = (4.0f),
                DyingCapsuleRadius = (6.0f),
                DyingCapsuleHalfHeight = (4.0f),
                Hardness = 6,
                ColliderDensity = 15.0f,
                MinFallingVelY = DEFAULT_MIN_FALLING_VEL_Y * BATTLE_DYNAMICS_FPS,
                GaugeIncWhenExhausted = 50,
                Ifc = IfaceCat.Metal,
                TransformIntoSpeciesIdUponDeath = SPECIES_NONE_CH,
                InplacePromptYOffset = (12.0f),
                PseudoKinematicFactor = 1.0f,
            };

            CharacterConfig BLACKTHROWER1_TEST_WITH_VISION = new CharacterConfig {
                IsTestCh = true,
                SpeciesId = SPECIES_BLACKTHROWER1_TEST_WITH_VISION,
                SpeciesName = "BlackThrower1",
                Hp = 40,
                Mp = 300,
                MpRegenPerInterval = 60,
                MpRegenInterval = 80,
                LayDownFramesToRecover = 12,
                GetUpInvincibleFrames = 19,
                GetUpFramesToRecover = 14,
                Speed = 0.6f * BATTLE_DYNAMICS_FPS,
                JumpAccMagY = 4.6f * GRAVITY_Y_MAGNITUDE,
                JumpStartupFrames = 2,
                AccMagX = 0.05f * BATTLE_DYNAMICS_FPS * BATTLE_DYNAMICS_FPS,
                AngYSpeed = StdYAxisAngularSpeedPerRdf * BATTLE_DYNAMICS_FPS,
                VisionOffsetX = (32.0f),
                VisionOffsetY = (10.0f),
                VisionHalfHeight = (96.0f),
                VisionTopRadius = (32.0f),
                VisionBottomRadius = (48.0f),
                HasVisionReaction = true,
                VisionSearchIntervalPow2Minus1U = VISION_SEARCH_INTERVAL_IMMEDIATE_U - 1,
                VisionSearchIntervalPow2Minus1 = VISION_SEARCH_INTERVAL_IMMEDIATE - 1,
                CapsuleRadius = (6.0f), 
                CapsuleHalfHeight = (8.0f),
                ShrinkedCapsuleRadius = (6.0f),
                ShrinkedCapsuleHalfHeight = (8.0f),
                LayDownCapsuleRadius = (6.0f),
                LayDownCapsuleHalfHeight = (4.0f),
                DyingCapsuleRadius = (6.0f),
                DyingCapsuleHalfHeight = (4.0f),
                Hardness = 6,
                ColliderDensity = 15.0f,
                MinFallingVelY = DEFAULT_MIN_FALLING_VEL_Y * BATTLE_DYNAMICS_FPS,
                GaugeIncWhenExhausted = 50,
                Ifc = IfaceCat.Metal,
                TransformIntoSpeciesIdUponDeath = SPECIES_NONE_CH,
                InplacePromptYOffset = (12.0f),
            };

            CharacterConfig HEADQUARTER1 = new CharacterConfig {
                SpeciesId = SPECIES_HEADQUARTER1,
                SpeciesName = "HeadQuarter1",
                Hp = 1000,
                Mp = 0,
                MpRegenPerInterval = 0,
                MpRegenInterval = 0,
                LayDownFramesToRecover = 0,
                GetUpInvincibleFrames = 0,
                GetUpFramesToRecover = 0,
                Speed = 0,
                JumpAccMagY = 0,
                JumpStartupFrames = 0,
                AccMagX = 0,
                AngYSpeed = 0,
                HasVisionReaction = false,
                CapsuleRadius = (24.0f),
                CapsuleHalfHeight = (32.0f),
                ShrinkedCapsuleRadius = (24.0f),
                ShrinkedCapsuleHalfHeight = (32.0f),
                LayDownCapsuleRadius = (24.0f),
                LayDownCapsuleHalfHeight = (32.0f),
                DyingCapsuleRadius = (24.0f),
                DyingCapsuleHalfHeight = (32.0f),
                Hardness = 1000,
                ColliderDensity = 128.0f,
                MinFallingVelY = DEFAULT_MIN_FALLING_VEL_Y * BATTLE_DYNAMICS_FPS,
                GaugeIncWhenExhausted = 128,
                Ifc = IfaceCat.Metal,
                TransformIntoSpeciesIdUponDeath = SPECIES_NONE_CH,
                InplacePromptYOffset = (48.0f),
            };

            CharacterConfig SHIELDGUARD1 = new CharacterConfig {
                SpeciesId = SPECIES_SHIELDGUARD1,
                SpeciesName = "ShieldGuard1",
                Hp = 50,
                Mp = 0,
                MpRegenPerInterval = 0,
                MpRegenInterval = 0,
                LayDownFramesToRecover = 12,
                GetUpInvincibleFrames = 19,
                GetUpFramesToRecover = 14,
                Speed = 0.6f * BATTLE_DYNAMICS_FPS,
                JumpAccMagY = 4.6f * GRAVITY_Y_MAGNITUDE,
                JumpStartupFrames = 2,
                AccMagX = 0.05f * BATTLE_DYNAMICS_FPS * BATTLE_DYNAMICS_FPS,
                AngYSpeed = StdYAxisAngularSpeedPerRdf * BATTLE_DYNAMICS_FPS,
                VisionOffsetX = (32.0f),
                VisionOffsetY = (10.0f),
                VisionHalfHeight = (96.0f),
                VisionTopRadius = (32.0f),
                VisionBottomRadius = (48.0f),
                HasVisionReaction = true,
                VisionSearchIntervalPow2Minus1U = VISION_SEARCH_INTERVAL_IMMEDIATE_U - 1,
                VisionSearchIntervalPow2Minus1 = VISION_SEARCH_INTERVAL_IMMEDIATE - 1,
                CapsuleRadius = (6.0f), // [WARNING] Being too "wide" can make "CrouchIdle1" bouncing on slopes!
                CapsuleHalfHeight = (8.0f),
                ShrinkedCapsuleRadius = (6.0f),
                ShrinkedCapsuleHalfHeight = (8.0f),
                LayDownCapsuleRadius = (6.0f),
                LayDownCapsuleHalfHeight = (4.0f),
                DyingCapsuleRadius = (6.0f),
                DyingCapsuleHalfHeight = (4.0f),
                Hardness = 4,
                ColliderDensity = 10.0f,
                MinFallingVelY = DEFAULT_MIN_FALLING_VEL_Y * BATTLE_DYNAMICS_FPS,
                GaugeIncWhenExhausted = 50,
                Ifc = IfaceCat.Metal,
                TransformIntoSpeciesIdUponDeath = SPECIES_NONE_CH,

                HasDef1 = true,
                DefaultDef1Quota = 5,
                DefaultDef1BrokenFramesToRecover = 50,
                Def1StartupFrames = 3,
                Def1DamageYield = 0.2f,
                Def1DefiesEleWeakness = false,
                Def1DefiesDebuff = false,

                InplacePromptYOffset = (12.0f),
            };

            CharacterConfig BAT1 = new CharacterConfig {
                SpeciesId = SPECIES_BAT1,
                SpeciesName = "Bat1",
                Hp = 9,
                Mp = 0,
                MpRegenPerInterval = 0,
                MpRegenInterval = 0,
                LayDownFramesToRecover = 0,
                GetUpInvincibleFrames = 0,
                GetUpFramesToRecover = 0,
                Speed = 1.0f * BATTLE_DYNAMICS_FPS,
                JumpAccMagY = 0,
                JumpStartupFrames = 0,
                AccMagX = 0.1f * BATTLE_DYNAMICS_FPS * BATTLE_DYNAMICS_FPS,
                AngYSpeed = StdYAxisAngularSpeedPerRdf * BATTLE_DYNAMICS_FPS,
                OmitGravity = true,
                // Always non-solid to other characters; it never dodges ("DodgedFramesInvincible" stays 0).
                OmitSoftPushback = true,
                VisionOffsetX = (8.0f),
                VisionOffsetY = (3.0f),
                VisionHalfHeight = (64.0f),
                VisionTopRadius = (32.0f),
                VisionBottomRadius = (48.0f),
                HasVisionReaction = true,
                VisionSearchIntervalPow2Minus1U = VISION_SEARCH_INTERVAL_IMMEDIATE_U - 1,
                VisionSearchIntervalPow2Minus1 = VISION_SEARCH_INTERVAL_IMMEDIATE - 1,
                CapsuleRadius = (4.0f), 
                CapsuleHalfHeight = (3.0f),
                ShrinkedCapsuleRadius = (4.0f),
                ShrinkedCapsuleHalfHeight = (3.0f),
                LayDownCapsuleRadius = (4.0f),
                LayDownCapsuleHalfHeight = (3.0f),
                DyingCapsuleRadius = (4.0f),
                DyingCapsuleHalfHeight = (3.0f),
                Hardness = 1, // Basically a touch to die species
                ColliderDensity = 12.0f,
                MinFallingVelY = DEFAULT_MIN_FALLING_VEL_Y * BATTLE_DYNAMICS_FPS,
                MaxAscendingVelY = -DEFAULT_MIN_FALLING_VEL_Y * BATTLE_DYNAMICS_FPS,
                AntiGravityWhenIdle = true,
                AntiGravityFramesLingering = 10*BATTLE_DYNAMICS_FPS,
                GaugeIncWhenExhausted = 10,
                Ifc = IfaceCat.Flesh,
                TransformIntoSpeciesIdUponDeath = SPECIES_NONE_CH,

                InplacePromptYOffset = (8.0f),
            };

            // Bat1's stronger sibling. Identical stats except for the three deliberate differences: it never goes
            // anti-gravity (so it must keep moving under its own power instead of hovering when idle), its body is
            // 1.5x Bat1's in every length, and it is unpushable -- "PseudoKinematicFactor" 1.0 makes the physics system
            // treat it as kinematic, so bullets and other characters cannot shove it around. Like Bat1 it always omits
            // soft pushback ("OmitSoftPushback") and never dodges ("DodgedFramesInvincible" stays 0).
            // Vision is left at Bat1's values: it is a detection range, not part of the body.
            CharacterConfig FIRE_BAT1 = new CharacterConfig {
                SpeciesId = SPECIES_FIRE_BAT1,
                SpeciesName = "FireBat1",
                Hp = 9,
                Mp = 0,
                MpRegenPerInterval = 0,
                MpRegenInterval = 0,
                LayDownFramesToRecover = 0,
                GetUpInvincibleFrames = 0,
                GetUpFramesToRecover = 0,
                Speed = 1.0f * BATTLE_DYNAMICS_FPS,
                JumpAccMagY = 0,
                JumpStartupFrames = 0,
                AccMagX = 0.1f * BATTLE_DYNAMICS_FPS * BATTLE_DYNAMICS_FPS,
                AngYSpeed = StdYAxisAngularSpeedPerRdf * BATTLE_DYNAMICS_FPS,
                OmitGravity = true,
                OmitSoftPushback = true,
                VisionOffsetX = (8.0f),
                VisionOffsetY = (3.0f),
                VisionHalfHeight = (64.0f),
                VisionTopRadius = (32.0f),
                VisionBottomRadius = (48.0f),
                HasVisionReaction = true,
                VisionSearchIntervalPow2Minus1U = VISION_SEARCH_INTERVAL_IMMEDIATE_U - 1,
                VisionSearchIntervalPow2Minus1 = VISION_SEARCH_INTERVAL_IMMEDIATE - 1,
                // 1.5x BAT1's 4.0 / 3.0 in every length, all four capsule variants.
                CapsuleRadius = (6.0f),
                CapsuleHalfHeight = (4.5f),
                ShrinkedCapsuleRadius = (6.0f),
                ShrinkedCapsuleHalfHeight = (4.5f),
                LayDownCapsuleRadius = (6.0f),
                LayDownCapsuleHalfHeight = (4.5f),
                DyingCapsuleRadius = (6.0f),
                DyingCapsuleHalfHeight = (4.5f),
                Hardness = 1,
                ColliderDensity = 12.0f,
                MinFallingVelY = DEFAULT_MIN_FALLING_VEL_Y * BATTLE_DYNAMICS_FPS,
                MaxAscendingVelY = -DEFAULT_MIN_FALLING_VEL_Y * BATTLE_DYNAMICS_FPS,
                // Never anti-gravity: no hovering idle, and no lingering window either.
                AntiGravityWhenIdle = false,
                AntiGravityFramesLingering = 0,
                PseudoKinematicFactor = 1.0f,
                GaugeIncWhenExhausted = 10,
                Ifc = IfaceCat.Flesh,
                TransformIntoSpeciesIdUponDeath = SPECIES_NONE_CH,

                InplacePromptYOffset = (8.0f),
            };

            CharacterConfig BAT1_TEST_WITH_VISION = new CharacterConfig {
                IsTestCh = true,
                SpeciesId = SPECIES_BAT1_TEST_WITH_VISION,
                SpeciesName = "Bat1",
                Hp = 9,
                Mp = 0,
                MpRegenPerInterval = 0,
                MpRegenInterval = 0,
                LayDownFramesToRecover = 0,
                GetUpInvincibleFrames = 0,
                GetUpFramesToRecover = 0,
                Speed = 0.9f * BATTLE_DYNAMICS_FPS,
                JumpAccMagY = 0,
                JumpStartupFrames = 0,
                AccMagX = 0.1f * BATTLE_DYNAMICS_FPS * BATTLE_DYNAMICS_FPS,
                AngYSpeed = StdYAxisAngularSpeedPerRdf * BATTLE_DYNAMICS_FPS,
                OmitGravity = true,
                /*
                    [WARNING] The original "large vision" will fail to turnaround upon a "thin wall" right in front of the character, try "Frontend/TestCase38" as an example.
    
                    ```
                    Set a breakpoint at "postStepDeriveNpcVisionReaction/narrowPhaseQuery->CollideShape" when "64 == currRdfId", then step all the way into "ConvexShape/sCollideShapeConvexVsConvex", the current "small vision" will get "0 < point1.GetX()" from "ConvexShape/sCollideShapeConvexVsConvex/pen_depth.GetPenetrationDepthStepEPA" which can pass "postStepDeriveNpcVisionReaction/extractKeyEntitiesInVision/isAlongForwardMv" check for "UDT_TRAP/UDT_OBSTACLE" -- BUT the original "large vision" would get "0 > point1.GetX()" with a big absolute value from "ConvexShape/sCollideShapeConvexVsConvex/pen_depth.GetPenetrationDepthStepEPA" instead, thus failing the same check.  
                    ```
                */
                VisionOffsetX = (8.0f),
                VisionOffsetY = (3.0f),
                VisionHalfHeight = (64.0f),
                VisionTopRadius = (32.0f),
                VisionBottomRadius = (48.0f),
                //VisionOffsetX = (32.0f),
                //VisionOffsetY = (10.0f),
                //VisionHalfHeight = (96.0f),
                //VisionTopRadius = (32.0f),
                //VisionBottomRadius = (48.0f),
                HasVisionReaction = true,
                VisionSearchIntervalPow2Minus1U = VISION_SEARCH_INTERVAL_IMMEDIATE_U - 1,
                VisionSearchIntervalPow2Minus1 = VISION_SEARCH_INTERVAL_IMMEDIATE - 1,
                CapsuleRadius = (4.0f), 
                CapsuleHalfHeight = (3.0f),
                ShrinkedCapsuleRadius = (4.0f),
                ShrinkedCapsuleHalfHeight = (3.0f),
                LayDownCapsuleRadius = (4.0f),
                LayDownCapsuleHalfHeight = (3.0f),
                DyingCapsuleRadius = (4.0f),
                DyingCapsuleHalfHeight = (3.0f),
                Hardness = 1, // Basically a touch to die species
                ColliderDensity = 12.0f,
                MinFallingVelY = DEFAULT_MIN_FALLING_VEL_Y * BATTLE_DYNAMICS_FPS,
                MaxAscendingVelY = -DEFAULT_MIN_FALLING_VEL_Y * BATTLE_DYNAMICS_FPS,
                AntiGravityWhenIdle = true,
                AntiGravityFramesLingering = 10*BATTLE_DYNAMICS_FPS,
                GaugeIncWhenExhausted = 10,
                Ifc = IfaceCat.Flesh,
                TransformIntoSpeciesIdUponDeath = SPECIES_NONE_CH,

                InplacePromptYOffset = (8.0f),
            };

            // Test clone of FireBat1 with a non-zero "DodgedFramesInvincible": pins that "OmitSoftPushback" and the
            // dodge capability are orthogonal -- the body is always non-solid, yet a bullet hit during a slide still
            // grants the dodge frames (FrontendTest/TestCase78).
            CharacterConfig FIRE_BAT1_TEST_WITH_VISION = new CharacterConfig {
                IsTestCh = true,
                SpeciesId = SPECIES_FIRE_BAT1_TEST_WITH_VISION,
                SpeciesName = "FireBat1",
                Hp = 9,
                Mp = 0,
                MpRegenPerInterval = 0,
                MpRegenInterval = 0,
                LayDownFramesToRecover = 0,
                GetUpInvincibleFrames = 0,
                GetUpFramesToRecover = 0,
                Speed = 1.0f * BATTLE_DYNAMICS_FPS,
                JumpAccMagY = 0,
                JumpStartupFrames = 0,
                AccMagX = 0.1f * BATTLE_DYNAMICS_FPS * BATTLE_DYNAMICS_FPS,
                AngYSpeed = StdYAxisAngularSpeedPerRdf * BATTLE_DYNAMICS_FPS,
                OmitGravity = true,
                OmitSoftPushback = true,
                DodgedFramesInvincible = 8,
                VisionOffsetX = (8.0f),
                VisionOffsetY = (3.0f),
                VisionHalfHeight = (64.0f),
                VisionTopRadius = (32.0f),
                VisionBottomRadius = (48.0f),
                HasVisionReaction = true,
                VisionSearchIntervalPow2Minus1U = VISION_SEARCH_INTERVAL_IMMEDIATE_U - 1,
                VisionSearchIntervalPow2Minus1 = VISION_SEARCH_INTERVAL_IMMEDIATE - 1,
                CapsuleRadius = (6.0f),
                CapsuleHalfHeight = (4.5f),
                ShrinkedCapsuleRadius = (6.0f),
                ShrinkedCapsuleHalfHeight = (4.5f),
                LayDownCapsuleRadius = (6.0f),
                LayDownCapsuleHalfHeight = (4.5f),
                DyingCapsuleRadius = (6.0f),
                DyingCapsuleHalfHeight = (4.5f),
                Hardness = 1,
                ColliderDensity = 12.0f,
                MinFallingVelY = DEFAULT_MIN_FALLING_VEL_Y * BATTLE_DYNAMICS_FPS,
                MaxAscendingVelY = -DEFAULT_MIN_FALLING_VEL_Y * BATTLE_DYNAMICS_FPS,
                AntiGravityWhenIdle = false,
                AntiGravityFramesLingering = 0,
                PseudoKinematicFactor = 1.0f,
                GaugeIncWhenExhausted = 10,
                Ifc = IfaceCat.Flesh,
                TransformIntoSpeciesIdUponDeath = SPECIES_NONE_CH,

                InplacePromptYOffset = (8.0f),
            };

            CharacterConfig WOLF1 = new CharacterConfig {
                SpeciesId = SPECIES_WOLF1,
                SpeciesName = "Wolf1",
                Hp = 60,
                LayDownFramesToRecover = 16,
                GetUpInvincibleFrames = 34,
                GetUpFramesToRecover = 30,
                Speed = 2.4f * BATTLE_DYNAMICS_FPS,
                VisionOffsetX = (32.0f),
                VisionOffsetY = (10.0f),
                VisionHalfHeight = (96.0f),
                VisionTopRadius = (32.0f),
                VisionBottomRadius = (48.0f),
                HasVisionReaction = true,
                VisionSearchIntervalPow2Minus1U = VISION_SEARCH_INTERVAL_IMMEDIATE_U - 1,
                VisionSearchIntervalPow2Minus1 = VISION_SEARCH_INTERVAL_IMMEDIATE - 1,
                AccMagX = 0.16f * BATTLE_DYNAMICS_FPS * BATTLE_DYNAMICS_FPS,
                AngYSpeed = StdYAxisAngularSpeedPerRdf * BATTLE_DYNAMICS_FPS,
                JumpAccMagY = 4.9f * GRAVITY_Y_MAGNITUDE,
                JumpStartupFrames = 2,
                CapsuleRadius = (12.0f),
                CapsuleHalfHeight = (8.0f),
                ShrinkedCapsuleRadius = (8.0f),
                ShrinkedCapsuleHalfHeight = (8.0f),
                LayDownCapsuleRadius = (8.0f),
                LayDownCapsuleHalfHeight = (8.0f),
                DyingCapsuleRadius = (8.0f),
                DyingCapsuleHalfHeight = (8.0f),
                Hardness = 4,
                MinFallingVelY = DEFAULT_MIN_FALLING_VEL_Y * BATTLE_DYNAMICS_FPS,
                GaugeIncWhenExhausted = 80,
                Ifc = IfaceCat.Flesh,

                InplacePromptYOffset = (12.0f),
            };

            CharacterConfig WOLVERINE1 = new CharacterConfig {
                SpeciesId = SPECIES_WOLVERINE1,
                SpeciesName = "Wolverine1",
                Hp = 220,
                HpRatioThresholdToGoWild = 0.1f,
                Mp = 500,
                MpRegenPerInterval = 100,
                MpRegenInterval = 60,
                LayDownFramesToRecover = 16,
                GetUpInvincibleFrames = 34,
                GetUpFramesToRecover = 30,
                Speed = 2.5f * BATTLE_DYNAMICS_FPS,
                VisionOffsetX = (24.0f),
                VisionOffsetY = (20.0f),
                VisionHalfHeight = (96.0f),
                // [WARNING] This is a tall character, if "VisionXxxRadius" is not big enough it might fail to see a downslope it's currently standing on.
                VisionTopRadius = (16.0f), 
                VisionBottomRadius = (64.0f),
                HasVisionReaction = true,
                VisionSearchIntervalPow2Minus1U = VISION_SEARCH_INTERVAL_IMMEDIATE_U - 1,
                VisionSearchIntervalPow2Minus1 = VISION_SEARCH_INTERVAL_IMMEDIATE - 1,
                AccMagX = 0.16f * BATTLE_DYNAMICS_FPS * BATTLE_DYNAMICS_FPS,
                AngYSpeed = 0.5f * StdYAxisAngularSpeedPerRdf * BATTLE_DYNAMICS_FPS,
                JumpAccMagY = 5.0f * GRAVITY_Y_MAGNITUDE,
                JumpStartupFrames = 2,
                CapsuleRadius = (12.0f), // [WARNING] Being too "wide" can make "CrouchIdle1" bouncing on slopes!
                CapsuleHalfHeight = (18.0f),
                ShrinkedCapsuleRadius = (12.0f),
                ShrinkedCapsuleHalfHeight = (10.0f),
                LayDownCapsuleRadius = (12.0f),
                LayDownCapsuleHalfHeight = (8.0f),
                DyingCapsuleRadius = (12.0f),
                DyingCapsuleHalfHeight = (8.0f),
                Hardness = 6,
                MinFallingVelY = DEFAULT_MIN_FALLING_VEL_Y * BATTLE_DYNAMICS_FPS,
                GaugeIncWhenExhausted = 80,
                Ifc = IfaceCat.Flesh,
                LoopingChStates = {
                    {(int)CharacterState.Walking, 10},
                },

                /*
                [WARNING]
                - "QuotaIv" never auto-replenishes, see the "default" branch of "BaseBattle::elapse1RdfForIvSlot", hence "Wolverine1Summon1Id" is usable only once per battle.
                - "GaugeRequired" MUST stay > 0, because "BaseBattle::CalcSingleStep" divides the accumulated "gauge_charged" by it when harvesting gauge from exhausting blows.
                */
                SuperAtkGauge = new InventorySlotConfig {
                    StockType = InventorySlotStockType.QuotaIv,
                    Quota = 1,
                    GaugeRequired = 1000000,
                    FramesToRecover = 0,
                },

                PseudoKinematicFactor = 1.0f,
                InplacePromptYOffset = (24.0f),
            };

            CharacterConfig WOLVERINE1_TEST_WITH_VISION = new CharacterConfig {
                IsTestCh = true,
                SpeciesId = SPECIES_WOLVERINE1_TEST_WITH_VISION,
                SpeciesName = "Wolverine1",
                Hp = 220,
                HpRatioThresholdToGoWild = 0.1f,
                LayDownFramesToRecover = 16,
                GetUpInvincibleFrames = 34,
                GetUpFramesToRecover = 30,
                Speed = 2.5f * BATTLE_DYNAMICS_FPS,
                VisionOffsetX = (24.0f),
                VisionOffsetY = (20.0f),
                VisionHalfHeight = (96.0f),
                // [WARNING] This is a tall character, if "VisionXxxRadius" is not big enough it might fail to see a downslope it's currently standing on.
                VisionTopRadius = (16.0f), 
                VisionBottomRadius = (64.0f),
                HasVisionReaction = true,
                VisionSearchIntervalPow2Minus1U = VISION_SEARCH_INTERVAL_IMMEDIATE_U - 1,
                VisionSearchIntervalPow2Minus1 = VISION_SEARCH_INTERVAL_IMMEDIATE - 1,
                AccMagX = 0.16f * BATTLE_DYNAMICS_FPS * BATTLE_DYNAMICS_FPS,
                AngYSpeed = 0.5f * StdYAxisAngularSpeedPerRdf * BATTLE_DYNAMICS_FPS,
                JumpAccMagY = 5.0f * GRAVITY_Y_MAGNITUDE,
                JumpStartupFrames = 2,
                CapsuleRadius = (12.0f), // [WARNING] Being too "wide" can make "CrouchIdle1" bouncing on slopes!
                CapsuleHalfHeight = (18.0f),
                ShrinkedCapsuleRadius = (12.0f),
                ShrinkedCapsuleHalfHeight = (10.0f),
                LayDownCapsuleRadius = (12.0f),
                LayDownCapsuleHalfHeight = (8.0f),
                DyingCapsuleRadius = (12.0f),
                DyingCapsuleHalfHeight = (8.0f),
                Hardness = 6,
                MinFallingVelY = DEFAULT_MIN_FALLING_VEL_Y * BATTLE_DYNAMICS_FPS,
                GaugeIncWhenExhausted = 80,
                Ifc = IfaceCat.Flesh,
                LoopingChStates = {
                    {(int)CharacterState.Walking, 10},
                },

                InplacePromptYOffset = (24.0f),
            };

            CharacterConfig BLACKSABER2 = new CharacterConfig {
                SpeciesId = SPECIES_BLACKSABER2,
                SpeciesName = "BlackSaber2",
                Hp = 60,
                LayDownFramesToRecover = 12,
                GetUpInvincibleFrames = 19,
                GetUpFramesToRecover = 14,
                Speed = 1.1f * BATTLE_DYNAMICS_FPS,
                JumpAccMagY = 4.9f * GRAVITY_Y_MAGNITUDE,
                JumpStartupFrames = 2,
                AccMagX = 0.08f * BATTLE_DYNAMICS_FPS * BATTLE_DYNAMICS_FPS,
                AngYSpeed = StdYAxisAngularSpeedPerRdf * BATTLE_DYNAMICS_FPS,
                VisionOffsetX = (24.0f),
                VisionOffsetY = (10.0f),
                VisionHalfHeight = (96.0f),
                VisionTopRadius = (32.0f),
                VisionBottomRadius = (48.0f),
                HasVisionReaction = true,
                VisionSearchIntervalPow2Minus1U = VISION_SEARCH_INTERVAL_IMMEDIATE_U - 1,
                VisionSearchIntervalPow2Minus1 = VISION_SEARCH_INTERVAL_IMMEDIATE - 1,
                CapsuleRadius = (6.0f), 
                CapsuleHalfHeight = (8.0f),
                ShrinkedCapsuleRadius = (6.0f),
                ShrinkedCapsuleHalfHeight = (8.0f),
                LayDownCapsuleRadius = (6.0f),
                LayDownCapsuleHalfHeight = (4.0f),
                DyingCapsuleRadius = (6.0f),
                DyingCapsuleHalfHeight = (4.0f),
                Hardness = 6,
                MinFallingVelY = DEFAULT_MIN_FALLING_VEL_Y * BATTLE_DYNAMICS_FPS,
                GaugeIncWhenExhausted = 80,
                Ifc = IfaceCat.Metal,
                TransformIntoSpeciesIdUponDeath = SPECIES_NONE_CH,

                InplacePromptYOffset = (12.0f),
            };

            CharacterConfig BLACKSHOOTER2 = new CharacterConfig {
                SpeciesId = SPECIES_BLACKSHOOTER2,
                SpeciesName = "BlackShooter2",
                Hp = 30,
                Mp = 300,
                MpRegenPerInterval = 60,
                MpRegenInterval = 70,
                LayDownFramesToRecover = 12,
                GetUpInvincibleFrames = 19,
                GetUpFramesToRecover = 14,
                Speed = 0.6f * BATTLE_DYNAMICS_FPS,
                JumpAccMagY = 4.6f * GRAVITY_Y_MAGNITUDE,
                JumpStartupFrames = 2,
                AccMagX = 0.05f * BATTLE_DYNAMICS_FPS * BATTLE_DYNAMICS_FPS,
                AngYSpeed = StdYAxisAngularSpeedPerRdf * BATTLE_DYNAMICS_FPS,
                VisionOffsetX = (64.0f),
                VisionOffsetY = (10.0f),
                VisionHalfHeight = (144.0f),
                VisionTopRadius = (32.0f),
                VisionBottomRadius = (48.0f),
                HasVisionReaction = true,
                VisionSearchIntervalPow2Minus1U = VISION_SEARCH_INTERVAL_IMMEDIATE_U - 1,
                VisionSearchIntervalPow2Minus1 = VISION_SEARCH_INTERVAL_IMMEDIATE - 1,
                CapsuleRadius = (6.0f), 
                CapsuleHalfHeight = (8.0f),
                ShrinkedCapsuleRadius = (6.0f),
                ShrinkedCapsuleHalfHeight = (8.0f),
                LayDownCapsuleRadius = (6.0f),
                LayDownCapsuleHalfHeight = (4.0f),
                DyingCapsuleRadius = (6.0f),
                DyingCapsuleHalfHeight = (4.0f),
                Hardness = 6,
                ColliderDensity = 10.0f,
                MinFallingVelY = DEFAULT_MIN_FALLING_VEL_Y * BATTLE_DYNAMICS_FPS,
                GaugeIncWhenExhausted = 90,
                Ifc = IfaceCat.Metal,
                TransformIntoSpeciesIdUponDeath = SPECIES_NONE_CH,

                InplacePromptYOffset = (12.0f),
            };

            /*
            [DefenseTower1] A stationary emitter, cloned field-for-field from "BLACKSHOOTER2" so the vision pass
            and the homing beam start from proven numbers. Its post-step aim is its own: from the raised emitter to
            the target's capsule centre, without BlackShooter2's +/-45-degree clamp.

            "AimingRayAtTarget" stays at its default "false" in this base table; "PbCharactersOverride" enables
            the shipped tower's vision-guided ray alongside its skill binding. Its start uses the missile's
            configured hitbox offset and its direction follows the "aiming_q" clamp from "BlackShooter2NpcReaction".
            "JumpAccMagY" is zeroed: the tower holds its ground, so no jump cue (its own or an inherited one) may
            lift it, and "chCanJumpWithInertia" also turns off the inherited movement-blocker jump.
            */
            CharacterConfig DEFENSE_TOWER1 = new CharacterConfig {
                SpeciesId = SPECIES_DEFENSE_TOWER_1,
                SpeciesName = "DefenseTower1",
                Hp = 30,
                Mp = 300,
                MpRegenPerInterval = 60,
                MpRegenInterval = 70,
                LayDownFramesToRecover = 12,
                GetUpInvincibleFrames = 19,
                GetUpFramesToRecover = 14,
                Speed = 0.6f * BATTLE_DYNAMICS_FPS,
                JumpAccMagY = 0,
                JumpStartupFrames = 2,
                AccMagX = 0.05f * BATTLE_DYNAMICS_FPS * BATTLE_DYNAMICS_FPS,
                AngYSpeed = StdYAxisAngularSpeedPerRdf * BATTLE_DYNAMICS_FPS,
                VisionOffsetX = (64.0f),
                VisionOffsetY = (10.0f),
                VisionHalfHeight = (144.0f),
                VisionTopRadius = (32.0f),
                VisionBottomRadius = (48.0f),
                HasVisionReaction = true,
                VisionSearchIntervalPow2Minus1U = VISION_SEARCH_INTERVAL_IMMEDIATE_U - 1,
                VisionSearchIntervalPow2Minus1 = VISION_SEARCH_INTERVAL_IMMEDIATE - 1,
                CapsuleRadius = (6.0f), 
                CapsuleHalfHeight = (8.0f),
                ShrinkedCapsuleRadius = (6.0f),
                ShrinkedCapsuleHalfHeight = (8.0f),
                LayDownCapsuleRadius = (6.0f),
                LayDownCapsuleHalfHeight = (4.0f),
                DyingCapsuleRadius = (6.0f),
                DyingCapsuleHalfHeight = (4.0f),
                Hardness = 6,
                ColliderDensity = 10.0f,
                MinFallingVelY = DEFAULT_MIN_FALLING_VEL_Y * BATTLE_DYNAMICS_FPS,
                GaugeIncWhenExhausted = 90,
                Ifc = IfaceCat.Metal,
                TransformIntoSpeciesIdUponDeath = SPECIES_NONE_CH,

                InplacePromptYOffset = (12.0f),
            };

            CharacterConfig PARIS_POLICE_CHIEF = new CharacterConfig {
                SpeciesId = SPECIES_PARIS_POLICE_CHIEF,
                SpeciesName = "ParisPoliceChief",
                Hp = 1,
                Mp = 0,
                MpRegenPerInterval = 0,
                MpRegenInterval = 0,
                LayDownFramesToRecover = 0,
                GetUpInvincibleFrames = 0,
                GetUpFramesToRecover = 0,
                Speed = 0f * BATTLE_DYNAMICS_FPS,
                JumpAccMagY = 0,
                JumpStartupFrames = 0,
                AccMagX = 0.0f * BATTLE_DYNAMICS_FPS * BATTLE_DYNAMICS_FPS,
                AngYSpeed = StdYAxisAngularSpeedPerRdf * BATTLE_DYNAMICS_FPS,
                OmitGravity = true,
                CapsuleRadius = (4.0f), 
                CapsuleHalfHeight = (3.0f),
                ShrinkedCapsuleRadius = (4.0f),
                ShrinkedCapsuleHalfHeight = (3.0f),
                LayDownCapsuleRadius = (4.0f),
                LayDownCapsuleHalfHeight = (3.0f),
                DyingCapsuleRadius = (4.0f),
                DyingCapsuleHalfHeight = (3.0f),
                Hardness = 1, // Basically a touch to die species
                ColliderDensity = 12.0f,
                MinFallingVelY = DEFAULT_MIN_FALLING_VEL_Y * BATTLE_DYNAMICS_FPS,
                MaxAscendingVelY = -DEFAULT_MIN_FALLING_VEL_Y * BATTLE_DYNAMICS_FPS,
                Ifc = IfaceCat.Flesh,
                TransformIntoSpeciesIdUponDeath = SPECIES_NONE_CH,

                InplacePromptYOffset = (12.0f),
            };

            CharacterConfig POLICEMAN1 = new CharacterConfig {
                SpeciesId = SPECIES_POLICEMAN1,
                SpeciesName = "Policeman1",
                Hp = 150,
                LayDownFramesToRecover = 16,
                GetUpInvincibleFrames = 34,
                GetUpFramesToRecover = 30,
                Speed = 2.0f * BATTLE_DYNAMICS_FPS,
                AccMagX = 0.13f * BATTLE_DYNAMICS_FPS * BATTLE_DYNAMICS_FPS,
                AngYSpeed = StdYAxisAngularSpeedPerRdf * BATTLE_DYNAMICS_FPS,
                CapsuleRadius = (8.0f),
                CapsuleHalfHeight = (16.0f),
                ShrinkedCapsuleRadius = (8.0f),
                ShrinkedCapsuleHalfHeight = (10.0f),
                LayDownCapsuleRadius = (8.0f),
                LayDownCapsuleHalfHeight = (8.0f),
                DyingCapsuleRadius = (8.0f),
                DyingCapsuleHalfHeight = (8.0f),
                Hardness = 5,
                MinFallingVelY = DEFAULT_MIN_FALLING_VEL_Y * BATTLE_DYNAMICS_FPS,
                Atk1UsesMagazine = true,
                Atk1Magazine = new InventorySlotConfig {
                    StockType = InventorySlotStockType.TimedMagazineIv,
                    Quota = 16,
                    FramesToRecover = 25,
                    BadgeName = "Pistol"
                },
                GaugeIncWhenExhausted = 80,
                Ifc = IfaceCat.Flesh,
                VisionOffsetX = (64.0f),
                VisionOffsetY = (10.0f),
                VisionHalfHeight = (144.0f),
                VisionTopRadius = (32.0f),
                VisionBottomRadius = (48.0f),
                HasVisionReaction = true,
                VisionSearchIntervalPow2Minus1U = VISION_SEARCH_INTERVAL_IMMEDIATE_U - 1,
                VisionSearchIntervalPow2Minus1 = VISION_SEARCH_INTERVAL_IMMEDIATE - 1,

                InplacePromptYOffset = (22.0f),
            };

            CharacterConfig POLICEMAN2 = new CharacterConfig {
                SpeciesId = SPECIES_POLICEMAN2,
                SpeciesName = "Policeman2",
                Hp = 180,
                LayDownFramesToRecover = 16,
                GetUpInvincibleFrames = 34,
                GetUpFramesToRecover = 30,
                Speed = 1.8f * BATTLE_DYNAMICS_FPS,
                AccMagX = 0.13f * BATTLE_DYNAMICS_FPS * BATTLE_DYNAMICS_FPS,
                AngYSpeed = StdYAxisAngularSpeedPerRdf * BATTLE_DYNAMICS_FPS,
                CapsuleRadius = (8.0f),
                CapsuleHalfHeight = (16.0f),
                ShrinkedCapsuleRadius = (8.0f),
                ShrinkedCapsuleHalfHeight = (10.0f),
                LayDownCapsuleRadius = (8.0f),
                LayDownCapsuleHalfHeight = (8.0f),
                DyingCapsuleRadius = (8.0f),
                DyingCapsuleHalfHeight = (8.0f),
                Hardness = 5,
                MinFallingVelY = DEFAULT_MIN_FALLING_VEL_Y * BATTLE_DYNAMICS_FPS,
                Atk1UsesMagazine = true,
                Atk1Magazine = new InventorySlotConfig {
                    StockType = InventorySlotStockType.TimedMagazineIv,
                    Quota = 16,
                    FramesToRecover = 25,
                    BadgeName = "Pistol"
                },
                GaugeIncWhenExhausted = 80,
                Ifc = IfaceCat.Flesh,

                InplacePromptYOffset = (22.0f),
            };

            CharacterConfig POLICEWOMAN1 = new CharacterConfig {
                SpeciesId = SPECIES_POLICEWOMAN1,
                SpeciesName = "Policewoman1",
                Hp = 150,
                LayDownFramesToRecover = 16,
                GetUpInvincibleFrames = 34,
                GetUpFramesToRecover = 30,
                Speed = 1.8f * BATTLE_DYNAMICS_FPS,
                AccMagX = 0.13f * BATTLE_DYNAMICS_FPS * BATTLE_DYNAMICS_FPS,
                AngYSpeed = StdYAxisAngularSpeedPerRdf * BATTLE_DYNAMICS_FPS,
                CapsuleRadius = (8.0f),
                CapsuleHalfHeight = (16.0f),
                ShrinkedCapsuleRadius = (8.0f),
                ShrinkedCapsuleHalfHeight = (10.0f),
                LayDownCapsuleRadius = (8.0f),
                LayDownCapsuleHalfHeight = (8.0f),
                DyingCapsuleRadius = (8.0f),
                DyingCapsuleHalfHeight = (8.0f),
                Hardness = 5,
                MinFallingVelY = DEFAULT_MIN_FALLING_VEL_Y * BATTLE_DYNAMICS_FPS,
                Atk1UsesMagazine = true,
                Atk1Magazine = new InventorySlotConfig {
                    StockType = InventorySlotStockType.TimedMagazineIv,
                    Quota = 20,
                    FramesToRecover = 25,
                    BadgeName = "Pistol"
                },
                GaugeIncWhenExhausted = 80,
                Ifc = IfaceCat.Flesh,

                InplacePromptYOffset = (22.0f),
            };

            /*
            [DEMONFIRESLIME] The submerged canal boss: one capsule, four ground attacks chained by cancel transit
            (cleave -> smash -> fire breath -> cast spell), and no jump. All four skills and the "Atk1".."Atk4" tags
            live in "PbSkills"/"PbSkillsOverride" and "DemonFireSlime.aseprite" respectively.
            */
            CharacterConfig DEMONFIRESLIME = new CharacterConfig {
                SpeciesId = SPECIES_DEMONFIRESLIME,
                SpeciesName = "DemonFireSlime",
                Hp = 720,
                Mp = 100,
                MpRegenPerInterval = 0,
                MpRegenInterval = 60,
                LayDownFramesToRecover = 24,
                GetUpInvincibleFrames = 34,
                GetUpFramesToRecover = 30,
                Speed = 1.0f * BATTLE_DYNAMICS_FPS,
                AccMagX = 0.10f * BATTLE_DYNAMICS_FPS * BATTLE_DYNAMICS_FPS,
                AngYSpeed = 0.35f * StdYAxisAngularSpeedPerRdf * BATTLE_DYNAMICS_FPS,
                JumpAccMagY = 0.0f,
                JumpStartupFrames = 2,
                OnWallEnabled = false,
                CrouchingEnabled = false,
                CrouchingAtkEnabled = false,
                VisionOffsetX = (48.0f),
                VisionOffsetY = (16.0f),
                VisionHalfHeight = (160.0f),
                VisionTopRadius = (32.0f),
                VisionBottomRadius = (64.0f),
                HasVisionReaction = true,
                VisionSearchIntervalPow2Minus1U = VISION_SEARCH_INTERVAL_IMMEDIATE_U - 1,
                VisionSearchIntervalPow2Minus1 = VISION_SEARCH_INTERVAL_IMMEDIATE - 1,
                CapsuleRadius = (24.0f),
                CapsuleHalfHeight = (42.0f),
                ShrinkedCapsuleRadius = (24.0f),
                ShrinkedCapsuleHalfHeight = (30.0f),
                LayDownCapsuleRadius = (24.0f),
                LayDownCapsuleHalfHeight = (24.0f),
                DyingCapsuleRadius = (24.0f),
                DyingCapsuleHalfHeight = (24.0f),
                DimmedCapsuleRadius = (24.0f),
                DimmedCapsuleHalfHeight = (24.0f),
                Hardness = 8,
                ColliderDensity = 24.0f,
                MinFallingVelY = DEFAULT_MIN_FALLING_VEL_Y * BATTLE_DYNAMICS_FPS,
                GaugeIncWhenExhausted = 80,
                Ifc = IfaceCat.Flesh,
                PseudoKinematicFactor = 0.8f,
                TransformIntoSpeciesIdUponDeath = SPECIES_NONE_CH,
                InplacePromptYOffset = (48.0f),
            };

            /*
            [IRONCLAD_CRAB] First stationary multipart prototype. The pixel-space values below are divided by 32 in
            "PbCharactersOverride.rectifyByPPU()", matching the 192x144 "IroncladCrab.aseprite" placeholder.
            One "JPH::Character" owns a static compound: the central carapace capsule is a shield, the exposed eyes/mouth
            box is the only hurtbox, two pincer boxes are shields, and two leg-cluster boxes are terrain-only supports.
            There is no articulated part animation yet; "IroncladCrabNpcReaction" is intentionally a stationary no-op.
            HP/timing numbers are provisional scaffold values.
            */
            CharacterConfig IRONCLAD_CRAB = new CharacterConfig {
                SpeciesId = SPECIES_IRONCLAD_CRAB,
                SpeciesName = "IroncladCrab",
                Hp = 600,
                Mp = 100,
                MpRegenPerInterval = 0,
                MpRegenInterval = 60,
                LayDownFramesToRecover = 24,
                GetUpInvincibleFrames = 34,
                GetUpFramesToRecover = 30,
                Speed = 0.0f,
                AccMagX = 0.0f,
                AngYSpeed = 0.35f * StdYAxisAngularSpeedPerRdf * BATTLE_DYNAMICS_FPS,
                JumpAccMagY = 0.0f,
                JumpStartupFrames = 2,
                OnWallEnabled = false,
                CrouchingEnabled = false,
                CrouchingAtkEnabled = false,
                VisionOffsetX = (120.0f),
                VisionOffsetY = (36.0f),
                VisionHalfHeight = (96.0f),
                VisionTopRadius = (64.0f),
                VisionBottomRadius = (72.0f),
                HasVisionReaction = true,
                VisionSearchIntervalPow2Minus1U = VISION_SEARCH_INTERVAL_IMMEDIATE_U - 1,
                VisionSearchIntervalPow2Minus1 = VISION_SEARCH_INTERVAL_IMMEDIATE - 1,
                CapsuleRadius = (44.0f),
                CapsuleHalfHeight = (18.0f),
                ShrinkedCapsuleRadius = (44.0f),
                ShrinkedCapsuleHalfHeight = (18.0f),
                LayDownCapsuleRadius = (44.0f),
                LayDownCapsuleHalfHeight = (18.0f),
                DyingCapsuleRadius = (44.0f),
                DyingCapsuleHalfHeight = (18.0f),
                DimmedCapsuleRadius = (44.0f),
                DimmedCapsuleHalfHeight = (18.0f),
                CoreCapsuleOffsetY = (62.0f),
                Hardness = 8,
                ColliderDensity = 24.0f,
                MinFallingVelY = DEFAULT_MIN_FALLING_VEL_Y * BATTLE_DYNAMICS_FPS,
                GaugeIncWhenExhausted = 80,
                Ifc = IfaceCat.Rock,
                PseudoKinematicFactor = 1.0f,
                TransformIntoSpeciesIdUponDeath = SPECIES_NONE_CH,
                InplacePromptYOffset = (64.0f),
                LoopingChStates = {
                    {(int)CharacterState.Idle1, 0},
                },
                Parts = {
                    // idx 0: a required core capsule, but a shield rather than a damage conduit.
                    new CharacterPartConfig {
                        PartIdx = 0, Kind = CharacterPartKind.CpkShield, Part = CharacterPart.CpartBody, IsCoreCapsule = true,
                        DamageYieldPct = 0, BaseQW = 1.0f,
                    },
                    // idx 1: the only hurtbox, protruding ahead of both pincers and the carapace.
                    new CharacterPartConfig {
                        PartIdx = 1, Kind = CharacterPartKind.CpkHurtbox, Part = CharacterPart.CpartHead,
                        BoxHalfSizeX = (14.0f), BoxHalfSizeY = (7.0f),
                        JointOffsetX = (64.0f), JointOffsetY = (59.0f),
                        DamageYieldPct = 100, BaseQW = 1.0f,
                    },
                    // idx 2: upper pincer shield.
                    new CharacterPartConfig {
                        PartIdx = 2, Kind = CharacterPartKind.CpkShield, Part = CharacterPart.CpartArm,
                        BoxHalfSizeX = (24.0f), BoxHalfSizeY = (16.0f),
                        JointOffsetX = (38.0f), JointOffsetY = (82.0f),
                        DamageYieldPct = 0, BaseQW = 1.0f,
                        ServesAsGroundOrWall = GroundWallServing.Never,
                    },
                    // idx 3: lower pincer shield.
                    new CharacterPartConfig {
                        PartIdx = 3, Kind = CharacterPartKind.CpkShield, Part = CharacterPart.CpartArm,
                        BoxHalfSizeX = (24.0f), BoxHalfSizeY = (16.0f),
                        JointOffsetX = (38.0f), JointOffsetY = (36.0f),
                        DamageYieldPct = 0, BaseQW = 1.0f,
                        ServesAsGroundOrWall = GroundWallServing.Never,
                    },
                    // idx 4/5: the planted leg clusters, terrain-only so they support the crab but never stop players/bullets.
                    new CharacterPartConfig {
                        PartIdx = 4, Kind = CharacterPartKind.CpkTerrainOnly, Part = CharacterPart.CpartLeg,
                        BoxHalfSizeX = (24.0f), BoxHalfSizeY = (16.0f),
                        JointOffsetX = (-32.0f), JointOffsetY = (16.0f),
                        DamageYieldPct = 0, BaseQW = 1.0f,
                    },
                    new CharacterPartConfig {
                        PartIdx = 5, Kind = CharacterPartKind.CpkTerrainOnly, Part = CharacterPart.CpartLeg,
                        BoxHalfSizeX = (24.0f), BoxHalfSizeY = (16.0f),
                        JointOffsetX = (24.0f), JointOffsetY = (16.0f),
                        DamageYieldPct = 0, BaseQW = 1.0f,
                    },
                },
            };

            /*
            [GOLEM] The first multipart character. One "JPH::Character" whose shape is a "MutableCompoundShape":
            sub-shape 0 is the movement capsule (the "Body" hurtbox, 80% damage yield) and sub-shapes 1..5 are the
            head, two shield arms and two terrain-only legs. "PartIdx" MUST equal the sub-shape index.

            Numbers are calibrated from "frontend6/Assets/Resources_moved/JoltChPrefabs/Golem.aseprite" at
            1.4 px per world unit (i.e. 240 world units tall == 4x Wolverine1, which is the smallest scale at which
            the measured crotch (29 units wide x 71 tall) still lets a 24x60 player capsule walk through).
            The sprite is currently ONE baked layer, so the parts are static for now -- "PoseClips" stay empty.
            */
            CharacterConfig GOLEM = new CharacterConfig {
                SpeciesId = SPECIES_GOLEM,
                SpeciesName = "Golem",
                Hp = 900,
                Mp = 100,
                MpRegenPerInterval = 0,
                MpRegenInterval = 60,
                LayDownFramesToRecover = 24,
                GetUpInvincibleFrames = 34,
                GetUpFramesToRecover = 30,
                Speed = 1.2f * BATTLE_DYNAMICS_FPS,
                AccMagX = 0.08f * BATTLE_DYNAMICS_FPS * BATTLE_DYNAMICS_FPS,
                AngYSpeed = 0.35f * StdYAxisAngularSpeedPerRdf * BATTLE_DYNAMICS_FPS,
                JumpAccMagY = 0.0f,
                JumpStartupFrames = 2,
                OnWallEnabled = false,
                CrouchingEnabled = false,
                CrouchingAtkEnabled = false,

                // [Movement AI] Vision-only for now: the reaction is "GolemNpcReaction" (registered in
                // "globalNpcReactionMap", see "joltc_api.cpp"), and there is intentionally NO "InitSkillTransit"
                // entry until the Golem gets an attack skill.
                //
                // [GOLEM] The frustum's rear edge sits ~122 px IN FRONT of the centre, keeping its own footprint blind;
                // see "PbCharactersOverride.cs", which must stay in sync (the CppTests' pb is built from this block).
                VisionOffsetX = (240.0f),
                VisionOffsetY = (40.0f),
                VisionHalfHeight = (110.0f),
                VisionTopRadius = (160.0f),
                VisionBottomRadius = (200.0f),
                HasVisionReaction = true,
                VisionSearchIntervalPow2Minus1U = VISION_SEARCH_INTERVAL_IMMEDIATE_U - 1,
                VisionSearchIntervalPow2Minus1 = VISION_SEARCH_INTERVAL_IMMEDIATE - 1,

                // Total 2 * (40 + 30) = 140 units; lifted by "CoreCapsuleOffsetY" so "chd.y" stays the feet.
                CapsuleRadius = (40.0f),
                CapsuleHalfHeight = (30.0f),
                ShrinkedCapsuleRadius = (40.0f),
                ShrinkedCapsuleHalfHeight = (30.0f),
                LayDownCapsuleRadius = (40.0f),
                LayDownCapsuleHalfHeight = (30.0f),
                DyingCapsuleRadius = (40.0f),
                DyingCapsuleHalfHeight = (30.0f),
                DimmedCapsuleRadius = (40.0f),
                DimmedCapsuleHalfHeight = (30.0f),
                CoreCapsuleOffsetY = (148.0f),

                Hardness = 12,
                Ifc = IfaceCat.Rock,
                MinFallingVelY = DEFAULT_MIN_FALLING_VEL_Y * BATTLE_DYNAMICS_FPS,
                GaugeIncWhenExhausted = 80,
                PseudoKinematicFactor = 1.0f,
                InplacePromptYOffset = (80.0f),

                Parts = {
                    // idx 0: the movement capsule == the "Body" hurtbox
                    new CharacterPartConfig {
                        PartIdx = 0, Kind = CharacterPartKind.CpkHurtbox, Part = CharacterPart.CpartBody, IsCoreCapsule = true,
                        DamageYieldPct = 80, BaseQW = 1.0f,
                    },
                    // idx 1: head, full damage
                    new CharacterPartConfig {
                        PartIdx = 1, Kind = CharacterPartKind.CpkHurtbox, Part = CharacterPart.CpartHead,
                        BoxHalfSizeX = (18.0f), BoxHalfSizeY = (14.0f),
                        JointOffsetY = (220.0f),
                        DamageYieldPct = 100, BaseQW = 1.0f,
                    },
                    // idx 2: front fist arm (only the front arm is configured; the back shield arm was removed)
                    new CharacterPartConfig {
                        PartIdx = 2, Kind = CharacterPartKind.CpkShield, Part = CharacterPart.CpartArm,
                        BoxHalfSizeX = (14.0f), BoxHalfSizeY = (24.0f),
                        JointOffsetX = (82.0f), JointOffsetY = (125.0f),
                        DamageYieldPct = 0, BaseQW = 1.0f,
                        ServesAsGroundOrWall = GroundWallServing.Never,
                    },
                    // idx 3/4: legs, terrain-only, inner faces leave a 28-unit tunnel
                    new CharacterPartConfig {
                        PartIdx = 3, Kind = CharacterPartKind.CpkTerrainOnly, Part = CharacterPart.CpartLeg,
                        BoxHalfSizeX = (33.0f), BoxHalfSizeY = (36.0f),
                        JointOffsetX = (-47.0f), JointOffsetY = (36.0f),
                        DamageYieldPct = 0, GaitMaxXOffset = (8.0f), BaseQW = 1.0f,
                    },
                    new CharacterPartConfig {
                        PartIdx = 4, Kind = CharacterPartKind.CpkTerrainOnly, Part = CharacterPart.CpartLeg,
                        BoxHalfSizeX = (33.0f), BoxHalfSizeY = (36.0f),
                        JointOffsetX = (47.0f), JointOffsetY = (36.0f),
                        DamageYieldPct = 0, GaitMaxXOffset = (8.0f), BaseQW = 1.0f,
                    },
                },
            };

            CharacterConfig RED_RIDINGHOOD = new CharacterConfig {
                SpeciesId = SPECIES_RED_RIDINGHOOD,
                SpeciesName = "RedRidinghood",
                Hp = 150,
                LayDownFramesToRecover = 16,
                GetUpInvincibleFrames = 34,
                GetUpFramesToRecover = 30,
                Speed = 2.3f * BATTLE_DYNAMICS_FPS,
                JumpAccMagY = 4.4f * GRAVITY_Y_MAGNITUDE,
                JumpStartupFrames = 3,
                AccMagX = 0.13f * BATTLE_DYNAMICS_FPS * BATTLE_DYNAMICS_FPS,
                AngYSpeed = StdYAxisAngularSpeedPerRdf * BATTLE_DYNAMICS_FPS,
                OnWallEnabled = false,
                CrouchingEnabled = false,
                CrouchingAtkEnabled = false,
                WallJumpFramesToRecover = 8,
                WallJumpAccMagX = 0.25f * BATTLE_DYNAMICS_FPS * BATTLE_DYNAMICS_FPS,
                WallJumpAccMagY = 1.5f * GRAVITY_Y_MAGNITUDE,
                WallSlideVelY = (-1) * BATTLE_DYNAMICS_FPS,
                WallAngYSpeed = OnWallYAxisAngularSpeedPerRdf * BATTLE_DYNAMICS_FPS,
                WallJumpFreeSpeed = 3.0f * BATTLE_DYNAMICS_FPS,

                CapsuleRadius = (8.0f), // [WARNING] Being too "wide" can make "CrouchIdle1" bouncing on slopes!
                CapsuleHalfHeight = (16.0f),
                ShrinkedCapsuleRadius = (8.0f),
                ShrinkedCapsuleHalfHeight = (10.0f),
                LayDownCapsuleRadius = (8.0f),
                LayDownCapsuleHalfHeight = (8.0f),
                DyingCapsuleRadius = (8.0f),
                DyingCapsuleHalfHeight = (8.0f),
                Hardness = 5,
                MinFallingVelY = DEFAULT_MIN_FALLING_VEL_Y * BATTLE_DYNAMICS_FPS,
                Atk1UsesMagazine = true,
                Atk1Magazine = new InventorySlotConfig {
                    StockType = InventorySlotStockType.TimedMagazineIv,
                    Quota = 15,
                    FramesToRecover = 25,
                    BadgeName = "Pistol"
                },
                SuperAtkGauge = new InventorySlotConfig {
                    StockType = InventorySlotStockType.GaugedMagazineIv,
                    Quota = 5,
                    GaugeRequired = 120,
                    FramesToRecover = 60,
                },
                GaugeIncWhenExhausted = 80,
                HasBtnBCharging = false,
                Ifc = IfaceCat.Flesh,
                TransformIntoSpeciesIdUponDeath = SPECIES_NONE_CH,
                InplacePromptYOffset = (28.0f),
                LoopingChStates = {
                    {(int)CharacterState.Walking, 15},
                },

                AirJumpSkillId = PbPrimitives.DefaultAirJumpSkillId,
            };

            /*
            [Commented out 2027-01-02 per request — new character from the character/bullet backlog session.]
            // [CB-05/CB-19] SalamandarWitch: the elemental witch pilot. Baseline numbers cloned from
            // BlackSaber1 (small humanoid), capsule slightly taller for the ~47px sprite, Flesh iface.
            CharacterConfig SALAMANDARWITCH = new CharacterConfig {
                SpeciesId = SPECIES_SALAMANDARWITCH,
                SpeciesName = "SalamandarWitch",
                Hp = 40,
                Mp = 300,
                LayDownFramesToRecover = 12,
                GetUpInvincibleFrames = 19,
                GetUpFramesToRecover = 14,
                Speed = 0.55f * BATTLE_DYNAMICS_FPS,
                JumpAccMagY = 4.6f * GRAVITY_Y_MAGNITUDE,
                JumpStartupFrames = 2,
                AccMagX = 0.05f * BATTLE_DYNAMICS_FPS * BATTLE_DYNAMICS_FPS,
                AngYSpeed = StdYAxisAngularSpeedPerRdf * BATTLE_DYNAMICS_FPS,
                VisionOffsetX = (16.0f),
                VisionOffsetY = (10.0f),
                VisionHalfHeight = (96.0f),
                VisionTopRadius = (32.0f),
                VisionBottomRadius = (48.0f),
                HasVisionReaction = true,
                VisionSearchIntervalPow2Minus1U = VISION_SEARCH_INTERVAL_IMMEDIATE_U - 1,
                VisionSearchIntervalPow2Minus1 = VISION_SEARCH_INTERVAL_IMMEDIATE - 1,
                CapsuleRadius = (6.0f),
                CapsuleHalfHeight = (9.0f),
                ShrinkedCapsuleRadius = (6.0f),
                ShrinkedCapsuleHalfHeight = (9.0f),
                LayDownCapsuleRadius = (6.0f),
                LayDownCapsuleHalfHeight = (4.0f),
                DyingCapsuleRadius = (6.0f),
                DyingCapsuleHalfHeight = (4.0f),
                Hardness = 6,
                MinFallingVelY = DEFAULT_MIN_FALLING_VEL_Y * BATTLE_DYNAMICS_FPS,
                GaugeIncWhenExhausted = 50,
                Ifc = IfaceCat.Flesh,
                TransformIntoSpeciesIdUponDeath = SPECIES_NONE_CH,
                InplacePromptYOffset = (14.0f),
            };
            */

            // BLADEGIRL
            BLADEGIRL.EncodedPatternSkillTreeClaimMask.Add(EncodePatternForInitSkill(primitiveConsts.PatternA, true, false, false, false, false, false, false, false), primitiveConsts.AirJumpQuotaClaimMask);
            BLADEGIRL.AirJumpQuotaByClaim.Add(primitiveConsts.AirJumpQuotaClaimMask, 1);
            BLADEGIRL.EncodedPatternSkillTreeClaimMask.Add(EncodePatternForInitSkill(primitiveConsts.PatternE, true, false, false, false, false, false, false, false), primitiveConsts.AirDashQuotaClaimMask);
            BLADEGIRL.AirDashQuotaByClaim.Add(primitiveConsts.AirDashQuotaClaimMask, 1);
            BLADEGIRL.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, false, false, false, false, false, false, false, false), BladeGirlGroundSlash1Id);
            BLADEGIRL.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, false, false, false, false, true, false, false, false), BladeGirlGroundSlash1Id);

            BLADEGIRL.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, true, false, false, false, false, false, false, false), BladeGirlAirSlash1Id);
            BLADEGIRL.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternUpB, true, false, false, false, false, false, false, false), BladeGirlAirSlash1Id);
            BLADEGIRL.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternDownB, true, false, false, false, false, false, false, false), BladeGirlDiverImpactId);

            BLADEGIRL.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, false, true, false, false, false, false, false, false), BladeGirlCrouchSlashId);
            BLADEGIRL.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternDownB, false, false, false, false, false, false, false, false), BladeGirlCrouchSlashId);
            BLADEGIRL.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternDownB, false, true, false, false, false, false, false, false), BladeGirlCrouchSlashId);

            BLADEGIRL.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternE, false, false, false, false, false, false, false, false), BladeGirlSlidingId);
            BLADEGIRL.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternE, false, false, false, false, true, false, false, false), BladeGirlSlidingId);
            BLADEGIRL.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternFrontE, false, false, false, false, false, false, false, false), BladeGirlSlidingId);
            BLADEGIRL.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternFrontE, false, false, false, false, true, false, false, false), BladeGirlSlidingId);
            BLADEGIRL.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternDownE, false, false, false, false, false, false, false, false), BladeGirlSlidingId);
            BLADEGIRL.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternDownE, false, false, false, false, true, false, false, false), BladeGirlSlidingId);

            BLADEGIRL.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternE, false, true, false, false, false, false, false, false), BladeGirlSlidingId);
            BLADEGIRL.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternE, false, true, false, false, true, false, false, false), BladeGirlSlidingId);
            BLADEGIRL.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternFrontE, false, true, false, false, false, false, false, false), BladeGirlSlidingId);
            BLADEGIRL.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternFrontE, false, true, false, false, true, false, false, false), BladeGirlSlidingId);
            BLADEGIRL.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternDownE, false, true, false, false, false, false, false, false), BladeGirlSlidingId);
            BLADEGIRL.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternDownE, false, true, false, false, true, false, false, false), BladeGirlSlidingId);

            BLADEGIRL.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternE, true, false, false, false, false, false, false, false), BladeGirlAirDashingId);
            BLADEGIRL.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternFrontE, true, false, false, false, false, false, false, false), BladeGirlAirDashingId);

            BLADEGIRL.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternUpB, false, false, false, false, false, false, false, false), BladeGirlDragonPunchId);
            BLADEGIRL.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternUpB, false, false, false, false, true, false, false, false), BladeGirlDragonPunchId);

            underlying.Add(BLADEGIRL.SpeciesId, BLADEGIRL);

            // BOUNTY_HUNTER
            BOUNTY_HUNTER.EncodedPatternSkillTreeClaimMask.Add(EncodePatternForInitSkill(primitiveConsts.PatternA, true, false, false, false, false, false, false, false), primitiveConsts.AirJumpQuotaClaimMask);
            BOUNTY_HUNTER.AirJumpQuotaByClaim.Add(primitiveConsts.AirJumpQuotaClaimMask, 1);
            BOUNTY_HUNTER.EncodedPatternSkillTreeClaimMask.Add(EncodePatternForInitSkill(primitiveConsts.PatternE, true, false, false, false, false, false, false, false), primitiveConsts.AirDashQuotaClaimMask);
            BOUNTY_HUNTER.AirDashQuotaByClaim.Add(primitiveConsts.AirDashQuotaClaimMask, 1);
            BOUNTY_HUNTER.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, false, false, false, false, false, false, false, false), HunterPistolId);
            BOUNTY_HUNTER.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, false, false, false, false, true, false, false, false), HunterPistolWalkingId);

            BOUNTY_HUNTER.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, true, false, false, false, false, false, false, false), HunterPistolAirId);
            BOUNTY_HUNTER.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, true, false, true, false, false, false, false, false), HunterPistolWallId);

            BOUNTY_HUNTER.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, false, true, false, false, false, false, false, false), HunterPistolCrouchId);
            BOUNTY_HUNTER.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternDownB, false, false, false, false, false, false, false, false), HunterPistolCrouchId);
            BOUNTY_HUNTER.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternDownB, false, true, false, false, false, false, false, false), HunterPistolCrouchId);

            BOUNTY_HUNTER.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternReleasedB, false, false, false, false, false, false, false, false), HunterChargedPistolId);
            BOUNTY_HUNTER.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternReleasedB, false, false, false, false, true, false, false, false), HunterChargedPistolWalkingId);

            BOUNTY_HUNTER.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternReleasedB, true, false, false, false, false, false, false, false), HunterChargedPistolAirId);
            BOUNTY_HUNTER.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternReleasedB, true, false, true, false, false, false, false, false), HunterChargedPistolWallId);

            BOUNTY_HUNTER.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternReleasedB, false, true, false, false, false, false, false, false), HunterChargedPistolCrouchId);

            BOUNTY_HUNTER.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternE, false, false, false, false, false, false, false, false), HunterSlidingId);
            BOUNTY_HUNTER.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternE, false, false, false, false, true, false, false, false), HunterSlidingId);
            BOUNTY_HUNTER.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternEHoldB, false, false, false, false, false, false, false, false), HunterSlidingId);
            BOUNTY_HUNTER.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternEHoldB, false, false, false, false, true, false, false, false), HunterSlidingId);
            BOUNTY_HUNTER.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternFrontE, false, false, false, false, false, false, false, false), HunterSlidingId);
            BOUNTY_HUNTER.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternFrontE, false, false, false, false, true, false, false, false), HunterSlidingId);
            BOUNTY_HUNTER.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternFrontEHoldB, false, false, false, false, false, false, false, false), HunterSlidingId);
            BOUNTY_HUNTER.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternFrontEHoldB, false, false, false, false, true, false, false, false), HunterSlidingId);
            BOUNTY_HUNTER.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternDownE, false, false, false, false, false, false, false, false), HunterSlidingId);
            BOUNTY_HUNTER.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternDownE, false, false, false, false, true, false, false, false), HunterSlidingId);
            BOUNTY_HUNTER.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternDownEHoldB, false, false, false, false, false, false, false, false), HunterSlidingId);
            BOUNTY_HUNTER.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternDownEHoldB, false, false, false, false, true, false, false, false), HunterSlidingId);

            BOUNTY_HUNTER.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternE, false, true, false, false, false, false, false, false), HunterSlidingId);
            BOUNTY_HUNTER.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternE, false, true, false, false, true, false, false, false), HunterSlidingId);
            BOUNTY_HUNTER.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternEHoldB, false, true, false, false, false, false, false, false), HunterSlidingId);
            BOUNTY_HUNTER.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternEHoldB, false, true, false, false, true, false, false, false), HunterSlidingId);
            BOUNTY_HUNTER.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternFrontE, false, true, false, false, false, false, false, false), HunterSlidingId);
            BOUNTY_HUNTER.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternFrontE, false, true, false, false, true, false, false, false), HunterSlidingId);
            BOUNTY_HUNTER.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternFrontEHoldB, false, true, false, false, false, false, false, false), HunterSlidingId);
            BOUNTY_HUNTER.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternFrontEHoldB, false, true, false, false, true, false, false, false), HunterSlidingId);
            BOUNTY_HUNTER.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternDownE, false, true, false, false, false, false, false, false), HunterSlidingId);
            BOUNTY_HUNTER.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternDownE, false, true, false, false, true, false, false, false), HunterSlidingId);
            BOUNTY_HUNTER.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternDownEHoldB, false, true, false, false, false, false, false, false), HunterSlidingId);
            BOUNTY_HUNTER.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternDownEHoldB, false, true, false, false, true, false, false, false), HunterSlidingId);
            underlying.Add(BOUNTY_HUNTER.SpeciesId, BOUNTY_HUNTER);

            // BLACKSABER1
            BLACKSABER1.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, false, false, false, false, false, false, false, false), BlackSaber1GroundSlash1Id);
            BLACKSABER1.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, false, false, false, false, true, false, false, false), BlackSaber1GroundSlash1Id);

            BLACKSABER1.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, true, false, false, false, false, false, false, false), BlackSaber1AirSlash1Id);
            underlying.Add(BLACKSABER1.SpeciesId, BLACKSABER1);

            // BLACKSABER2
            BLACKSABER2.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, false, false, false, false, false, false, false, false), BlackSaber2GroundSlash1Id);
            BLACKSABER2.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, false, false, false, false, true, false, false, false), BlackSaber2GroundSlash1Id);

            BLACKSABER2.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, true, false, false, false, false, false, false, false), BlackSaber2AirSlash1Id);
            underlying.Add(BLACKSABER2.SpeciesId, BLACKSABER2);

            // BLACKSHOOTER1
            BLACKSHOOTER1.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, false, false, false, false, false, false, false, false), BlackShooter1RapidFireId);
            BLACKSHOOTER1.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, false, false, false, false, true, false, false, false), BlackShooter1RapidFireId);
            BLACKSHOOTER1.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, true, false, false, false, false, false, false, false), BlackShooter1RapidFireId);
            underlying.Add(BLACKSHOOTER1.SpeciesId, BLACKSHOOTER1);

            // ACROBAT1
            ACROBAT1.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, false, false, false, false, false, false, false, false), ThunderBoltId);
            ACROBAT1.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, false, false, false, false, true, false, false, false), ThunderBoltId);
            ACROBAT1.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, true, false, false, false, false, false, false, false), ThunderBoltId);
            underlying.Add(ACROBAT1.SpeciesId, ACROBAT1);

            // BLACKSHOOTER2
            BLACKSHOOTER2.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, false, false, false, false, false, false, false, false), BlackShooter2PistolId);
            BLACKSHOOTER2.AimingRayAtTarget = true;
            BLACKSHOOTER2.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, false, false, false, false, true, false, false, false), BlackShooter2PistolId);
            BLACKSHOOTER2.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, true, false, false, false, false, false, false, false), BlackShooter2PistolId);
            underlying.Add(BLACKSHOOTER2.SpeciesId, BLACKSHOOTER2);

            // POLICEMAN1: Atk1 is a single-shot clone of RedRidinghoodGroundPistol1 with no combo transit;
            // it has no jump/air attack need. Vision/aim numbers are copied from BLACKSHOOTER2.
            POLICEMAN1.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, false, false, false, false, false, false, false, false), Policeman1Pistol1Id);
            POLICEMAN1.AimingRayAtTarget = true;
            POLICEMAN1.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, false, false, false, false, true, false, false, false), Policeman1Pistol1Id);
            POLICEMAN1.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, true, false, false, false, false, false, false, false), Policeman1Pistol1Id);

            // DEFENSE_TOWER1
            // No "InitSkillTransit" here: the beam is bound in "PbCharactersOverride", next to the skill id it
            // references, the same way as "WOLF1" below.
            underlying.Add(DEFENSE_TOWER1.SpeciesId, DEFENSE_TOWER1);

            // BLACKTHROWER1
            BLACKTHROWER1.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, false, false, false, false, false, false, false, false), BlackThrower1TimedBombId);
            BLACKTHROWER1.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, false, false, false, false, true, false, false, false), BlackThrower1TimedBombId);
            BLACKTHROWER1.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, true, false, false, false, false, false, false, false), BlackThrower1TimedBombId);
            underlying.Add(BLACKTHROWER1.SpeciesId, BLACKTHROWER1);

            BLACKTHROWER1_TEST_WITH_VISION.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, false, false, false, false, false, false, false, false), BlackThrower1TimedBombId);
            BLACKTHROWER1_TEST_WITH_VISION.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, false, false, false, false, true, false, false, false), BlackThrower1TimedBombId);
            BLACKTHROWER1_TEST_WITH_VISION.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, true, false, false, false, false, false, false, false), BlackThrower1TimedBombId);
            underlying.Add(BLACKTHROWER1_TEST_WITH_VISION.SpeciesId, BLACKTHROWER1_TEST_WITH_VISION);

            // HEADQUARTER1
            underlying.Add(HEADQUARTER1.SpeciesId, HEADQUARTER1);

            // SHIELDGUARD1
            SHIELDGUARD1.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, false, false, false, false, false, false, false, false), ShieldGuard1GroundSlashId);
            SHIELDGUARD1.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, false, false, false, false, true, false, false, false), ShieldGuard1GroundSlashId);

            SHIELDGUARD1.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, true, false, false, false, false, false, false, false), ShieldGuard1AirSlashId);
            underlying.Add(SHIELDGUARD1.SpeciesId, SHIELDGUARD1);

            // BAT1
            BAT1.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, false, false, false, false, false, false, false, false), Bat1BiteId);
            BAT1.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, false, false, false, false, true, false, false, false), Bat1BiteId);
            BAT1.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, true, false, false, false, false, false, false, false), Bat1BiteId);
            underlying.Add(BAT1.SpeciesId, BAT1);

            // Same opening moves as BAT1, aimed at FireBat1Bite (which is Bat1Bite under a new id and bullet config).
            FIRE_BAT1.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, false, false, false, false, false, false, false, false), FireBat1BiteId);
            FIRE_BAT1.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, false, false, false, false, true, false, false, false), FireBat1BiteId);
            FIRE_BAT1.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, true, false, false, false, false, false, false, false), FireBat1BiteId);
            underlying.Add(FIRE_BAT1.SpeciesId, FIRE_BAT1);

            BAT1_TEST_WITH_VISION.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, false, false, false, false, false, false, false, false), Bat1BiteId);
            BAT1_TEST_WITH_VISION.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, false, false, false, false, true, false, false, false), Bat1BiteId);
            BAT1_TEST_WITH_VISION.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, true, false, false, false, false, false, false, false), Bat1BiteId);
            underlying.Add(BAT1_TEST_WITH_VISION.SpeciesId, BAT1_TEST_WITH_VISION);

            FIRE_BAT1_TEST_WITH_VISION.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, false, false, false, false, false, false, false, false), FireBat1BiteId);
            FIRE_BAT1_TEST_WITH_VISION.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, false, false, false, false, true, false, false, false), FireBat1BiteId);
            FIRE_BAT1_TEST_WITH_VISION.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, true, false, false, false, false, false, false, false), FireBat1BiteId);
            underlying.Add(FIRE_BAT1_TEST_WITH_VISION.SpeciesId, FIRE_BAT1_TEST_WITH_VISION);

            // Wolf and Wolverine 
            underlying.Add(WOLF1.SpeciesId, WOLF1);

            WOLVERINE1.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, false, false, false, false, false, false, false, false), Wolverine1GroundSlash1Id);
            WOLVERINE1.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, false, false, false, false, true, false, false, false), Wolverine1GroundSlash1Id);
            WOLVERINE1.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, true, false, false, false, false, false, false, false), Wolverine1AirSlash1Id);

            /*
            "Wolverine1Summon1Id" is bound to the inventory-slot-C (i.e. "super atk") pattern, and gated by "SuperAtkGauge" rather than "MpDelta".

            [WARNING] "primitiveConsts.PatternInventorySlotC" is the RUNTIME value loaded from "PrimitiveConsts.pb" (currently 1024) and NOT the proto default of 141, hence always use this property instead of a literal.
            */
            WOLVERINE1.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternInventorySlotC, false, false, false, false, false, false, false, false), Wolverine1Summon1Id);
            WOLVERINE1.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternInventorySlotC, false, false, false, false, true, false, false, false), Wolverine1Summon1Id);
            WOLVERINE1.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternInventorySlotC, true, false, false, false, false, false, false, false), Wolverine1Summon1Id);
            WOLVERINE1.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternInventorySlotC, true, false, false, false, true, false, false, false), Wolverine1Summon1Id);
            underlying.Add(WOLVERINE1.SpeciesId, WOLVERINE1);

            WOLVERINE1_TEST_WITH_VISION.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, false, false, false, false, false, false, false, false), Wolverine1GroundSlash1NoComboId);
            WOLVERINE1_TEST_WITH_VISION.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, false, false, false, false, true, false, false, false), Wolverine1GroundSlash1NoComboId);
            WOLVERINE1_TEST_WITH_VISION.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, true, false, false, false, false, false, false, false), Wolverine1AirSlash1Id);
            /*
            Bind the slot-C super on the test mirror too, mirroring "WOLVERINE1": TestCase47 (the summon-AI
            decision path) runs on this mirror and arms its "SuperAtkGauge" quota in the fixture, so the AI's
            "TARGET_CH_REACTION_USE_SLOT_C" must resolve to "Wolverine1Summon1Id". TestCase41 uses the same mirror
            without arming the gauge, so its quota stays 0 and the summon cannot fire there.
            */
            WOLVERINE1_TEST_WITH_VISION.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternInventorySlotC, false, false, false, false, false, false, false, false), Wolverine1Summon1Id);
            WOLVERINE1_TEST_WITH_VISION.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternInventorySlotC, false, false, false, false, true, false, false, false), Wolverine1Summon1Id);
            WOLVERINE1_TEST_WITH_VISION.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternInventorySlotC, true, false, false, false, false, false, false, false), Wolverine1Summon1Id);
            WOLVERINE1_TEST_WITH_VISION.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternInventorySlotC, true, false, false, false, true, false, false, false), Wolverine1Summon1Id);
            underlying.Add(WOLVERINE1_TEST_WITH_VISION.SpeciesId, WOLVERINE1_TEST_WITH_VISION);

            // RED_RIDINGHOOD
            RED_RIDINGHOOD.EncodedPatternSkillTreeClaimMask.Add(EncodePatternForInitSkill(primitiveConsts.PatternA, true, false, false, false, false, false, false, false), primitiveConsts.AirJumpQuotaClaimMask);
            RED_RIDINGHOOD.AirJumpQuotaByClaim.Add(primitiveConsts.AirJumpQuotaClaimMask, 1);
            RED_RIDINGHOOD.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, false, false, false, false, false, false, false, false), RedRidinghoodGroundPistol1Id);

            underlying.Add(RED_RIDINGHOOD.SpeciesId, RED_RIDINGHOOD);
            underlying.Add(GOLEM.SpeciesId, GOLEM);
            underlying.Add(DEMONFIRESLIME.SpeciesId, DEMONFIRESLIME);
            underlying.Add(IRONCLAD_CRAB.SpeciesId, IRONCLAD_CRAB);

            /* [Commented out 2027-01-02 per request.]
            // SALAMANDARWITCH (CB-05 pilot / CB-19): starter skill is the ice freeze carrier.
            SALAMANDARWITCH.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, false, false, false, false, false, false, false, false), IcePickFreezeId);
            SALAMANDARWITCH.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternB, true, false, false, false, false, false, false, false), IcePickFreezeId);
            SALAMANDARWITCH.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternUpB, false, false, false, false, false, false, false, false), BoltHeadParalyzeId);
            SALAMANDARWITCH.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternUpB, true, false, false, false, false, false, false, false), BoltHeadParalyzeId);
            SALAMANDARWITCH.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternDownB, false, false, false, false, false, false, false, false), FireBallId);
            SALAMANDARWITCH.InitSkillTransit.Add(EncodePatternForInitSkill(primitiveConsts.PatternDownB, true, false, false, false, false, false, false, false), FireBallId);
            underlying.Add(SALAMANDARWITCH.SpeciesId, SALAMANDARWITCH);
            */

            // POLICE characters
            underlying.Add(PARIS_POLICE_CHIEF.SpeciesId, PARIS_POLICE_CHIEF);
            underlying.Add(POLICEMAN1.SpeciesId, POLICEMAN1);
            underlying.Add(POLICEMAN2.SpeciesId, POLICEMAN2);
            underlying.Add(POLICEWOMAN1.SpeciesId, POLICEWOMAN1);

            // BLACKSABER1_TEST
            underlying.Add(BLACKSABER1_TEST_NO_VISION.SpeciesId, BLACKSABER1_TEST_NO_VISION);
            underlying.Add(BLACKSABER1_TEST_WITH_VISION.SpeciesId, BLACKSABER1_TEST_WITH_VISION);

            CharacterConfig[] playableChConfigs = { BLADEGIRL, BOUNTY_HUNTER, RED_RIDINGHOOD };
            foreach (CharacterConfig playableChConfig in playableChConfigs) {
                if (0 < playableChConfig.InitInventorySlots.Count) continue;
                playableChConfig.InitInventorySlots.Add(new InventorySlotConfig {
                    StockType = InventorySlotStockType.QuotaIv,
                    Quota = 0,
                    BadgeName = "Bomb",
                });
            }

            return true;
        }

        public MapField<uint, CharacterConfig> getUnderlying() {
            if (!lazyInit() || null == underlying) {
                throw new ArgumentNullException("Failed to initialize the underlying of PbCharacters");
            }
            return underlying;
        }
    }
}
