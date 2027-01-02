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
        // SpeciesName (the identity key: prefab "JoltChPrefabs/{SpeciesName}", avatars "JoltChAvatars/{SpeciesName}_1/_2")
        // -> its configuration. Not a display name; see "StorySpeakerNames.speciesNameToNarratorName" for that.
        private Dictionary<string, CharacterConfig> speciesNameToCharacterConfig = new Dictionary<string, CharacterConfig>();
        public CharacterConfig GetCharacterConfig(in string speciesName) {
            return speciesNameToCharacterConfig[speciesName];
        }

        protected override bool lazyInit() {
            if (_initialized) {
                return true;
            }
            bool res = base.lazyInit();
            var BLADEGIRL = underlying[PbPrimitivesOverride.SPECIES_BLADEGIRL];

            BLADEGIRL.AccMagX = 0.25f * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS;
            BLADEGIRL.AngYSpeed = 1.5f * PbPrimitivesOverride.StdYAxisAngularSpeedPerRdf * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS;
            // [M2-3] The perfect dodge is a deliberate last-moment read; after the reward is paid the i-frames
            // are 8 rdf (~133 ms) instead of 12 (~200 ms), so a dodge cannot also be a long safe reposition.
            BLADEGIRL.DodgedFramesInvincible = 8;
            // Sliding/dashing through opponents is a per-character trait armed by BaseBattle::applySkillById from the
            // bound Sliding/Dashing/InAirDashing state; the shared base dash/slide hits stay solid for BountyHunter.
            BLADEGIRL.SlidingOmitSoftPushback = true;
            BLADEGIRL.DashingOmitSoftPushback = true;
            BLADEGIRL.AirDashingOmitSoftPushback = true;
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
            - The gauge gets "default_gauge_inc_by_hit" for every landed character hit (scaled by the bullet's
              "gauge_inc_reduction_ratio") plus the victim's "gauge_inc_when_exhausted" on the killing blow
              ("BaseBattle::CalcSingleStep", the "transientOffenderUdToSuperAtkGaugeInc" block), the same way as
              "BOUNTYHUNTER"/"RED_RIDINGHOOD".
            - "FramesToRecover" is only consumed by "TimedMagazineIv"/"TimedIv", hence 0 here.
            - "BadgeName" is the icon the HUD loads for the badge, i.e. Addressables "IvBadges/{BadgeName}" (see "InventorySlotBadge.updateData");
              "fastSlash" is the 2-crossed-crimson-katanas icon (cyan clash flash on the crossing) of "Assets/Resources_moved/IvBadges/fastSlash.png".
            */
            BLADEGIRL.SuperAtkGauge = new InventorySlotConfig {
                StockType = InventorySlotStockType.GaugedMagazineIv,
                Quota = 3,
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

            /*
            [BladeGirl] Ground slide while attack (B) is held. "EncodePatternForInitSkill" turns a held B into the
            "Pattern*EHoldB" cells; without these entries L would silently map to an unbound pattern as soon as the
            attack button is down (the attack input buffer can also leave a one-step synthetic B on the frame of a
            replay). Mirror the base ground/crouch slide bindings, plus the walking variants.
            */
            BLADEGIRL.InitSkillTransit.Add(PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternEHoldB, false, false, false, false, false, false, false, false), PbPrimitivesOverride.BladeGirlSlidingId);
            BLADEGIRL.InitSkillTransit.Add(PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternEHoldB, false, false, false, false, true, false, false, false), PbPrimitivesOverride.BladeGirlSlidingId);
            BLADEGIRL.InitSkillTransit.Add(PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternFrontEHoldB, false, false, false, false, false, false, false, false), PbPrimitivesOverride.BladeGirlSlidingId);
            BLADEGIRL.InitSkillTransit.Add(PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternFrontEHoldB, false, false, false, false, true, false, false, false), PbPrimitivesOverride.BladeGirlSlidingId);
            BLADEGIRL.InitSkillTransit.Add(PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternDownEHoldB, false, false, false, false, false, false, false, false), PbPrimitivesOverride.BladeGirlSlidingId);
            BLADEGIRL.InitSkillTransit.Add(PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternDownEHoldB, false, false, false, false, true, false, false, false), PbPrimitivesOverride.BladeGirlSlidingId);
            BLADEGIRL.InitSkillTransit.Add(PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternEHoldB, false, true, false, false, false, false, false, false), PbPrimitivesOverride.BladeGirlSlidingId);
            BLADEGIRL.InitSkillTransit.Add(PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternEHoldB, false, true, false, false, true, false, false, false), PbPrimitivesOverride.BladeGirlSlidingId);
            BLADEGIRL.InitSkillTransit.Add(PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternFrontEHoldB, false, true, false, false, false, false, false, false), PbPrimitivesOverride.BladeGirlSlidingId);
            BLADEGIRL.InitSkillTransit.Add(PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternFrontEHoldB, false, true, false, false, true, false, false, false), PbPrimitivesOverride.BladeGirlSlidingId);
            BLADEGIRL.InitSkillTransit.Add(PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternDownEHoldB, false, true, false, false, false, false, false, false), PbPrimitivesOverride.BladeGirlSlidingId);
            BLADEGIRL.InitSkillTransit.Add(PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternDownEHoldB, false, true, false, false, true, false, false, false), PbPrimitivesOverride.BladeGirlSlidingId);
            // Air dash while attack (B) is held, mirroring RedRidinghood's air HoldB entries.
            BLADEGIRL.InitSkillTransit.Add(PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternEHoldB, true, false, false, false, false, false, false, false), PbPrimitivesOverride.BladeGirlAirDashingId);
            BLADEGIRL.InitSkillTransit.Add(PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternFrontEHoldB, true, false, false, false, false, false, false, false), PbPrimitivesOverride.BladeGirlAirDashingId);

            var BOUNTYHUNTER = underlying[PbPrimitivesOverride.SPECIES_BOUNTYHUNTER];
            BOUNTYHUNTER.AccMagX = 0.13f * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS;
            BOUNTYHUNTER.AngYSpeed = 1.5f * PbPrimitivesOverride.StdYAxisAngularSpeedPerRdf * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS;
            BOUNTYHUNTER.WalkingSfxName = "FootStep1";
            BOUNTYHUNTER.JumpingSfxName = "Jump1";
            BOUNTYHUNTER.LandingSfxName = "Landing1";
            /*
            [BountyHunter] Keep the WALK CYCLE in phase across a walking pistol shot.

            Without this entry "JoltCharacterAnimController.updateAnimUnderlying" treats "Walking" as a one-shot clip:
            "normalizedTime = framesInNewState * EstimatedSecondsPerRdf / clip.length", CLAMPED to 1.0. Continuous walking looks
            fine only because "Walking" is in "INTERRUPT_WAIVE_SET" (after the first seek the Animator free-runs), but every
            RE-ENTRY into "Walking" re-seeks with that formula -- and "WalkingAtk1 -> Walking" is exactly such a re-entry, once
            per shot. "frames_in_ch_state" there is the engine's WALKING CLOCK, which the engine deliberately keeps continuous
            across "WalkingAtk1" ("CharacterDownsync.lower_part_rdf_cnt", see the "lowerPartForward/ReverseTransitionSet" block in
            "BaseBattle::postStepSingleChdStateCorrection"), so the re-entry carries a large value: the "Walking" clip is
            8 * 112 ms == 896 ms == ~54 rdf, hence after ~0.9 s of walking every shot's re-entry clamps to normalizedTime 1.0 and
            snaps the legs back to frame 0 -- during rapid fire the cycle never gets past its first frames and the lower body looks
            frozen/janky.

            Declaring "Walking" here selects the MODULO branch instead, i.e. the phase becomes
            "framesInNewState % (fps * clip.length)" and survives the shot. The offset is 0 -- unlike "BLADEGIRL" (12) there is no
            non-looping wind-up prefix, the whole 8-frame tag IS the loop.

            [REMINDER] Purely visual: "LoopingChStates" has no consumer in "BaseBattle", so no dynamics/rollback change. It also
            makes the walk phase re-derived from the rollback-safe "frames_in_ch_state" every rdf instead of living inside the
            Animator, which the other looping characters already rely on.
            */
            BOUNTYHUNTER.LoopingChStates.Add((int)CharacterState.Walking, 0);

            var RED_RIDINGHOOD = underlying[PbPrimitivesOverride.SPECIES_RED_RIDINGHOOD];
            // [REMINDER] "SpeciesName" is not just a label: it is the lookup key for BOTH the character prefab
            // ("JoltChPrefabs/{SpeciesName}", see "AbstractJoltMapController.loadCharacterPrefab") and the avatars
            // ("JoltChAvatars/{SpeciesName}_1" / "_2", see "JoltAvatarUtil"). Any change here MUST be mirrored by the
            // corresponding Addressables addresses, or the character fails to load at runtime.
            RED_RIDINGHOOD.SpeciesName = "RedRidinghood";
            RED_RIDINGHOOD.WalkingSfxName = "FootStep1";
            RED_RIDINGHOOD.JumpingSfxName = "Jump1";
            RED_RIDINGHOOD.LandingSfxName = "Landing1";
            RED_RIDINGHOOD.LoopingChStates.Add((int)CharacterState.Sliding, 28);
            RED_RIDINGHOOD.OnWallEnabled = true;
            RED_RIDINGHOOD.CrouchingEnabled = true;
            RED_RIDINGHOOD.CrouchingAtkEnabled = false;
            RED_RIDINGHOOD.DodgedFramesInvincible = 8;
            RED_RIDINGHOOD.SlidingOmitSoftPushback = true;
            RED_RIDINGHOOD.DashingOmitSoftPushback = true;
            RED_RIDINGHOOD.AirDashingOmitSoftPushback = true;
            // [RedRidinghood] Dodge inputs:
            // - standing/walking: PatternE / PatternFrontE -> Dashing, PatternDownE -> Sliding
            // - crouching: PatternE / PatternFrontE / PatternDownE -> Sliding
            // - air: PatternE / PatternFrontE -> InAirDashing; PatternDownE stays unbound
            // Ground entries cover both idle and walking; air entries use currWalking == false.
            // The Pattern*EHoldB variants follow the same state matrix for dodge inputs while B is held.
            RED_RIDINGHOOD.EncodedPatternSkillTreeClaimMask.Add(
                PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternE, true, false, false, false, false, false, false, false),
                primitiveConstsUnderlying.AirDashQuotaClaimMask);
            RED_RIDINGHOOD.AirDashQuotaByClaim.Add(primitiveConstsUnderlying.AirDashQuotaClaimMask, 1);
            RED_RIDINGHOOD.InitSkillTransit.Add(
                PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternDownE, false, false, false, false, false, false, false, false),
                PbSkillsOverride.RedRidinghoodSlidingId);
            RED_RIDINGHOOD.InitSkillTransit.Add(
                PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternDownE, false, false, false, false, true, false, false, false),
                PbSkillsOverride.RedRidinghoodSlidingId);
            RED_RIDINGHOOD.InitSkillTransit.Add(
                PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternDownE, false, true, false, false, false, false, false, false),
                PbSkillsOverride.RedRidinghoodSlidingId);
            RED_RIDINGHOOD.InitSkillTransit.Add(
                PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternDownEHoldB, false, false, false, false, false, false, false, false),
                PbSkillsOverride.RedRidinghoodSlidingId);
            RED_RIDINGHOOD.InitSkillTransit.Add(
                PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternDownEHoldB, false, false, false, false, true, false, false, false),
                PbSkillsOverride.RedRidinghoodSlidingId);
            RED_RIDINGHOOD.InitSkillTransit.Add(
                PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternDownEHoldB, false, true, false, false, false, false, false, false),
                PbSkillsOverride.RedRidinghoodSlidingId);
            RED_RIDINGHOOD.InitSkillTransit.Add(
                PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternE, false, false, false, false, false, false, false, false),
                PbSkillsOverride.RedRidinghoodDashingId);
            RED_RIDINGHOOD.InitSkillTransit.Add(
                PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternE, false, false, false, false, true, false, false, false),
                PbSkillsOverride.RedRidinghoodDashingId);
            RED_RIDINGHOOD.InitSkillTransit.Add(
                PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternE, false, true, false, false, false, false, false, false),
                PbSkillsOverride.RedRidinghoodSlidingId);
            RED_RIDINGHOOD.InitSkillTransit.Add(
                PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternE, true, false, false, false, false, false, false, false),
                PbSkillsOverride.RedRidinghoodInAirDashingId);
            RED_RIDINGHOOD.InitSkillTransit.Add(
                PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternEHoldB, false, false, false, false, false, false, false, false),
                PbSkillsOverride.RedRidinghoodDashingId);
            RED_RIDINGHOOD.InitSkillTransit.Add(
                PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternEHoldB, false, false, false, false, true, false, false, false),
                PbSkillsOverride.RedRidinghoodDashingId);
            RED_RIDINGHOOD.InitSkillTransit.Add(
                PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternEHoldB, false, true, false, false, false, false, false, false),
                PbSkillsOverride.RedRidinghoodSlidingId);
            RED_RIDINGHOOD.InitSkillTransit.Add(
                PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternEHoldB, true, false, false, false, false, false, false, false),
                PbSkillsOverride.RedRidinghoodInAirDashingId);
            RED_RIDINGHOOD.InitSkillTransit.Add(
                PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternFrontE, false, false, false, false, false, false, false, false),
                PbSkillsOverride.RedRidinghoodDashingId);
            RED_RIDINGHOOD.InitSkillTransit.Add(
                PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternFrontE, false, false, false, false, true, false, false, false),
                PbSkillsOverride.RedRidinghoodDashingId);
            RED_RIDINGHOOD.InitSkillTransit.Add(
                PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternFrontE, false, true, false, false, false, false, false, false),
                PbSkillsOverride.RedRidinghoodSlidingId);
            RED_RIDINGHOOD.InitSkillTransit.Add(
                PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternFrontE, true, false, false, false, false, false, false, false),
                PbSkillsOverride.RedRidinghoodInAirDashingId);
            RED_RIDINGHOOD.InitSkillTransit.Add(
                PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternFrontEHoldB, false, false, false, false, false, false, false, false),
                PbSkillsOverride.RedRidinghoodDashingId);
            RED_RIDINGHOOD.InitSkillTransit.Add(
                PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternFrontEHoldB, false, false, false, false, true, false, false, false),
                PbSkillsOverride.RedRidinghoodDashingId);
            RED_RIDINGHOOD.InitSkillTransit.Add(
                PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternFrontEHoldB, false, true, false, false, false, false, false, false),
                PbSkillsOverride.RedRidinghoodSlidingId);
            RED_RIDINGHOOD.InitSkillTransit.Add(
                PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternFrontEHoldB, true, false, false, false, false, false, false, false),
                PbSkillsOverride.RedRidinghoodInAirDashingId);
            RED_RIDINGHOOD.InitSkillTransit.Add(
                PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternB, false, false, false, false, true, false, false, false),
                PbPrimitivesOverride.RedRidinghoodGroundPistol1Id);
            // [RedRidinghood] "RedRidinghoodPistolAirId" is the single-shot "InAirAtk1" skill built in
            // "PbSkillsOverride"; its B-cancel chains through "Atk4" -> "Atk5" -> "Atk6" there. The melee
            // "InAirAtk2" skill is reached directly by in-air down+B below.
            RED_RIDINGHOOD.InitSkillTransit.Add(
                PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternB, true, false, false, false, false, false, false, false),
                PbPrimitivesOverride.RedRidinghoodPistolAirId);
            // [RedRidinghood] In-air down+B goes directly to the InAirAtk2 melee skill.
            RED_RIDINGHOOD.InitSkillTransit.Add(
                PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternDownB, true, false, false, false, false, false, false, false),
                PbSkillsOverride.RedRidinghoodAirMeleeId);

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
            var FIRE_BAT1 = underlying[PbPrimitivesOverride.SPECIES_FIRE_BAT1];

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
            // Trash-mob HP: a full ground string (33) one-shots all four of these species, keeping them
            // fodder no matter how many the level spawns.
            BLACKSABER1.Hp = 20;
            // Trash-mob kill gauge too: with per-hit pressure credit doing the heavy lifting, kills are
            // the bonus — flat 10 keeps the chapter near ~6 charges against the cap of 3.
            BLACKSABER1.GaugeIncWhenExhausted = 10;

            var BLACKSHOOTER1 = underlying[PbPrimitivesOverride.SPECIES_BLACKSHOOTER1];
            BLACKSHOOTER1.Hp = 20;
            BLACKSHOOTER1.GaugeIncWhenExhausted = 10;

            var BLACKSHOOTER2 = underlying[PbPrimitivesOverride.SPECIES_BLACKSHOOTER2];
            BLACKSHOOTER2.Hp = 20;
            BLACKSHOOTER2.GaugeIncWhenExhausted = 10;
            BLACKSHOOTER2.Speed = 0.45f * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS;
            BLACKSHOOTER2.AngYSpeed = 0.6f * BLACKSHOOTER2.AngYSpeed;
            BLACKSHOOTER2.VisionHalfHeight = (176.0f);


            // [Wolf1] He is summoned by Wolverine1's super and has to be able to bite on his own, so bind the ground
            // slashes cloned in "PbSkillsOverride.Wolf1GroundSlash1" to both non-air poses (neutral and walking),
            // mirroring how the base table wires "BLACKSABER1". Airborne presses stay unbound: "Wolf1.aseprite" has
            // no "InAirAtk1" tag.
            var WOLF1 = underlying[PbPrimitivesOverride.SPECIES_WOLF1];
            WOLF1.InitSkillTransit.Add(PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternB, false, false, false, false, false, false, false, false), PbSkillsOverride.Wolf1GroundSlash1Id);
            WOLF1.InitSkillTransit.Add(PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternB, false, false, false, false, true, false, false, false), PbSkillsOverride.Wolf1GroundSlash1Id);
            WOLF1.Hp = 30;
            WOLF1.Speed = BLACKSABER1.Speed * 1.2f;
            WOLF1.GaugeIncWhenExhausted = 10;
            // [Wolf1] Halve the jump's peak height from the base profile. Over the fixed jump-startup thrust
            // window the rise is proportional to k*(k+1) for JumpAccMagY = k*g (thrust 0.5*a*t^2 plus the
            // ballistic (a*t)^2/(2g)); base k=4.9. Solving k'*(k'+1) = 0.5*4.9*5.9 gives k'=3.3347.
            WOLF1.JumpAccMagY = 3.3347f * PbPrimitivesOverride.GRAVITY_Y_MAGNITUDE;
            // [Wolf1] He is the heaviest thing on four legs in this fight: density is what the physics engine turns
            // into mass, so raising it makes him shrug off pushback and stop dead on landing instead of skidding,
            // while the capsule keeps its size. Friction on the ground follows from the mass.
            WOLF1.ColliderDensity = 28.0f;
            // [Wolf1] Same multi-frame Idle1/Walking situation as GOLEM (see his entry): without these the
            // chase's constant Walking re-entries (walk -> bite -> walk) re-seek with the clamped one-shot
            // formula and snap the walk cycle back to its first frames, which reads as a flicker while moving.
            WOLF1.LoopingChStates.Add((int)CharacterState.Idle1, 48);
            WOLF1.LoopingChStates.Add((int)CharacterState.Walking, 0);

            var WOLVERINE1 = underlying[PbPrimitivesOverride.SPECIES_WOLVERINE1];

            // [M2-4] Armoured boss: Atk1/2/3 (hardness 5/6/7) do not flinch it; only the super finisher's
            // BlowUp (Atk4 hit4) knocks it into BlownUp1. Do not lower this to 3 again: that made every Atk1
            // stagger the exam boss and erased the "armoured + super blow-up" question.
            WOLVERINE1.Hardness = 8;
            // Shipped Wolverine1 go-wild threshold: the slot-C summon opens below 20% HP.
            WOLVERINE1.HpRatioThresholdToGoWild = 0.2f;
            WOLVERINE1.CapsuleRadius = (9.0f); // 12 -> 9: keep the head dome small enough that the player cannot perch on it for long.
            WOLVERINE1.CapsuleHalfHeight = (18.0f);
            WOLVERINE1.ShrinkedCapsuleRadius = (9.0f);
            WOLVERINE1.ShrinkedCapsuleHalfHeight = (10.0f);
            WOLVERINE1.AngYSpeed = 0.8f * WOLVERINE1.AngYSpeed;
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
            // [M2-4] AlwaysDef1 is the intended guard: normal hits are guarded (0.9 damage yield, 2 quota per hit;
            // the 12-quota guard breaks into a 3 s Atked1 when exhausted). The gold shield under the boss bar
            // advertises this guard. The super finisher's BlowUp hit (Atk4 hit4) bypasses the always-on guard at
            // full damage and forces BlownUp1 in BaseBattle, so the armoured exam keeps its intended stagger.
            WOLVERINE1.AlwaysDef1 = true;
            WOLVERINE1.DefaultDef1Quota = 12;
            WOLVERINE1.Def1DamageYield = 0.9f;
            WOLVERINE1.DefaultDef1BrokenFramesToRecover = 3 * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS;
            WOLVERINE1.AwakingFramesToRecover = 135;
            WOLVERINE1.AwakingFramesInvincible = 135;
            WOLVERINE1.LoopingChStates.Add((int)CharacterState.Atk4, -55);
            WOLVERINE1.InplacePromptYOffset = 48f;

            /*
            [GOLEM] "JoltCharacterAnimController.updateAnimUnderlying" only loops a state when it has a
            "LoopingChStates" entry; otherwise it plays "framesInNewState / (fps * clipLength)" and clamps at 1.0, so a
            continuously-held state (idle, walking) freezes on the clip's last frame after one pass. The Golem is the
            first character whose Idle1/Walking clips have more than one frame, hence the entries below (offset 0 =
            loop the whole clip).
            */
            var GOLEM = underlying[PbPrimitivesOverride.SPECIES_GOLEM];
            GOLEM.LoopingChStates.Add((int)CharacterState.Idle1, 0);
            GOLEM.LoopingChStates.Add((int)CharacterState.Walking, 0);

            GOLEM.Speed = 0.3f * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS;

            /*
            [GOLEM] Vision: the Golem's own footprint is a blind spot, so an opponent standing inside it is never acquired.
            The frustum is a tapered cylinder along the facing axis ("VisionHalfHeight" is the half LENGTH), placed so
            its rear edge sits ~122 px in front of the centre; the front reach is unchanged (~342 px).
            */
            GOLEM.VisionOffsetX = (240.0f);
            GOLEM.VisionHalfHeight = (110.0f);

            GOLEM.CapsuleRadius = (20.0f);
            GOLEM.CapsuleHalfHeight = (15.0f);
            GOLEM.ShrinkedCapsuleRadius = (20.0f);
            GOLEM.ShrinkedCapsuleHalfHeight = (15.0f);
            GOLEM.LayDownCapsuleRadius = (20.0f);
            GOLEM.LayDownCapsuleHalfHeight = (15.0f);
            GOLEM.DyingCapsuleRadius = (20.0f);
            GOLEM.DyingCapsuleHalfHeight = (15.0f);
            GOLEM.DimmedCapsuleRadius = (20.0f);
            GOLEM.DimmedCapsuleHalfHeight = (15.0f);
            GOLEM.CoreCapsuleOffsetY = (96.0f);

            GOLEM.Parts[2].JointOffsetX = (50.0f);
            GOLEM.Parts[2].JointOffsetY = (68.0f);
            GOLEM.Parts[2].BoxHalfSizeX = (14.0f);
            GOLEM.Parts[2].BoxHalfSizeY = (21.0f);

            GOLEM.Parts[1].JointOffsetX = (28.0f);
            GOLEM.Parts[1].JointOffsetY = (145.0f);
            GOLEM.Parts[1].BoxHalfSizeX = (11.0f);
            GOLEM.Parts[1].BoxHalfSizeY = (7.0f);

            /*
            [IRONCLAD CRAB] Base config already carries the six static parts and the Idle1 loop. Keep runtime-only
            naming and SFX here; movement/attack tuning lands in the crab's own reaction work.
            */
            var IRONCLAD_CRAB = underlying[PbPrimitivesOverride.SPECIES_IRONCLAD_CRAB];
            IRONCLAD_CRAB.DyingSfxName = "DeathBeast1";

            /*
            [DefenseTower1] Bind the beam to the only pose family the tower can be in. "BlackShooter2NpcReaction"
            resolves its trigger by encoding "PatternB" with the CURRENT in-air flag and every other pose flag
            cleared, so the neutral and in-air entries are the ones that fire; the walking entry mirrors
            "BLACKSHOOTER2" for the firing path that encodes the live walk state.

            The skill id lives in "PbSkillsOverride", so this binding cannot sit in the base "PbCharacters" table
            that "PbConstsWriter" serializes -- the same split as "WOLF1" above.
            */
            var DEFENSE_TOWER1 = underlying[PbPrimitivesOverride.SPECIES_DEFENSE_TOWER_1];
            DEFENSE_TOWER1.AimingRayAtTarget = true;
            DEFENSE_TOWER1.PseudoKinematicFactor = 1.0f;
            DEFENSE_TOWER1.Hp = 150;
            DEFENSE_TOWER1.InitSkillTransit.Add(PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternB, false, false, false, false, false, false, false, false), PbSkillsOverride.DefenseTower1Beam1Id);
            DEFENSE_TOWER1.InitSkillTransit.Add(PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternB, false, false, false, false, true, false, false, false), PbSkillsOverride.DefenseTower1Beam1Id);
            DEFENSE_TOWER1.InitSkillTransit.Add(PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternB, true, false, false, false, false, false, false, false), PbSkillsOverride.DefenseTower1Beam1Id);

            /*
            [DemonFireSlime] DemonFireSlimeNpcReaction picks each root from the live target/threat state, so every
            root skill is bound for both the neutral and Walking encodings of the same pattern. Atk1 is the go-wild
            super tornado: only below20% HP, costs the entire 1000-point MP pool, and reuses the Atk4 cast clip
            through JoltCharacterAnimController. Cleave's blade clip moves to Atk6; the attached rotating FireBreath
            at Atk3 is the 300-MP front-incoming DragonPunch response. LeapSlam is split into two skills: Atk5 is the Ascending
            skill (frames138..144: wind-up/rise plus the upright apex pose) and the new Atk7 is the Descending
            skill (frames145..155: four descending frames + the retimed landing tail). The Demon reaction cancels
            Ascending into Descending when its active skill's vel_y <= 0. Atk7 uses a negative loop-state value19
            for its descending prefix (79+79+79+80 ms =317 ms ≈19 rdf) and anchors the 667 ms tail at rdf19 once
            GroundImpact stamps frames_in_ch_state. Opening-air falls longer than19 rdf loop the descent prefix.
            Ascending is also selected for non-Melee/non-TerrainMelee/non-Summon hostile bullets in vision: approaching
            ones while a live target is locked in front, plus any qualifying in-vision bullet regardless of heading or
            target lock; it costs 200 MP. The old PatternE CastSpell timed-bomb action is no longer bound or selected. The Atk1
            super is now the single DemonFireSlimeMagicTornado hit: non-colliding StartUp then Active GroundWave.
            */
            var DEMONFIRESLIME = underlying[PbPrimitivesOverride.SPECIES_DEMONFIRESLIME];
            // The Dimmed clip is the small slime; its footprint is roughly half the standing demon's width and
            // a bit taller than its own sprite (the reference uses 16x16 against a 32x60 standing body).
            DEMONFIRESLIME.DimmedCapsuleRadius = 18.0f;
            DEMONFIRESLIME.DimmedCapsuleHalfHeight = 18.0f;
            DEMONFIRESLIME.HasAwakingAnim = true;
            // "Dimmed" is 01_idle (6x100ms) and "Awaking" is 04_transform (32x100ms, 3.2s) in DemonFireSlime.aseprite;
            // character state counters are rdfs at 60 FPS, so the state must last 3.2*60 = 192 rdfs (not 320).
            DEMONFIRESLIME.AwakingFramesToRecover = 192;
            DEMONFIRESLIME.AwakingFramesInvincible = 192;
            // The Atk1 super spends the entire pool (MpDelta=1000). From zero, 120 MP every 75 rdf needs
            // nine ticks: depending on the existing countdown phase that is 601..675 rdf (>= 10.0 seconds).
            DEMONFIRESLIME.Mp = 1000;
            DEMONFIRESLIME.MpRegenPerInterval = 120;
            DEMONFIRESLIME.MpRegenInterval = 75;
            DEMONFIRESLIME.Atk1UsesMagazine = false;
            DEMONFIRESLIME.HpRatioThresholdToGoWild = 0.2f;
            DEMONFIRESLIME.Hp = 360; // half the base 720
            DEMONFIRESLIME.AlwaysDef1 = true;
            DEMONFIRESLIME.DefaultDef1Quota = 18; // 1.5x WOLVERINE1's 12
            DEMONFIRESLIME.Def1DamageYield = 0.9f; // match WOLVERINE1 so guarded hits still deal 90%
            DEMONFIRESLIME.DefaultDef1BrokenFramesToRecover = 3 * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS;
            DEMONFIRESLIME.InitSkillTransit.Add(PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternB, false, false, false, false, false, false, false, false), PbPrimitivesOverride.DemonFireSlimeCleave1Id);
            DEMONFIRESLIME.InitSkillTransit.Add(PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternB, false, false, false, false, true, false, false, false), PbPrimitivesOverride.DemonFireSlimeCleave1Id);
            DEMONFIRESLIME.InitSkillTransit.Add(PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternB, true, false, false, false, false, false, false, false), PbPrimitivesOverride.DemonFireSlimeCleave1Id);
            DEMONFIRESLIME.InitSkillTransit.Add(PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternDownB, false, false, false, false, false, false, false, false), PbPrimitivesOverride.DemonFireSlimeFireBreath1Id);
            DEMONFIRESLIME.InitSkillTransit.Add(PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternDownB, false, false, false, false, true, false, false, false), PbPrimitivesOverride.DemonFireSlimeFireBreath1Id);
            DEMONFIRESLIME.InitSkillTransit.Add(PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternF, false, false, false, false, false, false, false, false), PbSkillsOverride.DemonFireSlimeLeapSlam1Id);
            DEMONFIRESLIME.InitSkillTransit.Add(PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternF, false, false, false, false, true, false, false, false), PbSkillsOverride.DemonFireSlimeLeapSlam1Id);
            DEMONFIRESLIME.InitSkillTransit.Add(PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternInventorySlotC, false, false, false, false, false, false, false, false), PbSkillsOverride.DemonFireSlimeMagicFormation1Id);
            DEMONFIRESLIME.InitSkillTransit.Add(PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternInventorySlotC, false, false, false, false, true, false, false, false), PbSkillsOverride.DemonFireSlimeMagicFormation1Id);
            DEMONFIRESLIME.LoopingChStates.Add((int)CharacterState.Idle1, 0);
            DEMONFIRESLIME.LoopingChStates.Add((int)CharacterState.Walking, 0);
            DEMONFIRESLIME.LoopingChStates.Add((int)CharacterState.Atk7, -19);

            /*
            [Dying SFX] "SFXSourceAnimPool.CalcSfxName" returns "DyingSfxName" while "chd.ChState == Dying" and
            "SFXSourceAnimController" plays it as an anchored one-shot. Empty means silent. Humanoids share "Death1",
            beasts share "DeathBeast1", the Golem crumbles with "DeathRock1" and structures reuse "Explosion1".
            Species without an assignment (the test characters, ShieldGuard2 and DefenseTower1) stay silent.
            */
            var BLACKSABER2 = underlying[PbPrimitivesOverride.SPECIES_BLACKSABER2];
            var SHIELDGUARD1 = underlying[PbPrimitivesOverride.SPECIES_SHIELDGUARD1];
            var POLICEMAN1 = underlying[PbPrimitivesOverride.SPECIES_POLICEMAN1];
            var POLICEMAN2 = underlying[PbPrimitivesOverride.SPECIES_POLICEMAN2];
            var POLICEWOMAN1 = underlying[PbPrimitivesOverride.SPECIES_POLICEWOMAN1];
            var HEADQUARTER1 = underlying[PbPrimitivesOverride.SPECIES_HEADQUARTER1];

            /*
            [Kill drops] One weighted table per NPC species. "Pkts.None" is an ordinary candidate whose weight is the
            chance of a dry kill, so the per-kill drop rate is "1 - noneWeight / totalWeight" (see
            "BaseBattle::calcDeterministicExhaustedDropPkt", where index 0 of every resolved table is "None").

            The scaling follows combat role rather than being uniform:
            - trash melee (BlackSaber1/2, BlackThrower1) pays coin on 3 of 4 kills;
            - trash ranged (BlackShooter1/2) pays less coin but sometimes ammo, since ranged pressure is what drains it;
            - Bat1 is the cheapest and most numerous mob, so it pays on only 1 kill in 3;
            - Wolf1 is summoned by Wolverine1's super, and a coin faucet on a summon rewards farming that super,
              hence mostly "None" with an occasional heal;
            - Wolverine1 and Golem are the chapter's only DragonCrystal sources (Wolverine1 is a confirmed boss
              of DestroyedAvalon; Golem is a non-boss elite);
            - Headquarter1 is a structure and always pays, split between coin and one crystal;
            - Police/ShieldGuard are mid-role chaff.
            - every non-boss NPC also carries a FreezerBomb chance: the authored weights are scaled to total 100
              and "(pkts.FreezerBomb, N)" is appended -- weight 1 (about 1%) for the general roster, weight 5
              (exactly 5%) for the cheapest/most numerous mobs Bat1 and Wolf1. Acrobat1, which had no table,
              gets a FreezerBomb/None table. Bosses (Wolverine1, DemonFireSlime), Golem, the structures
              (Headquarter1, DefenseTower1) and the unused species stay without the bomb.

            [WARNING] Both peers resolve drops -- "calcDeterministicExhaustedDropPkt" runs client- and server-side and
            the resulting spawn lands in the rdf -- so this block MUST stay byte-identical to the copy of this file in
            the other tree ("frontend6/Assets/Scripts/JtsharedOverrides" and "backend/jtbattlesrv/JtsharedOverrides").
            */
            var pkts = primitiveConstsUnderlying.Pkts;

            // [M1-5] Fodder opener: BlackSaber1 is the first enemy and the first kill should be a one-hit
            // demonstration (Atk1 = 8). The 2-3-string / elite band is added separately in M2.
            BLACKSABER1.Hp = 8;
            BLACKSABER1.DropOptions = PbDropTable((pkts.Coin, 75u), (pkts.None, 25u), (pkts.FreezerBomb, 1u));
            BLACKSABER2.DropOptions = PbDropTable((pkts.Coin, 75u), (pkts.None, 25u), (pkts.FreezerBomb, 1u));
            BLACKTHROWER1.DropOptions = PbDropTable((pkts.Coin, 75u), (pkts.None, 25u), (pkts.FreezerBomb, 1u));

            BLACKSHOOTER1.DropOptions = PbDropTable((pkts.Coin, 50u), (pkts.None, 50u), (pkts.FreezerBomb, 1u));
            BLACKSHOOTER2.DropOptions = PbDropTable((pkts.Coin, 50u), (pkts.None, 50u), (pkts.FreezerBomb, 1u));

            BAT1.DropOptions = PbDropTable((pkts.Coin, 32u), (pkts.None, 63u), (pkts.FreezerBomb, 5u));
            // [M2-5] The shaft FireBats guard the climb before the roof exam and are easy to skip without a reward;
// make clearing them a rest-beat choice: a heal (HpSmall effective = 15 via PbPickablesOverride) or a coin, never a dry kill.
            FIRE_BAT1.DropOptions = PbDropTable((pkts.HpSmall, 50u), (pkts.Coin, 50u), (pkts.FreezerBomb, 1u));

            WOLF1.DropOptions = PbDropTable((pkts.HpSmall, 24u), (pkts.None, 71u), (pkts.FreezerBomb, 5u));

            SHIELDGUARD1.DropOptions = PbDropTable((pkts.Coin, 50u), (pkts.HpSmall, 25u), (pkts.None, 25u), (pkts.FreezerBomb, 1u));
            POLICEMAN1.DropOptions = PbDropTable((pkts.Coin, 75u), (pkts.None, 25u), (pkts.FreezerBomb, 1u));
            POLICEMAN2.DropOptions = PbDropTable((pkts.Coin, 75u), (pkts.None, 25u), (pkts.FreezerBomb, 1u));
            POLICEWOMAN1.DropOptions = PbDropTable((pkts.Coin, 50u), (pkts.HpSmall, 25u), (pkts.None, 25u), (pkts.FreezerBomb, 1u));
            underlying[PbPrimitivesOverride.SPECIES_ACROBAT1].DropOptions = PbDropTable((pkts.FreezerBomb, 1u), (pkts.None, 99u));
            // Police pistol attacks do not telegraph an aiming ray.
            POLICEMAN1.AimingRayAtTarget = false;
            POLICEMAN2.AimingRayAtTarget = false;
            POLICEWOMAN1.AimingRayAtTarget = false;

            WOLVERINE1.DropOptions = PbDropTable((pkts.DragonCrystal, 1u), (pkts.Coin, 2u), (pkts.HpSmall, 1u), (pkts.None, 2u));
            GOLEM.DropOptions = PbDropTable((pkts.DragonCrystal, 1u), (pkts.Coin, 4u), (pkts.None, 2u));
            DEMONFIRESLIME.DropOptions = PbDropTable((pkts.DragonCrystal, 1u), (pkts.Coin, 4u), (pkts.HpSmall, 1u), (pkts.None, 2u));

   HEADQUARTER1.DropOptions = PbDropTable((pkts.Coin, 4u), (pkts.DragonCrystal, 1u));
   
   BLADEGIRL.DyingSfxName = "Death1";
            BOUNTYHUNTER.DyingSfxName = "Death1";
            RED_RIDINGHOOD.DyingSfxName = "Death1";
            BAT1.DyingSfxName = "DeathBeast1";
            BLACKTHROWER1.DyingSfxName = "Death1";
            BLACKSABER1.DyingSfxName = "Death1";
            BLACKSABER2.DyingSfxName = "Death1";
            BLACKSHOOTER1.DyingSfxName = "Death1";
            BLACKSHOOTER2.DyingSfxName = "Death1";
            WOLF1.DyingSfxName = "DeathBeast1";
            WOLVERINE1.DyingSfxName = "DeathBeast1";
            GOLEM.DyingSfxName = "DeathRock1";
            DEMONFIRESLIME.DyingSfxName = "DeathBeast1";
            SHIELDGUARD1.DyingSfxName = "Death1";
            POLICEMAN1.DyingSfxName = "Death1";
            POLICEMAN2.DyingSfxName = "Death1";
            POLICEWOMAN1.DyingSfxName = "Death1";
            HEADQUARTER1.DyingSfxName = "Explosion1";

            /*
            [2026-12-27] Trash NPC vision-search cadence. The field is the "pow2 minus 1" mask tested against
            "frames_in_ch_state" by the NPC reaction ("0 == (mask & frames)"): the base immediate value 0 searches
            every rdf, while mask 1 searches every 2 rdf (33 ms at 60 Hz). Double that interval for every trash mob
            so denser packs do not re-run the vision search / acquire on every single frame. Bosses and elites
            (Wolverine1, DemonFireSlime, Golem), structures and story-only NPCs keep their existing cadence.
            Both the unsigned and signed copies must be set: the config serializes the unsigned one and the
            runtime reaction reads the signed one.
            */
            var trashVisionSearchSpecies = new uint[] {
                PbPrimitivesOverride.SPECIES_BAT1,
                PbPrimitivesOverride.SPECIES_FIRE_BAT1,
                PbPrimitivesOverride.SPECIES_BLACKTHROWER1,
                PbPrimitivesOverride.SPECIES_BLACKSABER1,
                PbPrimitivesOverride.SPECIES_BLACKSABER2,
                PbPrimitivesOverride.SPECIES_BLACKSHOOTER1,
                PbPrimitivesOverride.SPECIES_BLACKSHOOTER2,
                PbPrimitivesOverride.SPECIES_WOLF1,
                PbPrimitivesOverride.SPECIES_SHIELDGUARD1,
                PbPrimitivesOverride.SPECIES_POLICEMAN1,
                PbPrimitivesOverride.SPECIES_POLICEMAN2,
                PbPrimitivesOverride.SPECIES_POLICEWOMAN1,
                PbPrimitivesOverride.SPECIES_ACROBAT1,
            };
            foreach (var trashSpeciesId in trashVisionSearchSpecies) {
                var trashCh = underlying[trashSpeciesId];
                trashCh.VisionSearchIntervalPow2Minus1U = 2u * PbPrimitivesOverride.VISION_SEARCH_INTERVAL_IMMEDIATE_U - 1u; // 2 rdf
                trashCh.VisionSearchIntervalPow2Minus1 = 2 * (int)PbPrimitivesOverride.VISION_SEARCH_INTERVAL_IMMEDIATE_U - 1; // 2 rdf
            }

            var ACROBAT1 = underlying[PbPrimitivesOverride.SPECIES_ACROBAT1];
            // Standing capsule half-height halved from 20.8 px to 10.4 px (still canvas pixels before rectifyByPPU).
            ACROBAT1.CapsuleHalfHeight = 16.0f * 0.65f;
            // "calcChdShapeByChState" uses the default capsule for grounded Atked1 and the shrinked capsule for
            // airborne Atked1. Keep them equal (both 10.4) or every ground-contact flip resizes the capsule and
            // the hit-stunned Acrobat jitters LAND<->AIRBORNE.
            ACROBAT1.ShrinkedCapsuleHalfHeight = ACROBAT1.CapsuleHalfHeight;
            // InAirIdle1ByJump/NoJump are looping clips in the FBX, but they are neither in LoopingChStates nor in
            // INTERRUPT_WAIVE_SET. The controller clamps normalizedTime to 1 after one pass, so they would freeze
            // after 0.375 s / 0.075 s in the air. Loop them modulo clip length (offset 0), like other species' holds.
            ACROBAT1.LoopingChStates.Add((int)CharacterState.InAirIdle1ByJump, 0);
            ACROBAT1.LoopingChStates.Add((int)CharacterState.InAirIdle1NoJump, 0);
            // PatternB (Atk1) is Acrobat1's ThunderBolt three-hit super (Starter -> Striker -> Hopper); it is
            // Acrobat-specific, so BlackShooter1 and RedRidinghood keep their shared rapid-fire skill.
            ACROBAT1.InitSkillTransit[PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternB, false, false, false, false, false, false, false, false)] = PbPrimitivesOverride.ThunderBoltId;
            ACROBAT1.InitSkillTransit[PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternB, false, false, false, false, true, false, false, false)] = PbPrimitivesOverride.ThunderBoltId;
            ACROBAT1.InitSkillTransit[PbBuilders.EncodePatternForInitSkill(primitiveConstsUnderlying.PatternB, true, false, false, false, false, false, false, false)] = PbPrimitivesOverride.ThunderBoltId;

            /*
            [In-place HP bar] The floating damage bar is sized at 100 HP per 32 px, so the low-HP species below would
            show only a 2-19 px sliver. Hide it for them and let hit sparks, hitstop and the death animation carry
            the hit feedback. "hide_inplace_hp_bar" is presentation-only and does not affect the simulation. Bosses
            already use the top-centre heading, and the 150+ HP units (Police, DefenseTower1, DemonFireSlime,
            IroncladCrab, Golem) keep the bar as their only HP readout. ShieldGuard1 keeps it too: its Def1 guard
            state is drawn as a shield beside the bar, so the bar must be there to carry it.
            */
            BAT1.HideInplaceHpBar = true;
            FIRE_BAT1.HideInplaceHpBar = true;
            BLACKSABER1.HideInplaceHpBar = true;
            BLACKSABER2.HideInplaceHpBar = true;
            BLACKTHROWER1.HideInplaceHpBar = true;
            BLACKSHOOTER1.HideInplaceHpBar = true;
            BLACKSHOOTER2.HideInplaceHpBar = true;
            WOLF1.HideInplaceHpBar = true;
            ACROBAT1.HideInplaceHpBar = true;

            rectifyByPPU();

            foreach (var ch in underlying.Values) {
                if (ch.IsTestCh) {
                    continue;
                }
                speciesNameToCharacterConfig.Add(ch.SpeciesName, ch);
            }

            _initialized = true;
            return _initialized;
        }

        /*
        Builds one kill-drop table from "(pickup type, weight)" pairs. Weights are relative integers, so only their
        ratios matter, and a table without a "Pkts.None" pair drops on every kill. Kept as pairs instead of a
        Dictionary so the authored order -- which is the index order the engine uses -- is explicit.
        */
        private static DropOptionList PbDropTable(params (uint PickupType, uint Weight)[] pairs) {
            var table = new DropOptionList();
            foreach (var pair in pairs) {
                table.Entries.Add(new DropOption { PickupType = pair.PickupType, Weight = pair.Weight });
            }
            return table;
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

                /*
                [WARNING] The multipart fields are authored in the same pixel units as "CapsuleRadius" & friends, so
                they MUST be rectified too -- otherwise e.g. the Golem's core capsule offset (148) and part boxes
                (y up to 220) stay in pixels while the capsule becomes 1.25 world units, producing a ~200-unit-tall
                collider that spawns inside the terrain and gets ejected skywards (invisible character).
                */
                ch.CoreCapsuleOffsetY /= DEFAULT_PIXELS_PER_UNIT;
                foreach (var part in ch.Parts) {
                    part.JointOffsetX /= DEFAULT_PIXELS_PER_UNIT;
                    part.JointOffsetY /= DEFAULT_PIXELS_PER_UNIT;
                    part.JointOffsetZ /= DEFAULT_PIXELS_PER_UNIT;
                    part.BoxHalfSizeX /= DEFAULT_PIXELS_PER_UNIT;
                    part.BoxHalfSizeY /= DEFAULT_PIXELS_PER_UNIT;
                    part.ShapeOffsetX /= DEFAULT_PIXELS_PER_UNIT;
                    part.ShapeOffsetY /= DEFAULT_PIXELS_PER_UNIT;
                    part.ShapeOffsetZ /= DEFAULT_PIXELS_PER_UNIT;
                    part.GaitMaxXOffset /= DEFAULT_PIXELS_PER_UNIT;
                }
            }
        }
    }
}
