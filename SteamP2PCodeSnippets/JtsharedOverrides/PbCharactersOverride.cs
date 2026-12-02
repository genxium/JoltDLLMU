using jtshared;
using System.Collections.Generic;
using static JoltCSharp.PbPrimitivesOverride;

namespace JoltCSharp {
    public partial class PbCharactersOverride : PbCharacters {
        /////////////////////////////////////////////////////////////////////////////////////////
        public PbCharactersOverride(PrimitiveConsts primitiveConsts) : base(primitiveConsts) {
        }

        public static PbCharactersOverride Instance {
            get {
                if (null != _instance) {
                    return _instance;
                }
                lock (_padLock) {
                    if (null == _instance) {
                        _instance = new PbCharactersOverride(PbPrimitivesOverride.Instance.getUnderlying());
                    }
                }
                return _instance;
            }
        }

        /////////////////////////////////////////////////////////////////////////////////////////
        private static PbCharactersOverride _instance = null;
        private static readonly object _padLock = new object();
        private bool _initialized = false;
        private Dictionary<string, CharacterConfig> nameToCc = new Dictionary<string, CharacterConfig>();
        public CharacterConfig GetCharacterConfig(in string name) {
            return nameToCc[name];
        }

        protected override bool lazyInit() {
            if (_initialized) {
                return true;
            }
            bool res = base.lazyInit();
            var BLADEGIRL = underlying[PbPrimitivesOverride.SPECIES_BLADEGIRL];

            BLADEGIRL.AccMagX = 0.25f * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS;
            BLADEGIRL.AngYSpeed = 1.5f * PbPrimitivesOverride.StdYAxisAngularSpeedPerRdf * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS;
            BLADEGIRL.LoopingChStates.Add((int)CharacterState.Walking, 12);
            BLADEGIRL.LayDownFramesToRecover = 18;
            BLADEGIRL.GetUpInvincibleFrames = 20;
            BLADEGIRL.GetUpFramesToRecover = 18;
            BLADEGIRL.WalkingSfxName = "FootStep1";
            BLADEGIRL.JumpingSfxName = "Jump1";
            BLADEGIRL.LandingSfxName = "Landing1";

            // [BladeGirl] Super attack gauge. The spend side lives on "PbSkillsOverride.BladeGirlGroundSlash4"
            // ("SuperAtkGaugeDelta == 1", "BoundChState == CharacterState.Atk4"), this is only the capacity/charging side.
            /*
            - "GaugedMagazineIv" is the stock type that actually OWNS a gauge bar (see "InventorySlotBadge.toggleGaugeModeOn"); "QuotaIv" would be identical inside
              "BaseBattle::elapse1RdfForIvSlot" (both fall into the "default" branch, i.e. no auto-replenish), but it is also the type the HUD refuses to draw a gauge for.
            - "GaugeRequired" is how much accumulated gauge converts into +1 quota, "Quota" is the CAP -- see the "transientOffenderUdToSuperAtkGaugeInc" loop in
              "BaseBattle::CalcSingleStep"; once the cap is reached the leftover "gauge_charged" is dropped, so the bar always restarts empty after a full refill.
            - The gauge is fed by "GaugeIncWhenExhausted" (already 80 below) and by hits, the same way as "BOUNTYHUNTER"/"RED_RIDINGHOOD".
            - "FramesToRecover" is only consumed by "TimedMagazineIv"/"TimedIv", hence 0 here.
            - "BadgeName" is the icon the HUD loads for the badge, i.e. Addressables "IvBadges/{BadgeName}" (see "InventorySlotBadge.updateData");
              "fastSlash" is the 3-crossed-slash-trails icon of "Assets/Resources_moved/IvBadges/fastSlash.png".
            */
            BLADEGIRL.SuperAtkGauge = new InventorySlotConfig {
                StockType = InventorySlotStockType.GaugedMagazineIv,
                Quota = 2,
                GaugeRequired = 100,
                FramesToRecover = 0,
                BadgeName = "fastSlash",
            };

            /*
            [BladeGirl] Invoking the super attack -- "BtnC" ("PatternInventorySlotC") ON THE GROUND ONLY, both standing and walking.
            - The key is "EncodePatternForInitSkill(patternId, currEffInAir, currCrouching, currOnWall, currDashing, currWalking, currInBlockStun, currAtked, currParalyzed)";
              the leading "false" is what keeps her from using it in the air, the 5th flag is the only one that differs between the two entries, and every
              other pose flag stays "false" because the base "BLADEGIRL" ground slashes are wired for exactly those two ground poses too.
            - [WARNING] A crouching/dashing/air press therefore falls through to no init skill at all -- add further entries here if that changes.
            - The quota is checked inside "BaseBattle::verifyAndApplySkill" through "SuperAtkGaugeDelta == 1" on "PbSkillsOverride.BladeGirlGroundSlash4",
              hence pressing "BtnC" at 0 quota is rejected there instead of being filtered out here (the HUD still shows the uncharged badge).
            */
            var primitiveConstsUnderlying = PbPrimitivesOverride.Instance.getUnderlying();
            BLADEGIRL.InitSkillTransit.Add(PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternInventorySlotC, false, false, false, false, false, false, false, false), PbSkillsOverride.BladeGirlGroundSlash4Id);
            BLADEGIRL.InitSkillTransit.Add(PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternInventorySlotC, false, false, false, false, true, false, false, false), PbSkillsOverride.BladeGirlGroundSlash4Id);

            var BOUNTYHUNTER = underlying[PbPrimitivesOverride.SPECIES_BOUNTYHUNTER];
            BOUNTYHUNTER.AccMagX = 0.13f * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS;
            BOUNTYHUNTER.AngYSpeed = 1.5f * PbPrimitivesOverride.StdYAxisAngularSpeedPerRdf * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS;
            BOUNTYHUNTER.WalkingSfxName = "FootStep1";
            BOUNTYHUNTER.JumpingSfxName = "Jump1";
            BOUNTYHUNTER.LandingSfxName = "Landing1";

            var RED_RIDINGHOOD = underlying[PbPrimitivesOverride.SPECIES_RED_RIDINGHOOD];
            // [REMINDER] "SpeciesName" is not just a label: it is the lookup key for BOTH the character prefab
            // ("JoltChPrefabs/{SpeciesName}", see "AbstractJoltMapController.loadCharacterPrefab") and the avatars
            // ("JoltChAvatars/{SpeciesName}_1" / "_2", see "JoltAvatarUtil"). Any change here MUST be mirrored by the
            // corresponding Addressables addresses, or the character fails to load at runtime.
            // "CopyLeft_" prefix marks art that still needs a copyright resolution, per the asset-renaming pass.
            RED_RIDINGHOOD.SpeciesName = "CopyLeft_RedRidinghood";
            RED_RIDINGHOOD.WalkingSfxName = "FootStep1";
            RED_RIDINGHOOD.JumpingSfxName = "Jump1";
            RED_RIDINGHOOD.LandingSfxName = "Landing1";
            RED_RIDINGHOOD.LoopingChStates.Add((int)CharacterState.Sliding, 28);

            /*
            [RedRidinghood] Drop her "SuperAtkGauge" entirely (base config: "GaugedMagazineIv", quota 5, "GaugeRequired" 120).
            - Nothing ever spent it: unlike "BladeGirlGroundSlash4"/"Wolverine1Summon1", no RRH skill carries "SuperAtkGaugeDelta == 1",
              and the HUD never drew it either because its base "BadgeName" is empty (see "AbstractJoltMapController").
            - Her ammo pressure lives in "Atk1Magazine" instead ("PbSkills.RedRidinghoodGroundPistol1..3" now carry "Atk1MagazineDelta == 1",
              badge "Pistol", quota 15).
            - Clearing the message makes "has_super_atk_gauge()" false, so "BaseBattle::FillInventoryFromConfig" no longer instantiates the
              slot at all -- no per-rdf elapse, no kill-charge accumulation, no HUD branch.
            */
            RED_RIDINGHOOD.SuperAtkGauge = null;

            var BAT1 = underlying[PbPrimitivesOverride.SPECIES_BAT1];
            BAT1.VisionOffsetX = (10.0f);
            BAT1.VisionOffsetY = (3.0f);
            BAT1.VisionHalfHeight = (32.0f);
            BAT1.VisionTopRadius = (12.0f);
            BAT1.VisionBottomRadius = (16.0f);

            var BLACKTHROWER1 = underlying[PbPrimitivesOverride.SPECIES_BLACKTHROWER1];
            BLACKTHROWER1.Hp = 60;
            BLACKTHROWER1.JumpAccMagY = 0;
            BLACKTHROWER1.JumpStartupFrames = 0;
            BLACKTHROWER1.InplacePromptYOffset = 42f;

            var BLACKSABER1 = underlying[PbPrimitivesOverride.SPECIES_BLACKSABER1];
            BLACKSABER1.Speed = 0.55f * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS;
            BLACKSABER1.JumpAccMagY = 4.8f * PbPrimitivesOverride.GRAVITY_Y_MAGNITUDE;
            BLACKSABER1.VisionOffsetX = (8.0f);
            BLACKSABER1.VisionOffsetY = (12.0f);
            BLACKSABER1.VisionHalfHeight = (24.0f);
            BLACKSABER1.VisionTopRadius = (16.0f);
            BLACKSABER1.VisionBottomRadius = (32.0f);
            BLACKSABER1.ColliderDensity = (32.0f);

            var WOLVERINE1 = underlying[PbPrimitivesOverride.SPECIES_WOLVERINE1];

            WOLVERINE1.Hardness = 3;
            WOLVERINE1.CapsuleRadius = (9.0f); // 12 -> 9: keep the head dome small enough that the player cannot perch on it for long.
            WOLVERINE1.CapsuleHalfHeight = (18.0f);
            WOLVERINE1.ShrinkedCapsuleRadius = (9.0f);
            WOLVERINE1.ShrinkedCapsuleHalfHeight = (10.0f);
            WOLVERINE1.AngYSpeed = 0.8f*WOLVERINE1.AngYSpeed;
            WOLVERINE1.LayDownCapsuleRadius = (9.0f);
            WOLVERINE1.LayDownCapsuleHalfHeight = (8.0f);
            WOLVERINE1.DyingCapsuleRadius = (9.0f);
            WOLVERINE1.DyingCapsuleHalfHeight = (8.0f);
            WOLVERINE1.VisionOffsetX = (24.0f);
            // Cap the vision frustum's upper reach at the top of Wolverine1's standing capsule so it can't
            // see a component jumping over its head. "currChd.y" is the capsule BOTTOM (feet, see
            // "BaseBattle::getOrCreateCachedCharacterCollider_NotThreadSafe"), and the capsule is
            // 2*(CapsuleHalfHeight + CapsuleRadius) = 2*(18 + 9) = 54 tall, so the vision top
            // (VisionOffsetY + VisionBottomRadius) must stay <= 54. Keep the lower reach at the original
            // 20 - 64 = -44 below the feet to preserve downslope detection:
            //   top = 5 + 49 = 54, bottom = 5 - 49 = -44.
            WOLVERINE1.VisionOffsetY = (5.0f);
            WOLVERINE1.VisionHalfHeight = (96.0f);
            WOLVERINE1.VisionTopRadius = (16.0f);
            WOLVERINE1.VisionBottomRadius = (49.0f);
            WOLVERINE1.HasAwakingAnim = true;
            WOLVERINE1.AlwaysDef1 = true;
            WOLVERINE1.DefaultDef1Quota = 12;
            WOLVERINE1.Def1DamageYield = 0.9f;
            WOLVERINE1.DefaultDef1BrokenFramesToRecover = 3 * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS;
            WOLVERINE1.AwakingFramesToRecover = 135;
            WOLVERINE1.AwakingFramesInvincible = 135;
            WOLVERINE1.LoopingChStates.Add((int)CharacterState.Atk4, -55);
            WOLVERINE1.InplacePromptYOffset = 48f;
            rectifyByPPU();

            foreach (var ch in underlying.Values) {
                if (ch.IsTestCh) {
                    continue;
                }
                nameToCc.Add(ch.SpeciesName, ch);
            }

            _initialized = true;
            return _initialized;
        }

        private void rectifyByPPU() {
            foreach (var ch in underlying.Values) {
                ch.CapsuleRadius /= DEFAULT_PIXELS_PER_UNIT;
                ch.CapsuleHalfHeight /= DEFAULT_PIXELS_PER_UNIT;
                ch.ShrinkedCapsuleRadius /= DEFAULT_PIXELS_PER_UNIT;
                ch.ShrinkedCapsuleHalfHeight /= DEFAULT_PIXELS_PER_UNIT;
                ch.LayDownCapsuleRadius /= DEFAULT_PIXELS_PER_UNIT;
                ch.LayDownCapsuleHalfHeight /= DEFAULT_PIXELS_PER_UNIT;
                ch.DyingCapsuleRadius /= DEFAULT_PIXELS_PER_UNIT;
                ch.DyingCapsuleHalfHeight /= DEFAULT_PIXELS_PER_UNIT;
                ch.DimmedCapsuleRadius /= DEFAULT_PIXELS_PER_UNIT;
                ch.DimmedCapsuleHalfHeight /= DEFAULT_PIXELS_PER_UNIT;

                ch.VisionOffsetX /= DEFAULT_PIXELS_PER_UNIT;
                ch.VisionOffsetY /= DEFAULT_PIXELS_PER_UNIT;
                ch.VisionHalfHeight /= DEFAULT_PIXELS_PER_UNIT;
                ch.VisionTopRadius /= DEFAULT_PIXELS_PER_UNIT;
                ch.VisionBottomRadius /= DEFAULT_PIXELS_PER_UNIT;
                ch.MaxAscendingVelY /= DEFAULT_PIXELS_PER_UNIT;
                ch.MinFallingVelY /= DEFAULT_PIXELS_PER_UNIT;
                ch.WallSlideVelY /= DEFAULT_PIXELS_PER_UNIT;
                ch.Speed /= DEFAULT_PIXELS_PER_UNIT;
                ch.WallJumpFreeSpeed /= DEFAULT_PIXELS_PER_UNIT;
                ch.AccMagX /= DEFAULT_PIXELS_PER_UNIT;
                ch.JumpAccMagY /= DEFAULT_PIXELS_PER_UNIT;
                ch.WallJumpAccMagX /= DEFAULT_PIXELS_PER_UNIT;
                ch.WallJumpAccMagY /= DEFAULT_PIXELS_PER_UNIT;

                ch.InplacePromptYOffset /= DEFAULT_PIXELS_PER_UNIT;
            }
        }
    }
}
