using jtshared;
using static JoltCSharp.PbPrimitivesOverride;
namespace JoltCSharp {
    public class PbSkillsOverride : PbSkills {
        public static float cDeg2Rad = (System.MathF.PI / 180.0f);
        public static System.Numerics.Quaternion cTurn75DegsWrtZAxis = System.Numerics.Quaternion.CreateFromAxisAngle(System.Numerics.Vector3.UnitZ, cDeg2Rad * 75);
        // [BladeGirl] The 4th ground combo hit, bound to the "Atk4" tag of "BladeGirl.aseprite".
        // [WARNING] "PbPrimitives.BladeGirlGroundSuperSlashId == 4" is a DIFFERENT reservation and still unused; ids 1..13 are taken, hence 14.
        // Declared here (rather than in "PbPrimitives") so that adding the skill doesn't need a rebuild of "joltc.dll".
        public static uint BladeGirlGroundSlash4Id = 14;
        // [Wolf1] The summoned wolf's own ground slash, cloned from BlackSaber1's below; ids 1..14 are taken.
        public static uint Wolf1GroundSlash1Id = 15;
        // [DefenseTower1] The vision-guided dark beam fired from the emitter head; ids 1..15 and 9001 are taken, and
        // "PbPrimitives.AdhocBombId == 1042" is the last base reservation below this block (the FreezerBomb clone
        // takes 1061), hence 1043.
        public static uint DefenseTower1Beam1Id = 1043;
        // [RedRidinghood] Slide/dash movement skills cloned from BladeGirl's movement skills; ids 1..15, 1024..1048
        // and 9001 are taken, hence 1049..1051.
        public static uint RedRidinghoodSlidingId = 1049;
        public static uint RedRidinghoodDashingId = 1050;
        public static uint RedRidinghoodInAirDashingId = 1051;
        // [DemonFireSlime] Low-HP magic formation and the split leap-slam; 1..15, 1024..1048 and 9001 are taken.
        public static uint DemonFireSlimeMagicFormation1Id = 1052;
        public static uint DemonFireSlimeLeapSlam1Id = 1053;
        public static uint DemonFireSlimeLeapSlamDescending1Id = 1055;
        // [RedRidinghood] Air-combo melee follow-up, bound to "InAirAtk2"; ids up to 1055 and 9001 are taken.
        public static uint RedRidinghoodAirMeleeId = 1056;
        // [RedRidinghood] The rest of the air pistol string split out of "InAirAtk1", bound to "Atk4"/"Atk5"/"Atk6";
        // ids up to 1056, 1057 ("ThunderBoltId"), 1061 ("AdhocFreezerBombId") and 9001 are taken, hence 1058..1060.
        public static uint RedRidinghoodPistolAirAtk4Id = 1058;
        public static uint RedRidinghoodPistolAirAtk5Id = 1059;
        public static uint RedRidinghoodPistolAirAtk6Id = 1060;
        /////////////////////////////////////////////////////////////////////////////////////////
        public PbSkillsOverride(PrimitiveConsts primitiveConsts) : base(primitiveConsts) {
        }
        public static PbSkillsOverride Instance {
            get {
                if (null != _instance) {
                    return _instance;
                }
                lock (_padLock) {
                    if (null == _instance) {
                        _instance = new PbSkillsOverride(PbPrimitivesOverride.Instance.getUnderlying());
                    }
                }
                return _instance;
            }
        }
        ////////////////////////////////////////////////////////////////////////////////////////
        private static PbSkillsOverride _instance = null;
        private static readonly object _padLock = new object();
        private bool _initialized = false;
        protected override bool lazyInit() {
            if (_initialized) {
                return true;
            }
            bool res = base.lazyInit();
            // [BladeGirl] Each "Atk*" tag of "BladeGirl.aseprite" gets a 2D hitbox fitted to the slash arc of its FIRST ACTIVE frame,
            // i.e. the frame where the bright red arc first shows up ("Atk1"->f34, "Atk2"->f38, "Atk3"->f44, "CrouchAtk1"->f134, "InAirAtk1"->f108, "Atk6"->f137, "Atk7"->f143).
            // The box is the rectangle that covers the most "slash red" arc pixels while keeping slash-red / box-area >= 75% (found by exhaustive rectangle search),
            // where slash-red is the whole 4-tone arc palette (#e43b44, #9e2835, #743f39, #3f2832, L1 distance <= 60) -- so it stays on the arc and out of transparent/black/body pixels.
            // A minimum box height of 10px is enforced so the low crouch slash cannot collapse into a 1-2px strip.
            // Values are canvas pixels relative to that frame's pivot ("Pivot Space = Local" + "Bottom Center" -> the frame's content bottom-centre);
            // "rectifyByPPU" below converts them to world units.
            var BladeGirlGroundSlash1 = underlying[PbPrimitivesOverride.BladeGirlGroundSlash1Id];
            var BladeGirlGroundSlash1Hit1 = BladeGirlGroundSlash1.Hits[0];
            var BladeGirlDiverImpact = underlying[PbPrimitivesOverride.BladeGirlDiverImpactId];
            var BladeGirlDiverImpactHit1 = BladeGirlDiverImpact.Hits[0];
            // New skill definition
            // Fine tune
            BladeGirlDiverImpactHit1.Damage = 4;
            BladeGirlDiverImpactHit1.HitboxOffsetX = 17.5f; // "Atk7" f143: loose-red box 56..84 x 37..84 (1045 px, 75.1%)
            BladeGirlDiverImpactHit1.HitboxOffsetY = 27f;
            BladeGirlDiverImpactHit1.HitboxHalfSizeX = 14.5f;
            BladeGirlDiverImpactHit1.HitboxHalfSizeY = 24f;
            BladeGirlDiverImpactHit1.SelfLockVelY = -32.0f * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS;
            BladeGirlDiverImpactHit1.HitSfxName = "SlashHit1";
            BladeGirlDiverImpactHit1.CharacterEmitSfxName = "Whoosh1";
            BladeGirlDiverImpactHit1.RemainsUponHit = false;
            BladeGirlDiverImpactHit1.MhType = MultiHitType.FromGroundImpact;
            BladeGirlDiverImpactHit1.MeleeHitSelfStunFrames = PbPrimitivesOverride.DEFAULT_MELEE_HIT_SELF_STUN_FRAMES;
            BladeGirlDiverImpactHit1.HitVfxAnimName = "MeleeSlashDive"; // downward ground-slam burst, see "MeleeSlash*.aseprite"
            /*
            [BladeGirl] GroundImpact's shockwave follows hit 1 through "MhType=FromGroundImpact":
            the landing stamp retires hit 1 and its vanish path spawns hit 2 immediately while the
            caster stays in the normal cooldown. Both reference frames are 16x16 PNGs; their union of
            opaque pixels is x=0..16, y=4..16 (top-left origin), i.e. 16x12 bottom-centred
            -> centre offsetY=6, half-size 8x6. "GroundImpact.aseprite" uses the hitbox centre as its sprite pivot.
            */
            var BladeGirlGroundWave = new BulletConfig(BladeGirlDiverImpactHit1) {
                StartupFrames = 0,
                StartupInvincibleFrames = 0,
                ActiveFrames = 640,
                CooldownFrames = 0,
                HitStunFrames = 35,
                BlockStunFrames = 12,
                Damage = 2,
                PushbackVelX = PbPrimitivesOverride.Instance.getUnderlying().NoLockVel,
                PushbackVelY = PbPrimitivesOverride.Instance.getUnderlying().NoLockVel,
                SelfLockVelX = PbPrimitivesOverride.Instance.getUnderlying().NoLockVel,
                SelfLockVelY = PbPrimitivesOverride.Instance.getUnderlying().NoLockVel,
                SelfLockVelYWhenFlying = PbPrimitivesOverride.Instance.getUnderlying().NoLockVel,
                HitboxOffsetX = 0f,
                HitboxOffsetY = 6f,
                HitboxHalfSizeX = 8f,
                HitboxHalfSizeY = 6f,
                Speed = 3.0f * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS,
                GravityFactor = 1.0f,
                Hardness = 5,
                GuardBreakerExtraHitCnt = 0,
                BType = BulletType.GroundWave,
                MhType = MultiHitType.None,
                GroundImpactMeleeCollision = false,
                RemainsUponHit = false,
                NoHitAnim = true, // No hit-confirm sprite for the shockwave; it only deals damage.
                MeleeHitSelfStunFrames = 0,
                EmissionInduced = false,
                SimultaneousMultiHitCnt = 0,
                AnimName = "GroundImpact",
                HitVfxAnimName = "MeleeSlash1",
            };
            BladeGirlDiverImpact.AddHit(BladeGirlGroundWave);
            BladeGirlGroundSlash1Hit1.Damage = 8;
            // [M2-4] Atk1 must be able to make ordinary trash flinch (the old hardness 5 bounced off hardness-6
            // trash, so the first hit landed without a reaction). The boss stays at hardness 8 and still ignores
            // this; only the Armour + super finisher blow-up rule staggers it.
            BladeGirlGroundSlash1Hit1.Hardness = 6;
            BladeGirlGroundSlash1Hit1.HitboxOffsetX = 24.5f; // "Atk1" f34: loose-red box 53..86 x 38..76 (995 px, 75.0%)
            BladeGirlGroundSlash1Hit1.HitboxOffsetY = 30.5f;
            BladeGirlGroundSlash1Hit1.HitboxHalfSizeX = 17f;
            BladeGirlGroundSlash1Hit1.HitboxHalfSizeY = 19.5f;
            BladeGirlGroundSlash1Hit1.HitSfxName = "SlashHit1";
            BladeGirlGroundSlash1Hit1.CharacterEmitSfxName = "Whoosh1";
            BladeGirlGroundSlash1Hit1.MeleeHitSelfStunFrames = 0;
            // renders correctly, the path is fine and the new sparks' look is the problem; if it renders wrong,
            // the hit-copy path itself is the problem. Revert to "MeleeSlash1" afterwards.
            BladeGirlGroundSlash1Hit1.HitVfxAnimName = "MeleeSlash1"; // see "MeleeSlash*.aseprite"
            // [COMBO READ] The hit VFX must outlive the combo string: "HitAnimRdfCnt" caps the Hit-state bullet
            // (BaseBattle::isBulletAlive), so a 2.0s spark needs > 120 rdfs at 60fps. Hit1 2.0s -> 130, Hit2 1.9s -> 125.
            BladeGirlGroundSlash1Hit1.HitAnimRdfCnt = 34; // cloned from "MeleeSlash2" for repaint (0.448s clip == 27 rdf)
            var BladeGirlGroundSlash2 = underlying[PbPrimitivesOverride.BladeGirlGroundSlash2Id];
            var BladeGirlGroundSlash2Hit1 = BladeGirlGroundSlash2.Hits[0];
            BladeGirlGroundSlash2Hit1.Damage = 10;
            BladeGirlGroundSlash2Hit1.HitboxOffsetX = 17.5f; // "Atk2" f38: loose-red box 56..84 x 37..84 (1045 px, 75.1%)
            BladeGirlGroundSlash2Hit1.HitboxOffsetY = 27f;
            BladeGirlGroundSlash2Hit1.HitboxHalfSizeX = 14.5f;
            BladeGirlGroundSlash2Hit1.HitboxHalfSizeY = 24f;
            BladeGirlGroundSlash2Hit1.HitSfxName = "SlashHit1";
            BladeGirlGroundSlash2Hit1.CharacterEmitSfxName = "Whoosh1";
            BladeGirlGroundSlash2Hit1.StartupFrames = 6;
            BladeGirlGroundSlash2Hit1.ActiveFrames = 8;
            BladeGirlGroundSlash2Hit1.CooldownFrames = 8;
            BladeGirlGroundSlash2Hit1.HitAnimRdfCnt = 64; // 0.896s (3 bloom + 10 hold + 34 fade)
            BladeGirlGroundSlash2Hit1.HitVfxAnimName = "MeleeSlash2"; // rising diagonal spark
            BladeGirlGroundSlash2.RecoveryFrames = BladeGirlGroundSlash2Hit1.StartupFrames + BladeGirlGroundSlash2Hit1.ActiveFrames + BladeGirlGroundSlash2Hit1.CooldownFrames;
            BladeGirlGroundSlash2.RecoveryFramesOnBlock = BladeGirlGroundSlash2Hit1.StartupFrames + BladeGirlGroundSlash2Hit1.ActiveFrames + BladeGirlGroundSlash2Hit1.CooldownFrames;
            BladeGirlGroundSlash2.RecoveryFramesOnHit = BladeGirlGroundSlash2Hit1.StartupFrames + BladeGirlGroundSlash2Hit1.ActiveFrames + BladeGirlGroundSlash2Hit1.CooldownFrames;
            var BladeGirlGroundSlash3 = underlying[PbPrimitivesOverride.BladeGirlGroundSlash3Id];
            var BladeGirlGroundSlash3Hit1 = BladeGirlGroundSlash3.Hits[0];
            BladeGirlGroundSlash3Hit1.HitboxOffsetX = 23f; // "Atk3" f44: loose-red box 60..87 x 32..81 (1056 px, 75.4%)
            BladeGirlGroundSlash3Hit1.HitboxOffsetY = 31f;
            BladeGirlGroundSlash3Hit1.HitboxHalfSizeX = 14f;
            BladeGirlGroundSlash3Hit1.HitboxHalfSizeY = 25f;
            BladeGirlGroundSlash3Hit1.HitSfxName = "SlashHit1";
            BladeGirlGroundSlash3Hit1.CharacterEmitSfxName = "Whoosh2";
            BladeGirlGroundSlash3Hit1.MeleeHitSelfStunFrames = (PbPrimitivesOverride.BATTLE_DYNAMICS_FPS / 12);
            BladeGirlGroundSlash3Hit1.StartupFrames = 18;
            BladeGirlGroundSlash3Hit1.ActiveFrames = 16;
            BladeGirlGroundSlash3Hit1.HitAnimRdfCnt = 34; // 0.416s (4 attack + 8 hold + 14 fade)
            BladeGirlGroundSlash3Hit1.HitVfxAnimName = "MeleeSlash3"; // heavy centre-dense spark
            BladeGirlGroundSlash3.RecoveryFrames = BladeGirlGroundSlash3Hit1.StartupFrames + BladeGirlGroundSlash3Hit1.ActiveFrames + BladeGirlGroundSlash3Hit1.CooldownFrames;
            BladeGirlGroundSlash3.RecoveryFramesOnBlock = BladeGirlGroundSlash3Hit1.StartupFrames + BladeGirlGroundSlash3Hit1.ActiveFrames + BladeGirlGroundSlash3Hit1.CooldownFrames;
            BladeGirlGroundSlash3.RecoveryFramesOnHit = BladeGirlGroundSlash3Hit1.StartupFrames + BladeGirlGroundSlash3Hit1.ActiveFrames + BladeGirlGroundSlash3Hit1.CooldownFrames;
            var BladeGirlAirSlash1 = underlying[PbPrimitivesOverride.BladeGirlAirSlash1Id];
            var BladeGirlAirSlash1Hit1 = BladeGirlAirSlash1.Hits[0];
            BladeGirlAirSlash1Hit1.Damage = 8;
            BladeGirlAirSlash1Hit1.HitboxOffsetX = 17f; // "InAirAtk1" f108: loose-red box 45..82 x 5..68 (1824 px, 75.0%)
            BladeGirlAirSlash1Hit1.HitboxOffsetY = 36f;
            BladeGirlAirSlash1Hit1.HitboxHalfSizeX = 19f;
            BladeGirlAirSlash1Hit1.HitboxHalfSizeY = 32f;
            BladeGirlAirSlash1Hit1.HitSfxName = "SlashHit1";
            BladeGirlAirSlash1Hit1.CharacterEmitSfxName = "Whoosh2";
            BladeGirlAirSlash1Hit1.RemainsUponHit = false;
            BladeGirlAirSlash1Hit1.MeleeHitSelfStunFrames = PbPrimitivesOverride.DEFAULT_MELEE_HIT_SELF_STUN_FRAMES;
            BladeGirlAirSlash1Hit1.HitVfxAnimName = "MeleeSlashAir"; // down-forward diagonal spark
            var BladeGirlCrouchSlash1 = underlying[PbPrimitivesOverride.BladeGirlCrouchSlashId];
            var BladeGirlCrouchSlash1Hit1 = BladeGirlCrouchSlash1.Hits[0];
            BladeGirlCrouchSlash1Hit1.HitboxOffsetX = 27f; // "CrouchAtk1" f134: loose-red box 68..97 x 67..80 (319 px, 76.0%)
            BladeGirlCrouchSlash1Hit1.HitboxOffsetY = 14f;
            BladeGirlCrouchSlash1Hit1.HitboxHalfSizeX = 15f;
            BladeGirlCrouchSlash1Hit1.HitboxHalfSizeY = 7f;
            BladeGirlCrouchSlash1Hit1.HitVfxAnimName = "MeleeSlashCrouch"; // low wide-thin spark
            var BladeGirlDragonPunch = underlying[PbPrimitivesOverride.BladeGirlDragonPunchId];
            var BladeGirlDragonPunchHit1 = BladeGirlDragonPunch.Hits[0];
            BladeGirlDragonPunchHit1.HitboxOffsetX = 15.5f; // "Atk6" f137: loose-red box 44..80 x 1..71 (1976 px, 75.2%)
            BladeGirlDragonPunchHit1.HitboxOffsetY = 37.5f;
            BladeGirlDragonPunchHit1.HitboxHalfSizeX = 18.5f;
            BladeGirlDragonPunchHit1.HitboxHalfSizeY = 35.5f;
            BladeGirlDragonPunchHit1.HitVfxAnimName = "MeleeSlashPunch"; // rising vertical pillar spark
            // [BladeGirl] "Atk4" -- the 4th ground combo hit, a 4-hit spinning finisher.
            /*
            The "Atk4" tag of "BladeGirl.aseprite" is 10 frames / 1200 ms (== 72 rdf @60fps) and reads as FOUR strikes:
            - hits[0] f83 (t = 200 ms == 12 rdf): the huge low cleave;
            - hits[1] f85 (t = 400 ms == 24 rdf): the first pass of the whirling blade -- its crescent marks stack up around the
              blade tip (canvas 37..97 x 59..83), and the slash mask only shares 16% of its pixels with f84's, i.e. the trail has
              swept on;
            - hits[2] f87 (t = 600 ms == 36 rdf): the second pass -- the marks have swept all the way round to her left
              (canvas 21..92 x 57..76) while her body has already turned its back to the camera;
            - hits[3] f88 (t = 700 ms == 42 rdf): the returning cut that lands the spin;
            f84/f86 are the in-between trail positions of that same whirl (no new cut), and f90 (the 300 ms hold) is the plain
            "Idle1" pose.
            HOW THE FOUR STRIKES ARE SCHEDULED IN THIS ENGINE (see "BaseBattle::addNewCharacterBulletToNextFrame"):
            "SimultaneousMultiHitCnt" on "hits[i]" creates "hits[i+1]" within the SAME RenderFrame (3 / 2 / 1 / 0 below), so the
            whole 4-hit string is spawned by the cast itself. Every "StartupFrames" is therefore ABSOLUTE from the cast rdf: a
            bullet's first Active rdf is "castRdf + StartupFrames + 1", i.e. 12 / 23 / 35 / 41 -> 13 / 24 / 36 / 42 (f83/f85/f87/f88).
            All four carry "MhType = None": nothing waits for a previous hit to connect, so the cadence is exact and is the same
            on hit and on whiff.
            [HISTORY] This skill used to chain "FromPrevHitActualOrActiveTimeUp" instead. That idiom cannot work here, and the
            reason is worth keeping: the successor is only created when the predecessor vanishes, but "isBulletAlive" culls a
            bullet at "originatedRenderFrameId + StartupFrames + ActiveFrames + CooldownFrames", i.e. the bullet is gone at
            rdf "originated + Startup + Active + Cooldown", while "elapse1RdfForBl" only reaches "Active -> Vanishing" one rdf
            later (it needs the bullet present at "originated + Startup + Active + 2"). With "CooldownFrames == 1" the cull wins
            by exactly one rdf, so a whiffed stage never chained: measured in PlayMode, a full 72-rdf cast emitted only
            "hits[0]" (1 of 4 bullets) and hits[1..3] never existed.
            "EmissionInduced" MUST be set on ALL FOUR hits, not only on the later ones: the cast sets
            "chd.active_skill_hit = 1 + hits[0].SimultaneousMultiHitCnt" (== 4) while the four bullets carry "active_skill_hit"
            1..4, and "postPhysicsUpdateMTBarrier2" force-vanishes a Melee bullet whose "active_skill_hit" differs from the
            offender's current one unless "emission_induced" is set. Without it hits[0..2] die on the first rdf after the cast
            (hits[3] happens to match 4 and would survive either way).
            "CooldownFrames" on hits[0..2] is nothing but the lifetime tail now (it is only read by "isBulletAlive"): keep it
            >= 2 so the bullet survives its own active window, and >= 3 so a whiffed stage still reaches its Vanishing clip
            (that clip is the impact spark). It is NOT a delay between hits, and it does NOT consume the skill's recovery --
            "Skill.RecoveryFrames" does that.
            "SelfLockVel" and "OmitSoftPushback" are BOTH read through "chd.active_skill_hit", and a burst pins that to
            "1 + hits[0].SimultaneousMultiHitCnt" (== 4) for the whole skill: "BaseBattle::processDelayedBulletSelfVel" takes
            the self-lock from "hits[3]" only (one shot, at "frames_in_ch_state == 0", i.e. the cast rdf), and
            "BaseBattle::validateLhsCharacterContact" likewise looks up "hits[3]"'s config when deciding whether to reject the
            character-vs-character contact. "hits[0..2]"'s values are therefore inert here.
            "applySkillById" arms "frames_to_omit_soft_pushback" from "Skill.recovery_frames" at the cast, reading the flag
            of "hits[effActiveSkillHit - 1]" == "hits[3]": only the last hit's "OmitSoftPushback = true" takes effect, and it
            keeps the flag active from the 0-th startup frame (frames_in_ch_state == 0) through the whole 72-rdf skill.
            The last two hits (hits[2] and hits[3]) carry "OmitSoftPushback = true"; hits[0..1] stay false.
            The lunge is 2.4 * BATTLE_DYNAMICS_FPS == 144 px/s == 4.5 world units/s (2x the previous 1.2): that forward drive
            is what lets her slide THROUGH an enemy while "OmitSoftPushback" is in effect.
            "Skill.RecoveryFrames" == the clip length in rdf (1200 ms), the same way the other "Atk*" skills are tuned
            (e.g. "Atk3": 18 + 16 + 25 == 59 rdf == 981 ms == its clip length).
            Hitbox numbers are CANVAS PIXELS relative to the pivot of the frame in question. This aseprite asset is imported with
            "Pivot Space = Local" + "Bottom Center", i.e. the pivot is each frame's CONTENT bottom-centre (verified against the
            already-shipped "Atk1/Atk2/Atk3/Atk7" numbers), and "rectifyByPPU" below converts them to world units.
            */
            var BladeGirlGroundSlash4 = new Skill {
                Id = BladeGirlGroundSlash4Id,
                RecoveryFrames = 72, // 1200 ms == the whole "Atk4" clip
                RecoveryFramesOnBlock = 72,
                RecoveryFramesOnHit = 72,
                InvocationType = SkillInvocation.RisingEdge,
                // The importer generates one AnimationClip per tag (filename == tag name) and "JoltCharacterAnimController" binds them
                // to "CharacterState" with "Enum.TryParse(clip.name)", so "CharacterState.Atk4" already resolves to the "Atk4" clip.
                BoundChState = CharacterState.Atk4,
                // [BladeGirl] "Atk4" IS her super attack, hence gated by "SuperAtkGauge" instead of "MpDelta" -- exactly like "Wolverine1Summon1".
                // See "PbCharactersOverride" for the capacity side ("GaugedMagazineIv", quota cap 3, "GaugeRequired == 100").
                SuperAtkGaugeDelta = 1,
            };
            var BladeGirlGroundSlash4Hit1 = new BulletConfig(BladeGirlGroundSlash3Hit1)
                .SetStartupFrames(12)   // absolute from the cast: first Active rdf == 12 + 1 == 13 (f83, 200 ms)
                .SetActiveFrames(2)     // the hit window, i.e. Active on 3 rdfs (castRdf + 13..15)
                .SetCooldownFrames(3)   // lifetime tail only, see the note above
                .SetDamage(10)
                .SetMeleeHitSelfStunFrames(PbPrimitivesOverride.BATTLE_DYNAMICS_FPS / 12) // the same feedback as "Atk3"
                                                                                          // "f83": bright slash arc 42..100 x 64..81, pivot == (55.5, 87). NOTE: the arc is much thinner than "Atk1/2/3"'s,
                                                                                          // so the strict "slash-red/box-area >= 75%" fit would collapse to its dense right tip (68..97 x 67..80). The box
                                                                                          // below covers the whole visible sweep instead, which is what the cleave should actually hit.
                .SetHitboxOffsets(15.5f, 15f)
                .SetHitboxHalfSizes(29f, 9f)
                .SetPushbacks(0.5f * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS, PbPrimitivesOverride.Instance.getUnderlying().NoLockVel)
                // 2x the previous lunge (2.0 -> 4.0): the forward drive that carries her THROUGH an enemy, see the
                // "SelfLockVel / OmitSoftPushback" note above.
                .SetSelfLockVel(4.0f * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS, PbPrimitivesOverride.Instance.getUnderlying().NoLockVel, PbPrimitivesOverride.Instance.getUnderlying().NoLockVel)
                .SetOmitSoftPushback(false)
                .SetRemainsUponHit(true)
                .SetEmissionInduced(true) // [WARNING] MANDATORY on this one too -- without it "postPhysicsUpdateMTBarrier2" force-vanishes hits[0] on the first rdf after the cast (the cast pins "active_skill_hit" to 4, and 1 != 4)
                .SetMhType(MultiHitType.None)
                .SetSimultaneousMultiHitCnt(3); // also create hits[1..3] within this SAME RenderFrame
            // The spin ticks share one light crescent spark; "Hit2/Hit3" inherit this via the BulletConfig copy constructor.
            BladeGirlGroundSlash4Hit1.HitVfxAnimName = "MeleeSlashSpin";
            var BladeGirlGroundSlash4Hit2 = new BulletConfig(BladeGirlGroundSlash4Hit1)
                .SetStartupFrames(23)   // absolute: first Active rdf == 23 + 1 == 24 (f85, 400 ms)
                .SetActiveFrames(2)
                .SetCooldownFrames(3)
                .SetDamage(6)
                .SetHitStunFrames(18) // spin ticks must not stun-lock as long as the finisher
                .SetMeleeHitSelfStunFrames(0)
                // "f85": bright crescent marks 37..97 x 59..83, pivot == (62, 87) -- the whirl's first pass in front of her.
                .SetHitboxOffsets(5f, 16.5f)
                .SetHitboxHalfSizes(30f, 12f)
                .SetPushbacks(0.3f * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS, PbPrimitivesOverride.Instance.getUnderlying().NoLockVel)
                .SetSelfLockVel(2.4f * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS, PbPrimitivesOverride.Instance.getUnderlying().NoLockVel, PbPrimitivesOverride.Instance.getUnderlying().NoLockVel) // 2x (1.2 -> 2.4)
                .SetOmitSoftPushback(false)
                .SetRemainsUponHit(true)
                .SetMhType(MultiHitType.None)
                .SetEmissionInduced(true)
                .SetSimultaneousMultiHitCnt(2); // also create hits[2..3] within this SAME RenderFrame
            var BladeGirlGroundSlash4Hit3 = new BulletConfig(BladeGirlGroundSlash4Hit2)
                .SetStartupFrames(35)   // absolute: first Active rdf == 35 + 1 == 36 (f87, 600 ms)
                .SetActiveFrames(2)
                .SetCooldownFrames(3)
                .SetDamage(6)
                .SetHitStunFrames(18) // same light tick as hits[1]; kept explicit so the two spin passes can be tuned independently
                .SetMeleeHitSelfStunFrames(0)
                // "f87": bright crescent marks 21..92 x 57..76, pivot == (55, 87) -- the whirl's second pass, which now reaches
                // behind her as well because her body has turned around by then. Offset X is 0 so the box stays centred on
                // the pivot instead of leaning forward.
                .SetHitboxOffsets(0f, 21f)
                .SetHitboxHalfSizes(35.5f, 9.5f)
                .SetPushbacks(0.3f * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS, PbPrimitivesOverride.Instance.getUnderlying().NoLockVel)
                .SetSelfLockVel(2.4f * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS, PbPrimitivesOverride.Instance.getUnderlying().NoLockVel, PbPrimitivesOverride.Instance.getUnderlying().NoLockVel) // 2x (1.2 -> 2.4)
                .SetOmitSoftPushback(true)
                .SetRemainsUponHit(true)
                .SetMhType(MultiHitType.None)
                .SetEmissionInduced(true)
                .SetSimultaneousMultiHitCnt(1); // also create hits[3] within this SAME RenderFrame
            var BladeGirlGroundSlash4Hit4 = new BulletConfig(BladeGirlGroundSlash4Hit3)
                .SetStartupFrames(41)   // absolute: first Active rdf == 41 + 1 == 42 (f88, 700 ms)
                .SetActiveFrames(8)
                .SetCooldownFrames(23)  // 41 + 8 + 23 == 72 == "RecoveryFrames"
                .SetDamage(14)
                .SetHitStunFrames(PbPrimitivesOverride.MAGIC_RDF_CNT_INFINITE)
                .SetBlowUp(true)
                .SetMeleeHitSelfStunFrames(PbPrimitivesOverride.DEFAULT_MELEE_HIT_SELF_STUN_FRAMES)
                // "f88": bright slash arc 7..35 x 58..78, pivot == (23, 87). The arc itself sits slightly BEHIND her (the spin carried
                // the blade past her back); the box is centred horizontally on the pivot (offset X == 0), covering canvas x 0.5..45.5,
                // so the finisher catches an opponent on either side while covering the whole visible arc.
                .SetHitboxOffsets(0f, 18f)      // canvas x 0.5..45.5
                .SetHitboxHalfSizes(22.5f, 12f) // canvas y 57.5..81.5
                .SetPushbacks(0 * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS, PbPrimitivesOverride.Instance.getUnderlying().NoLockVel)
                .SetSelfLockVel(2.4f * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS, PbPrimitivesOverride.Instance.getUnderlying().NoLockVel, PbPrimitivesOverride.Instance.getUnderlying().NoLockVel) // 2x (1.2 -> 2.4); THIS is the one the engine reads, see the note above
                .SetOmitSoftPushback(true)
                .SetRemainsUponHit(true)
                .SetEmissionInduced(true)
                .SetMhType(MultiHitType.None)   // last hit of the skill, nothing left to chain into
                .SetSimultaneousMultiHitCnt(0); // last hit of the burst, nothing left to create
            BladeGirlGroundSlash4Hit4.HitSfxName = "SlashHit2"; // heavier impact than the "SlashHit1" of the spin ticks
            BladeGirlGroundSlash4Hit4.HitVfxAnimName = "MeleeSlash4"; // medium diagonal spark (the finisher's 4th hit)
            BladeGirlGroundSlash4
                .AddHit(BladeGirlGroundSlash4Hit1)
                .AddHit(BladeGirlGroundSlash4Hit2)
                .AddHit(BladeGirlGroundSlash4Hit3)
                .AddHit(BladeGirlGroundSlash4Hit4);
            underlying.Add(BladeGirlGroundSlash4.Id, BladeGirlGroundSlash4);
            // [BladeGirl] Open the 4th combo step. "Atk3" currently sets neither "CancellableStFrame" nor "CancellableEdFrame" (both 0,
            // i.e. cancellable only on its very first frame), so without this the new skill would be unreachable dead data.
            // [NOTE] Bound to "PatternInventorySlotC" (not the plain "PatternB" attack button) so mashing attack through the
            // 3-hit string cannot spill into Atk4 by accident.
            BladeGirlGroundSlash3Hit1.CancellableStFrame = 18; // == its "StartupFrames", the frame its slash becomes active
            BladeGirlGroundSlash3Hit1.CancellableEdFrame = BladeGirlGroundSlash3Hit1.StartupFrames + BladeGirlGroundSlash3Hit1.ActiveFrames + BladeGirlGroundSlash3Hit1.CooldownFrames + 1; // 18 + 16 + 25 + 1
            BladeGirlGroundSlash3Hit1.UpsertCancelTransit(
                PbBuilders.EncodePatternForCancelTransit(PbPrimitivesOverride.Instance.getUnderlying().PatternInventorySlotC, false, false, false, false, false),
                BladeGirlGroundSlash4Id);
            // [BladeGirl] Make the ground slash bullets dash cancellable into the ground dash ("BladeGirlSliding", the slide).
            // Every cancellable bullet's "CancellableEdFrame" is "StartupFrames + ActiveFrames + CooldownFrames + 1".
            // Ground slashes -> ground dash.
            BladeGirlGroundSlash1Hit1.CancellableEdFrame = BladeGirlGroundSlash1Hit1.StartupFrames + BladeGirlGroundSlash1Hit1.ActiveFrames + BladeGirlGroundSlash1Hit1.CooldownFrames + 1; // 5 + 12 + 5 + 1
            BladeGirlGroundSlash1Hit1.UpsertCancelTransit(
                PbBuilders.EncodePatternForCancelTransit(PbPrimitivesOverride.Instance.getUnderlying().PatternE, false, false, false, false, false),
                PbPrimitivesOverride.BladeGirlSlidingId);
            BladeGirlGroundSlash1Hit1.UpsertCancelTransit(
                PbBuilders.EncodePatternForCancelTransit(PbPrimitivesOverride.Instance.getUnderlying().PatternFrontE, false, false, false, false, false),
                PbPrimitivesOverride.BladeGirlSlidingId);
            BladeGirlGroundSlash1Hit1.UpsertCancelTransit(
                PbBuilders.EncodePatternForCancelTransit(PbPrimitivesOverride.Instance.getUnderlying().PatternDownE, false, false, false, false, false),
                PbPrimitivesOverride.BladeGirlSlidingId);
            BladeGirlGroundSlash2Hit1.CancellableEdFrame = BladeGirlGroundSlash2Hit1.StartupFrames + BladeGirlGroundSlash2Hit1.ActiveFrames + BladeGirlGroundSlash2Hit1.CooldownFrames + 1; // 6 + 8 + 8 + 1
            BladeGirlGroundSlash2Hit1.UpsertCancelTransit(
                PbBuilders.EncodePatternForCancelTransit(PbPrimitivesOverride.Instance.getUnderlying().PatternE, false, false, false, false, false),
                PbPrimitivesOverride.BladeGirlSlidingId);
            BladeGirlGroundSlash2Hit1.UpsertCancelTransit(
                PbBuilders.EncodePatternForCancelTransit(PbPrimitivesOverride.Instance.getUnderlying().PatternFrontE, false, false, false, false, false),
                PbPrimitivesOverride.BladeGirlSlidingId);
            BladeGirlGroundSlash2Hit1.UpsertCancelTransit(
                PbBuilders.EncodePatternForCancelTransit(PbPrimitivesOverride.Instance.getUnderlying().PatternDownE, false, false, false, false, false),
                PbPrimitivesOverride.BladeGirlSlidingId);
            BladeGirlGroundSlash3Hit1.UpsertCancelTransit(
                PbBuilders.EncodePatternForCancelTransit(PbPrimitivesOverride.Instance.getUnderlying().PatternE, false, false, false, false, false),
                PbPrimitivesOverride.BladeGirlSlidingId);
            BladeGirlGroundSlash3Hit1.UpsertCancelTransit(
                PbBuilders.EncodePatternForCancelTransit(PbPrimitivesOverride.Instance.getUnderlying().PatternFrontE, false, false, false, false, false),
                PbPrimitivesOverride.BladeGirlSlidingId);
            BladeGirlGroundSlash3Hit1.UpsertCancelTransit(
                PbBuilders.EncodePatternForCancelTransit(PbPrimitivesOverride.Instance.getUnderlying().PatternDownE, false, false, false, false, false),
                PbPrimitivesOverride.BladeGirlSlidingId);
            // "Sliding" is the CANCELLER, so this opens every ground slash's dash-cancel window 8 frames before that
            // slash's own "CancellableStFrame", but the engine clamps the compensation so the window never opens before
            // the bullet is Active (startup_frames + 1): Slash1 10 -> 6, Slash2 11 -> 7, Slash3 18 -> 16, Atk4 12 -> 12
            // (its CancellableStFrame == startup_frames, so the compensation is fully clamped and adds nothing); tuned in-game.
            var BladeGirlSliding = underlying[PbPrimitivesOverride.BladeGirlSlidingId];
            BladeGirlSliding.CancellableStFramesCompensation = 8;
            BladeGirlSliding.Hits[0].DodgeableEdFrame = 8; // dodge window [0, 8) = startup 4 + first 4 active frames
            // "CrouchAtk1" -> currCrouching == true.
            BladeGirlCrouchSlash1Hit1.CancellableEdFrame = BladeGirlCrouchSlash1Hit1.StartupFrames + BladeGirlCrouchSlash1Hit1.ActiveFrames + BladeGirlCrouchSlash1Hit1.CooldownFrames + 1; // 5 + 12 + 4 + 1
            BladeGirlCrouchSlash1Hit1.UpsertCancelTransit(
                PbBuilders.EncodePatternForCancelTransit(PbPrimitivesOverride.Instance.getUnderlying().PatternE, false, true, false, false, false),
                PbPrimitivesOverride.BladeGirlSlidingId);
            BladeGirlCrouchSlash1Hit1.UpsertCancelTransit(
                PbBuilders.EncodePatternForCancelTransit(PbPrimitivesOverride.Instance.getUnderlying().PatternFrontE, false, true, false, false, false),
                PbPrimitivesOverride.BladeGirlSlidingId);
            BladeGirlCrouchSlash1Hit1.UpsertCancelTransit(
                PbBuilders.EncodePatternForCancelTransit(PbPrimitivesOverride.Instance.getUnderlying().PatternDownE, false, true, false, false, false),
                PbPrimitivesOverride.BladeGirlSlidingId);
            // The super ("Atk4") was deep-copied from "Atk3" BEFORE "Atk3" got its cancellable window, so its 4 hits are
            // still 0/0. Give each hit the same "StartupFrames + ActiveFrames + CooldownFrames + 1" window as the others.
            // [NOTE] Because the four hits are now spawned together and their "StartupFrames" are ABSOLUTE, these windows
            // follow the strike they belong to (18 / 29 / 41 / 73) instead of ending a couple of rdf after the cast.
            // [NOTE] Included literally ("all slash bullets"); remove this block if the super should stay committed
            // (it costs "SuperAtkGaugeDelta == 1", so dash-cancelling it spends the gauge).
            BladeGirlGroundSlash4Hit1.CancellableStFrame = BladeGirlGroundSlash4Hit1.StartupFrames; // 12
            BladeGirlGroundSlash4Hit1.CancellableEdFrame = BladeGirlGroundSlash4Hit1.StartupFrames + BladeGirlGroundSlash4Hit1.ActiveFrames + BladeGirlGroundSlash4Hit1.CooldownFrames + 1; // 12 + 2 + 3 + 1 == 18
            BladeGirlGroundSlash4Hit2.CancellableStFrame = BladeGirlGroundSlash4Hit1.StartupFrames;
            BladeGirlGroundSlash4Hit2.CancellableEdFrame = BladeGirlGroundSlash4Hit2.StartupFrames + BladeGirlGroundSlash4Hit2.ActiveFrames + BladeGirlGroundSlash4Hit2.CooldownFrames + 1; // 23 + 2 + 3 + 1 == 29
            BladeGirlGroundSlash4Hit3.CancellableStFrame = BladeGirlGroundSlash4Hit1.StartupFrames;
            BladeGirlGroundSlash4Hit3.CancellableEdFrame = BladeGirlGroundSlash4Hit3.StartupFrames + BladeGirlGroundSlash4Hit3.ActiveFrames + BladeGirlGroundSlash4Hit3.CooldownFrames + 1; // 35 + 2 + 3 + 1 == 41
            BladeGirlGroundSlash4Hit4.CancellableStFrame = BladeGirlGroundSlash4Hit1.StartupFrames;
            BladeGirlGroundSlash4Hit4.CancellableEdFrame = BladeGirlGroundSlash4Hit4.StartupFrames + BladeGirlGroundSlash4Hit4.ActiveFrames + BladeGirlGroundSlash4Hit4.CooldownFrames + 1; // 41 + 8 + 23 + 1 == 73, i.e. past "RecoveryFrames" == cancellable to the end
            BladeGirlGroundSlash4Hit1.UpsertCancelTransit(
                PbBuilders.EncodePatternForCancelTransit(PbPrimitivesOverride.Instance.getUnderlying().PatternE, false, false, false, false, false),
                PbPrimitivesOverride.BladeGirlSlidingId);
            BladeGirlGroundSlash4Hit1.UpsertCancelTransit(
                PbBuilders.EncodePatternForCancelTransit(PbPrimitivesOverride.Instance.getUnderlying().PatternFrontE, false, false, false, false, false),
                PbPrimitivesOverride.BladeGirlSlidingId);
            BladeGirlGroundSlash4Hit1.UpsertCancelTransit(
                PbBuilders.EncodePatternForCancelTransit(PbPrimitivesOverride.Instance.getUnderlying().PatternDownE, false, false, false, false, false),
                PbPrimitivesOverride.BladeGirlSlidingId);
            BladeGirlGroundSlash4Hit2.UpsertCancelTransit(
                PbBuilders.EncodePatternForCancelTransit(PbPrimitivesOverride.Instance.getUnderlying().PatternE, false, false, false, false, false),
                PbPrimitivesOverride.BladeGirlSlidingId);
            BladeGirlGroundSlash4Hit2.UpsertCancelTransit(
                PbBuilders.EncodePatternForCancelTransit(PbPrimitivesOverride.Instance.getUnderlying().PatternFrontE, false, false, false, false, false),
                PbPrimitivesOverride.BladeGirlSlidingId);
            BladeGirlGroundSlash4Hit2.UpsertCancelTransit(
                PbBuilders.EncodePatternForCancelTransit(PbPrimitivesOverride.Instance.getUnderlying().PatternDownE, false, false, false, false, false),
                PbPrimitivesOverride.BladeGirlSlidingId);
            BladeGirlGroundSlash4Hit3.UpsertCancelTransit(
                PbBuilders.EncodePatternForCancelTransit(PbPrimitivesOverride.Instance.getUnderlying().PatternE, false, false, false, false, false),
                PbPrimitivesOverride.BladeGirlSlidingId);
            BladeGirlGroundSlash4Hit3.UpsertCancelTransit(
                PbBuilders.EncodePatternForCancelTransit(PbPrimitivesOverride.Instance.getUnderlying().PatternFrontE, false, false, false, false, false),
                PbPrimitivesOverride.BladeGirlSlidingId);
            BladeGirlGroundSlash4Hit3.UpsertCancelTransit(
                PbBuilders.EncodePatternForCancelTransit(PbPrimitivesOverride.Instance.getUnderlying().PatternDownE, false, false, false, false, false),
                PbPrimitivesOverride.BladeGirlSlidingId);
            BladeGirlGroundSlash4Hit4.UpsertCancelTransit(
                PbBuilders.EncodePatternForCancelTransit(PbPrimitivesOverride.Instance.getUnderlying().PatternE, false, false, false, false, false),
                PbPrimitivesOverride.BladeGirlSlidingId);
            BladeGirlGroundSlash4Hit4.UpsertCancelTransit(
                PbBuilders.EncodePatternForCancelTransit(PbPrimitivesOverride.Instance.getUnderlying().PatternFrontE, false, false, false, false, false),
                PbPrimitivesOverride.BladeGirlSlidingId);
            BladeGirlGroundSlash4Hit4.UpsertCancelTransit(
                PbBuilders.EncodePatternForCancelTransit(PbPrimitivesOverride.Instance.getUnderlying().PatternDownE, false, false, false, false, false),
                PbPrimitivesOverride.BladeGirlSlidingId);
            var BlackSaber1GroundSlash1 = underlying[PbPrimitivesOverride.BlackSaber1GroundSlash1Id];
            var BlackSaber1GroundSlash1Hit1 = BlackSaber1GroundSlash1.Hits[0];
            BlackSaber1GroundSlash1Hit1.Damage = 4;
            BlackSaber1GroundSlash1Hit1.HitboxOffsetX = 11f;
            BlackSaber1GroundSlash1Hit1.HitboxOffsetY = 17f;
            BlackSaber1GroundSlash1Hit1.HitboxHalfSizeX = 12f;
            BlackSaber1GroundSlash1Hit1.HitboxHalfSizeY = 8f;
            BlackSaber1GroundSlash1Hit1.StartupFrames = 48;
            BlackSaber1GroundSlash1Hit1.ActiveFrames = 6;
            BlackSaber1GroundSlash1Hit1.CooldownFrames = 18;
            BlackSaber1GroundSlash1.RecoveryFrames = BlackSaber1GroundSlash1Hit1.StartupFrames + BlackSaber1GroundSlash1Hit1.ActiveFrames + BlackSaber1GroundSlash1Hit1.CooldownFrames;
            BlackSaber1GroundSlash1.RecoveryFramesOnBlock = BlackSaber1GroundSlash1Hit1.StartupFrames + BlackSaber1GroundSlash1Hit1.ActiveFrames + BlackSaber1GroundSlash1Hit1.CooldownFrames;
            BlackSaber1GroundSlash1.RecoveryFramesOnHit = BlackSaber1GroundSlash1Hit1.StartupFrames + BlackSaber1GroundSlash1Hit1.ActiveFrames + BlackSaber1GroundSlash1Hit1.CooldownFrames;
            BlackSaber1GroundSlash1Hit1.HitSfxName = "SlashHit1";
            BlackSaber1GroundSlash1Hit1.CharacterEmitSfxName = "SlowLaserBladeWhoosh1";
            // [Wolf1] The summoned wolf gets its own copy of the slash the previous summonee used, cloned here so the
            // values above are the template: retuning BlackSaber1 later must not drag Wolf1's hitboxes along with it.
            // "new Skill(other)" deep-clones the hits, so the two skills stay independent.
            var Wolf1GroundSlash1 = new Skill(BlackSaber1GroundSlash1) { Id = Wolf1GroundSlash1Id };
            underlying.Add(Wolf1GroundSlash1.Id, Wolf1GroundSlash1);
            // [Wolf1] The bite leans forward and rises: a self-lock velocity that only engages once the hitbox goes
            // active, so the startup still reads as a wind-up and the hop lands with the jaws. The X is well under
            // "WOLF1.Speed * 1.2" (2.88 canvases/RDF), i.e. a lunge rather than a dash. The Y is 180 px/s == 5.6
            // world units/s, a ~15 px rise against gravity (0.8*FPS was ~1 px and read as flat).
            // [Wolf1] A 1-second wind-up (StartupFrames == BATTLE_DYNAMICS_FPS) gives the
            // player time to react; the aggression lives in the snap and the coil the wolf then holds
            // (see the Atk1 clip's post-active poses). Active/cooldown are the BlackSaber1 template's.
            // Voice it as a beast, not a blade.
            var Wolf1GroundSlash1Hit1 = Wolf1GroundSlash1.Hits[0];
            Wolf1GroundSlash1Hit1.StartupFrames = PbPrimitivesOverride.BATTLE_DYNAMICS_FPS;
            Wolf1GroundSlash1Hit1.CharacterEmitSfxName = "SlowClawWhoosh1";
            Wolf1GroundSlash1Hit1.HitSfxName = "Melee_Hit1";
            Wolf1GroundSlash1Hit1.SetSelfLockVel(2.0f * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS, 3.0f * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS, PbPrimitivesOverride.Instance.getUnderlying().NoLockVel);
            Wolf1GroundSlash1Hit1.SetDelaySelfVelToActive(true);
            Wolf1GroundSlash1.RecoveryFrames = Wolf1GroundSlash1Hit1.StartupFrames + Wolf1GroundSlash1Hit1.ActiveFrames + Wolf1GroundSlash1Hit1.CooldownFrames;
            Wolf1GroundSlash1.RecoveryFramesOnHit = Wolf1GroundSlash1.RecoveryFrames;
            Wolf1GroundSlash1.RecoveryFramesOnBlock = Wolf1GroundSlash1.RecoveryFrames;
            var WolverineGroundSlash1 = underlying[PbPrimitivesOverride.Wolverine1GroundSlash1Id];
            var WolverineGroundSlash1Hit1 = WolverineGroundSlash1.Hits[0];
            WolverineGroundSlash1Hit1.StartupInvincibleFrames = 0;
            WolverineGroundSlash1Hit1.HitboxOffsetX = 20f;
            WolverineGroundSlash1Hit1.HitboxOffsetY = 34f;
            WolverineGroundSlash1Hit1.HitboxHalfSizeX = 20f;
            WolverineGroundSlash1Hit1.HitboxHalfSizeY = 8f;
            WolverineGroundSlash1Hit1.HitSfxName = "SlashHit1";
            WolverineGroundSlash1Hit1.CharacterEmitSfxName = "SlowClawWhoosh1";
            // [Wolverine1] The air slash's 30-rdf startup left him hanging too long before the claw came out; halve it
            // to 15 rdf and retime the 6-frame windup in "Wolverine1.aseprite" to 41 ms per frame so the flash still
            // lands with the hit. The base skill baked "RecoveryFrames" from the old 30-rdf startup, so rebuild it.
            var WolverineAirSlash1 = underlying[PbPrimitivesOverride.Wolverine1AirSlash1Id];
            var WolverineAirSlash1Hit1 = WolverineAirSlash1.Hits[0];
            WolverineAirSlash1Hit1.StartupFrames = 15;
            WolverineAirSlash1.RecoveryFrames = WolverineAirSlash1Hit1.StartupFrames + WolverineAirSlash1Hit1.ActiveFrames + WolverineAirSlash1Hit1.CooldownFrames;
            WolverineAirSlash1.RecoveryFramesOnBlock = WolverineAirSlash1.RecoveryFrames;
            WolverineAirSlash1.RecoveryFramesOnHit = WolverineAirSlash1.RecoveryFrames;
            /*
            [Wolverine1] "Wolverine1Summon1Id" plays the "Atk4" tag of "Wolverine1.aseprite", which is the appended best-fit sequence:
            a six-pose recoil ping-pong (BackDashing 110,111,112,113,112,111), then the roar/command poses cloned from "Atk2" 49-51
            as the clip tail, so the wall impact freezes on the command pose for "CooldownFrames" -- exactly when the 3 Wolf1s drop in.
            [REMINDER] "JoltCharacterAnimController" resolves a state's AnimationClip with "Enum.TryParse(clip.name)", so the bound
            state must be "Atk4" -- a state "Wolverine1" otherwise never uses. Left at its "Atk1" default the super would play the
            claw slash instead of the summon windup/retreat.
            */
            var WolverineSummon1 = underlying[PbPrimitivesOverride.Wolverine1Summon1Id];
            WolverineSummon1.BoundChState = CharacterState.Atk4;
            /*
            [REMINDER] With the infinite active phase the post-wall part of the state lasts exactly "CooldownFrames" (the wall impact
            sets "frames_to_recover = cooldown_frames"), and the carrier -- hence the 3 Wolf1s -- spawns when the state ends.
            The "commit" part of the "Atk4" clip is the last 3 poses (Atk2 f49-f51 = 249 ms ≈ 15 RDFs) and starts right after the
            30-RDF intro loop, so the cooldown must be 15 for that part to play out fully instead of being cut mid-roar. The whole
            clip is now 9 poses x 83 ms = 747 ms (~44.8 RDFs).
            */
            WolverineSummon1.Hits[0].CooldownFrames = 15;
            // The retreat to the wall has variable length, so StartupInvincibleFrames uses the infinite
            // sentinel; verifyAndApplySkill copies it onto Wolverine1, and BaseBattle's wall-impact branch
            // lowers frames_invincible to CooldownFrames so it expires together with frames_to_recover.
            WolverineSummon1.Hits[0].StartupInvincibleFrames = PbPrimitivesOverride.MAGIC_RDF_CNT_INFINITE;
            // [Summon] Hits[1..3] are the "BulletType.Summon" carriers. They all play the single
            // "SummonCarrier.aseprite" "Vanishing" clip -- a blackhole swirl: mid-dense -> very dense ->
            // diffuse to empty. VanishingAnimRdfCnt = 25 plays the full 25-frame tag (16.66667 ms x 25).
            // [NOTE] "ActiveFrames" no longer holds the "very dense" phase: the C++ engine trips each carrier
            // into "Vanishing" on the very rdf it spawns its NPC (see BaseBattle::CalcSingleStep), so the swirl
            // peaks for exactly one rdf and then diffuses. The summoned NPCs are held still for that fade by an
            // initial "frames_to_recover" (see BaseBattle::summonNpc), so they only walk out once the swirl is gone.
            WolverineSummon1.Hits[1].AnimName = "SummonCarrier";
            WolverineSummon1.Hits[1].VanishingAnimRdfCnt = 25;
            WolverineSummon1.Hits[2].AnimName = "SummonCarrier";
            WolverineSummon1.Hits[2].VanishingAnimRdfCnt = 25;
            WolverineSummon1.Hits[3].AnimName = "SummonCarrier";
            WolverineSummon1.Hits[3].VanishingAnimRdfCnt = 25;
            // [Summon] All three carriers must name the same summonee: hits[2] and hits[3] are created from
            // hits[1]'s own RenderFrame, so disagreeing would mix species inside a single summon.
            WolverineSummon1.Hits[1].SummoneeSpeciesId = PbPrimitivesOverride.SPECIES_WOLF1;
            WolverineSummon1.Hits[2].SummoneeSpeciesId = PbPrimitivesOverride.SPECIES_WOLF1;
            WolverineSummon1.Hits[3].SummoneeSpeciesId = PbPrimitivesOverride.SPECIES_WOLF1;
            var BlackThrower1TimedBomb = underlying[PbPrimitivesOverride.BlackThrower1TimedBombId];
            var BasicTimedBombHit1 = BlackThrower1TimedBomb.Hits[0];
            var BasicTimedBombHit2 = BlackThrower1TimedBomb.Hits[1];
            BasicTimedBombHit1.Hardness = 7;
            BasicTimedBombHit1.HitAnimRdfCnt = 45;
            BasicTimedBombHit1.VanishingAnimRdfCnt = 25;
            BasicTimedBombHit1.HitboxOffsetX = 8f;
            BasicTimedBombHit1.HitboxOffsetY = 56f;
            BasicTimedBombHit1.HitboxHalfSizeX = 5.0f;
            BasicTimedBombHit1.HitboxHalfSizeY = 5.0f;
            BasicTimedBombHit1.Friction = 0;
            BasicTimedBombHit1.GravityFactor = 1.0f;
            BasicTimedBombHit1.Speed *= 1.2f;
            BasicTimedBombHit1.FireballEmitSfxName = "gen_00_compensated";
            BasicTimedBombHit2.FireballEmitSfxName = "Explosion1";
            var BlackShooter1RapidFire = underlying[PbPrimitivesOverride.BlackShooter1RapidFireId];
            var BasicRapidFireHit1 = BlackShooter1RapidFire.Hits[0];
            var BasicRapidFireHit2 = BlackShooter1RapidFire.Hits[1];
            var BasicRapidFireHit3 = BlackShooter1RapidFire.Hits[2];
            var BasicRapidFireHit4 = BlackShooter1RapidFire.Hits[3];
            BasicRapidFireHit1.Damage = BasicRapidFireHit2.Damage = BasicRapidFireHit3.Damage = BasicRapidFireHit4.Damage = 4;
            BasicRapidFireHit1.Hardness = BasicRapidFireHit2.Hardness = BasicRapidFireHit3.Hardness = BasicRapidFireHit4.Hardness = 4;
            // "PbSkills.BasicRapidFireHit1..4" still name the deleted "SFX/PistolEmit" address. Hits 2..4 are copy-constructed
            // from "BasicRapidFireHit1" inside "PbSkills", so they captured the old literal too -- hence one line per hit.
            // Only the first round speaks: all four are created on the cast rdf, so four emit nodes would stack
            // "gen_00_compensated" on itself instead of sounding like the single BountyHunter shot it copies. Hits 2..4 still
            // play their impact SFX, they just do not re-emit.
            BasicRapidFireHit1.FireballEmitSfxName = "gen_00_compensated";
            BasicRapidFireHit2.FireballEmitSfxName = "";
            BasicRapidFireHit3.FireballEmitSfxName = "";
            BasicRapidFireHit4.FireballEmitSfxName = "";
            /*
            [BlackShooter1RapidFire] The volley bleeds speed the way BountyHunter's pistol rounds do ("HunterPistolHit1.AirLinearDamping"
            == 0.5), with the damping AND the stagger statically jittered per shot: damping 0.46..0.55 so the four rounds reach
            different distances, stagger 8/11/8 rdf instead of 9/9/9 so the rhythm is uneven while the 27 rdf total -- and with it
            the last round's active rdf -- stays put. Literals on purpose: this config is serialized to BOTH peers and re-simulated
            by rollback, so a runtime random here would desync the battle.
            */
            BasicRapidFireHit1.AirLinearDamping = 0.52f;
            BasicRapidFireHit2.AirLinearDamping = 0.46f;
            BasicRapidFireHit3.AirLinearDamping = 0.55f;
            BasicRapidFireHit4.AirLinearDamping = 0.47f;
            BasicRapidFireHit2.StartupFrames = 53; // +8
            BasicRapidFireHit3.StartupFrames = 64; // +11
            BasicRapidFireHit4.StartupFrames = 72; // +8
            var BlackShooter2Cannon = underlying[PbPrimitivesOverride.BlackShooter2CannonId];
            var BlackShooter2CannonHit1 = BlackShooter2Cannon.Hits[0];
            BlackShooter2CannonHit1.StartupFrames = 16;
            BlackShooter2CannonHit1.ActiveFrames = 90;
            BlackShooter2CannonHit1.CooldownFrames = 14;
            BlackShooter2CannonHit1.Damage = 10;
            BlackShooter2CannonHit1.HitStunFrames = 14;
            BlackShooter2CannonHit1.BlockStunFrames = 10;
            BlackShooter2CannonHit1.BlowUp = false;
            BlackShooter2CannonHit1.HitInvincibleFrames = 0;
            BlackShooter2CannonHit1.Hardness = 7;
            BlackShooter2CannonHit1.GuardBreakerExtraHitCnt = 0;
            BlackShooter2CannonHit1.Speed = 380f;
            BlackShooter2CannonHit1.PushbackVelX = 110f;
            BlackShooter2CannonHit1.PushbackVelY = 150f;
            BlackShooter2CannonHit1.HitboxHalfSizeX = 4f;
            BlackShooter2CannonHit1.HitboxHalfSizeY = 4f;
            BlackShooter2CannonHit1.AnimName = "Missile1";
            BlackShooter2CannonHit1.HitAnimRdfCnt = 12;
            BlackShooter2CannonHit1.VanishingAnimRdfCnt = 30;
            BlackShooter2CannonHit1.HopperMissile = true;
            BlackShooter2CannonHit1.MissileAngularSpeed = 2.5f;
            BlackShooter2CannonHit1.MissileSearchIntervalPow2Minus1 = (1u << 5) - 1;
            BlackShooter2CannonHit1.MissileVisionOffsetX = 16f;
            BlackShooter2CannonHit1.MissileVisionOffsetY = 0f;
            BlackShooter2CannonHit1.MissileVisionHalfHeight = 300f;
            BlackShooter2CannonHit1.MissileVisionTopRadius = 180f;
            BlackShooter2CannonHit1.MissileVisionBottomRadius = 220f;
            BlackShooter2CannonHit1.RenderRotationAlongVelocity = true;
            BlackShooter2Cannon.RecoveryFrames = BlackShooter2CannonHit1.StartupFrames + BlackShooter2CannonHit1.CooldownFrames;
            BlackShooter2Cannon.RecoveryFramesOnBlock = BlackShooter2Cannon.RecoveryFrames;
            BlackShooter2Cannon.RecoveryFramesOnHit = BlackShooter2Cannon.RecoveryFrames;
            BlackShooter2Cannon.Atk1MagazineDelta = 0;
            /*
            [DefenseTower1] The DarkBeamerTower beam: a single vision-guided missile cloned from "BlackShooter2Cannon" above,
            so it inherits the homing brain ("HopperMissile" + "MissileAngularSpeed" + the missile vision cone, and the
            "Missile1" bullet visual) and only the tower-specific numbers are set here. A DefenseTower1 is stationary, so
            nothing about SelfLockVel/pushback is changed from the cannon template.
            */
            var DefenseTower1Beam1 = new Skill {
                Id = DefenseTower1Beam1Id,
                RecoveryFrames = 72, // 1200 ms == the whole "Atk1" clip of "DefenseTower1.aseprite"
                RecoveryFramesOnBlock = 72,
                RecoveryFramesOnHit = 72,
                InvocationType = SkillInvocation.RisingEdge,
                BoundChState = CharacterState.Atk1,
            };
            // "Atk1" fires at frame 23 (idx 22, t = 800 ms == 48 rdf): the full-canvas flash. First Active rdf == 47 + 1 == 48.
            var DefenseTower1Beam1Hit1 = new BulletConfig(BlackShooter2CannonHit1)
                .SetStartupFrames(47)
                .SetActiveFrames(90)
                .SetCooldownFrames(25) // 47 + 25 == 72 == "RecoveryFrames" ("RecoveryFrames == StartupFrames + CooldownFrames", the same idiom as the cannon)
                .SetDamage(10)
                .SetHitStunFrames(14)
                .SetHitboxOffsets(0f, 67f) // dark-ball centre above ground in the lowered 42x99 canvas; "rectifyByPPU" divides
                .SetHitboxHalfSizes(4f, 4f); // 8x8 px, fits Missile1's 8 px active-frame height
            // MechanicalCartridge with BountyHunter's pistol hardness ("BasicPistolBulletAir" = 4).
            DefenseTower1Beam1Hit1.BType = BulletType.MechanicalCartridge;
            DefenseTower1Beam1Hit1.Hardness = 4;
            // Half the cannon template's speed so the homing missile stays visible in flight.
            DefenseTower1Beam1Hit1.Speed = 190f;
            // Same search cadence as the cannon, but the vision cone is centered on the tower (no forward arm offset).
            DefenseTower1Beam1Hit1.MissileVisionOffsetX = 0f;
            DefenseTower1Beam1Hit1.MissileVisionOffsetY = 0f;
            // The beam clones the cannon bullet; the tower is not BlackShooter2, so it keeps colliding with slip-jumpable platforms.
            DefenseTower1Beam1Hit1.IgnoreSlipJumpablePlatforms = false;
            // "Missile1" Hit clip is 10 x 0.1s - 0.01s = 0.99s (59.4 rdf); ceil(59.4) == 60 rdf.
            DefenseTower1Beam1Hit1.HitAnimRdfCnt = 60;
            DefenseTower1Beam1
                .AddHit(DefenseTower1Beam1Hit1);
            underlying.Add(DefenseTower1Beam1.Id, DefenseTower1Beam1);

            /*
            [DemonFireSlime] Shipped tuning for the melee + projectile-counter boss kit. The base "PbSkills"
            entries are the authoring skeleton; the hitboxes are fitted to the 288x160 "DemonFireSlime.aseprite"
            frames (canvas pixels, divided by "rectifyByPPU" below), and the hit windows follow those tag frames.
            Every cancel window opens after its active phase, so a follow-up cannot cut the swing or flame short.
            - Atk6 "d_cleave": zero-MP close melee, arm sweep reaches ~150 px in front of the body axis;
              it swings in place (no self-lock velocity).
            - Atk3 "d_fire_breath": the retimed 15-frame whip clip (frames52..66) is now an attached rotating Melee
              hitbox. Its rectangle pivots at the rear-centre point near the mouth and sweeps clockwise during
              Active; it stays present after hitting instead of firing a projectile. Costs 300 MP and the AI
              uses it only as a DragonPunch response against a target closing in from the front.
            - Atk4 "d_cast_spell": lobbed bomb, explosion radius ~28 px around the impact point; it also
              keeps the cast-pose clip that the Atk1 super tornado borrows.
            */
            var DemonFireSlimeCleave1 = underlying[PbPrimitivesOverride.DemonFireSlimeCleave1Id];
            DemonFireSlimeCleave1.BoundChState = CharacterState.Atk6;
            DemonFireSlimeCleave1.MpDelta = 0;
            var DemonFireSlimeCleave1Hit1 = DemonFireSlimeCleave1.Hits[0];
            // A cleave is an in-place swing: drop the inherited forward self-lock velocity.
            DemonFireSlimeCleave1Hit1.SetSelfLockVel(PbPrimitivesOverride.Instance.getUnderlying().NoLockVel, PbPrimitivesOverride.Instance.getUnderlying().NoLockVel, PbPrimitivesOverride.Instance.getUnderlying().NoLockVel);
            DemonFireSlimeCleave1Hit1.StartupFrames = 53;
            DemonFireSlimeCleave1Hit1.ActiveFrames = 12;
            DemonFireSlimeCleave1Hit1.CooldownFrames = 25;
            DemonFireSlimeCleave1Hit1.SetCancellableFrames(69, 91);
            DemonFireSlimeCleave1Hit1.Damage = 36;
            DemonFireSlimeCleave1Hit1.HitboxOffsetX = 36f;
            DemonFireSlimeCleave1Hit1.HitboxOffsetY = 38f;
            DemonFireSlimeCleave1Hit1.HitboxHalfSizeX = 36f;
            DemonFireSlimeCleave1Hit1.HitboxHalfSizeY = 28f;

            var DemonFireSlimeFireBreath1 = underlying[PbPrimitivesOverride.DemonFireSlimeFireBreath1Id];
            var DemonFireSlimeFireBreath1Hit1 = DemonFireSlimeFireBreath1.Hits[0];
            // The Atk3 tag now starts at the old frame58 (the first flame whip frame), 36 rdf earlier than before;
            // keep the same Active/Cooldown boundary relative to the animation by moving Startup 41 -> 5.
            DemonFireSlimeFireBreath1Hit1.StartupFrames = 5;
            DemonFireSlimeFireBreath1Hit1.ActiveFrames = 66;
            DemonFireSlimeFireBreath1Hit1.CooldownFrames = 19;
            DemonFireSlimeFireBreath1Hit1.SetCancellableFrames(75, 91);
            DemonFireSlimeFireBreath1.RecoveryFrames = 90;
            DemonFireSlimeFireBreath1.RecoveryFramesOnBlock = 90;
            DemonFireSlimeFireBreath1.RecoveryFramesOnHit = 90;
            DemonFireSlimeFireBreath1.MpDelta = 300;
            DemonFireSlimeFireBreath1Hit1.Damage = 12;
            /*
            Atk3's flame whip is one anchored Melee box sweeping from the mouth. SpinPivotOffset is authored
            explicitly: (12, 100) px above the bottom-centre character anchor. HitboxOffset (88, 100) is the
            angle-zero box centre, 76 px forward from that pivot. The box spans 152 px from the pivot to the
            flame tip, its initial local quaternion is a +50-degree Z rotation, and it turns clockwise at
            1.47 rad/s through the Active window when facing right; the left-facing pose is its mirror.
            The 36-px thickness covers both sides of the ray.
            */
            DemonFireSlimeFireBreath1Hit1.BType = BulletType.Melee;
            DemonFireSlimeFireBreath1Hit1.Speed = 0f;
            DemonFireSlimeFireBreath1Hit1.RemainsUponHit = true;
            // The hit is only the rotating whip box; the character's Atk3 frames draw the flame.
            // Do not keep the projectile sprite (PistolBullet3) inherited from BasicChargedPistolBulletAir.
            DemonFireSlimeFireBreath1Hit1.AnimName = "";
            // The live whip stays artwork-free, but the hit copy gets a real hit state so the damage number
            // and (on actual contact) its MeleeSlash3 spark appear at the victim's hit point.
            DemonFireSlimeFireBreath1Hit1.HitVfxAnimName = "MeleeSlash3";
            DemonFireSlimeFireBreath1Hit1.FireballEmitSfxName = "";
            // Melee bullets read CharacterEmitSfxName, so clearing only the Fireball field left the breath silent.
            DemonFireSlimeFireBreath1Hit1.CharacterEmitSfxName = "FlameEmit1";
            DemonFireSlimeFireBreath1Hit1.HitboxOffsetX = 88f;
            DemonFireSlimeFireBreath1Hit1.HitboxOffsetY = 100f;
            DemonFireSlimeFireBreath1Hit1.HitboxHalfSizeX = 76f;
            DemonFireSlimeFireBreath1Hit1.HitboxHalfSizeY = 18f;
            DemonFireSlimeFireBreath1Hit1.SpinPivotOffsetX = 12f;
            DemonFireSlimeFireBreath1Hit1.SpinPivotOffsetY = 100f;
            DemonFireSlimeFireBreath1Hit1.MissileAngularSpeed = -1.47f;
            DemonFireSlimeFireBreath1Hit1.InitQ = new PbQuat { X = 0f, Y = 0f, Z = 0.42261826f, W = 0.9063078f };

            var DemonFireSlimeCastSpell1 = underlying[PbPrimitivesOverride.DemonFireSlimeCastSpell1Id];
            DemonFireSlimeCastSpell1.RecoveryFrames = 120;
            DemonFireSlimeCastSpell1.RecoveryFramesOnBlock = 120;
            DemonFireSlimeCastSpell1.RecoveryFramesOnHit = 120;
            var DemonFireSlimeCastSpell1Hit1 = DemonFireSlimeCastSpell1.Hits[0];
            DemonFireSlimeCastSpell1Hit1.Damage = 16;
            var DemonFireSlimeCastSpell1Hit2 = DemonFireSlimeCastSpell1.Hits[1];
            DemonFireSlimeCastSpell1Hit2.Damage = 52;
            DemonFireSlimeCastSpell1Hit2.HitboxHalfSizeX = 28f;
            DemonFireSlimeCastSpell1Hit2.HitboxHalfSizeY = 28f;

            var noLockVel = PbPrimitivesOverride.Instance.getUnderlying().NoLockVel;
            var DemonFireSlimeMagicTornadoHit = new BulletConfig {
                StartupFrames = 60,
                // Damage window is the first 24 rdf of the 1116 ms Active clip; Vanishing inherits the frame
                // index so the tornado keeps playing through the remaining formation and collapse.
                ActiveFrames = 24,
                CooldownFrames = 0,
                HitStunFrames = PbPrimitivesOverride.MAGIC_RDF_CNT_INFINITE,
                HitInvincibleFrames = 90,
                BlockStunFrames = 60,
                Damage = 60,
                PushbackVelX = 4.0f * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS,
                PushbackVelY = 8.0f * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS,
                SelfLockVelX = noLockVel,
                SelfLockVelY = noLockVel,
                SelfLockVelYWhenFlying = noLockVel,
                HitboxOffsetX = 0f,
                HitboxOffsetY = 0f,
                // Merged Tornado Active's opaque fire body is at most 228x234 px. The collider is intentionally
                // half-width (121.5x234 px): the narrow central column hits while the wide swirls stay visual.
                // The alpha bbox (255x282 at the formation peak, 270x282 with the collapse tail) includes the
                // soft outer glow. "rectifyByPPU" converts these half-sizes.
                HitboxHalfSizeX = 40f,
                HitboxHalfSizeY = 110f,
                SpawnAtVisionTargetGround = true,
                Speed = 0f,
                Hardness = 15,
                GuardBreakerExtraHitCnt = 10,
                // Stationary GroundWave so Active terrain contact counts as support. During StartUp
                // no collider exists; on entering Active it sits on the ground selected at spawn.
                BType = BulletType.GroundWave,
                GravityFactor = 0f,
                BlowUp = true,
                ReflectFireballXIfNotHarder = false,
                MhType = MultiHitType.None,
                AnimName = "DemonFireSlimeMagicTornado",
                // Hit tag = 12-frame flame burst at half visual size, 498 ms measured -> 32 rdf cap.
                HitAnimRdfCnt = 32,
                // Vanishing mirrors Active; inheriting the Active frame index finishes the formation and
                // collapse from wherever the hit or Active timeout landed. 1116 ms measured -> 69 rdf cap.
                VanishingInheritsFramesInBlState = true,
                VanishingAnimRdfCnt = 69,
                // FlameEmit1 covers the one-second formation; Explosion1 gives the landed hit a cue.
                FireballEmitSfxName = "FlameEmit1",
                HitSfxName = "Explosion1",
            };
            var DemonFireSlimeMagicFormation1 = new Skill {
                Id = DemonFireSlimeMagicFormation1Id,
                MpDelta = 1000,
                RecoveryFrames = 120,
                RecoveryFramesOnBlock = 120,
                RecoveryFramesOnHit = 120,
                InvocationType = SkillInvocation.RisingEdge,
                BoundChState = CharacterState.Atk1,
            }.AddHit(DemonFireSlimeMagicTornadoHit);
            // "StartupInvincibleFrames" is the per-skill i-frame grant; matching RecoveryFrames covers the whole cast.
            DemonFireSlimeMagicTornadoHit.StartupInvincibleFrames = DemonFireSlimeMagicFormation1.RecoveryFrames;
            underlying.Add(DemonFireSlimeMagicFormation1.Id, DemonFireSlimeMagicFormation1);

            /*
            [DemonFireSlime] The shockwave is pre-staged by Smash's SMC=1 pair: hit 2 is created on the cast frame
            with the same 65-rdf startup as the melee, so it becomes Active at the visible impact and is anchored
            to the caster (not to a contact point). It repeats Smash hit 1's delayed self velocity because once
            activeSkillHit advances to 2, BaseBattle::processDelayedBulletSelfVel reads hit 2's config.
            The box bottom sits at the character anchor; gravity plus the GroundWave support pass in
            BaseBattle keeps it on the support normal and its Speed along that tangent.
            */
            var DemonFireSlimeGroundWaveHit = new BulletConfig(DemonFireSlimeFireBreath1Hit1) {
                StartupFrames = 0,
                ActiveFrames = 110,
                CooldownFrames = 0,
                HitStunFrames = 24,
                BlockStunFrames = 20,
                Damage = 20,
                PushbackVelX = 2.0f * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS,
                PushbackVelY = 2.0f * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS,
                SelfLockVelX = 0.8f * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS,
                SelfLockVelY = PbPrimitivesOverride.Instance.getUnderlying().NoLockVel,
                SelfLockVelYWhenFlying = PbPrimitivesOverride.Instance.getUnderlying().NoLockVel,
                HitboxOffsetX = 0f,
                HitboxOffsetY = 20f,
                HitboxHalfSizeX = 24f,
                HitboxHalfSizeY = 20f,
                AnimName = "DemonFireSlimeGroundWave",
                Speed = 7.0f * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS,
                Hardness = 100,
                GuardBreakerExtraHitCnt = 20,
                HitAnimRdfCnt = 30,
                VanishingAnimRdfCnt = 12,
                BType = BulletType.GroundWave,
                GravityFactor = 1.0f,
                BlowUp = false,
                ReflectFireballXIfNotHarder = false,
                RemainsUponHit = false,
                DelaySelfVelToActive = true,
                NoHitAnim = true,
                SimultaneousMultiHitCnt = 0,
                EmissionInduced = false,
                MhType = MultiHitType.None,
                FireballEmitSfxName = "",
                HitSfxName = "Melee_Hit2",
                HitOnRockSfxName = "Vanishing8",
                CharacterEmitSfxName = "",
            };
            DemonFireSlimeGroundWaveHit.CancelTransit.Clear();
            DemonFireSlimeGroundWaveHit.SetCancellableFrames(0, 0);

            /*
            [DemonFireSlime] LeapSlam is split into two single-first-hit skills so the GroundImpact carrier is
            always hits[0], with the old staged multi-hit cursor bug removed.
            - The AI uses this pair as its bullet-vision reaction against non-Melee/non-TerrainMelee/non-Summon
              hostile bullets: approaching ones while a live target is locked in front, plus any qualifying
              in-vision bullet regardless of heading or target lock. Ascending costs 200 MP. Its old close-range
              anti-air heuristic is gone.
            - Both hits set "OmitSoftPushback" so characters cannot body-push the leap or drag its landing; the
              Descending hit still damages and knocks back the victim through the separate Bullet-vs-character path.
            - Ascending (1053, Atk5): zero damage 1x1 px probe at body half-height; startup36, infinite Active,
              launch SelfLockVel applied at rdf0 with the vertical launch halved from 10.8*FPS to 5.4*FPS. The Demon's own
              reaction watches THIS active skill and, when
              vel_y <= 0 (normal apex or a ceiling cut), sends down+B to cancel via the PatternDownB cancel-transit below.
              Note that "currEffInAir" is state-based ("inAirSet") and does not include Atk5, so this key must be
              encoded with currEffInAir=false even though the Demon is physically off the ground.
              Atk5 frames138..143 are its wind-up/rise animation; frame144 is the held apex pose.
            - Descending (1055, Atk7): starts on that apex transition. Startup0 and infinite Active, body
              hitbox 44x42 at +22 px, 20 damage, downward SelfLockVel applied immediately. GroundImpact stamp
              is now its own hits[0] timeline; CooldownFrames40 ends on frames149..155 (667ms retimed tail).
              It retires and chains hits[1] LeapWave on landing. Atk7 frames144..155 are the descent+impact
              clip; frame144 (apex) is reused at the transition start.
            */
            var DemonFireSlimeLeapSlamBaseHit = new BulletConfig {
                BType = BulletType.Melee,
                Hardness = 10,
                ReflectFireballXIfNotHarder = true,
                GuardBreakerExtraHitCnt = 20,
                RemainsUponHit = true,
                // Ignore character bodies for the whole leap: a jump-in must not shove the boss off its apex,
                // nor may the knocked-back victim drag its landing sideways.
                OmitSoftPushback = true,
                CharacterEmitSfxName = "SlashEmitSpd1",
                HitSfxName = "Melee_Hit2",
            };
            var DemonFireSlimeLeapSlamAscendingHit = new BulletConfig(DemonFireSlimeLeapSlamBaseHit) {
                StartupFrames = 36,
                // Startup-only i-frames. The old "36 + 1 second" grant turned every anti-bullet leap into a
                // 1.6 s invulnerable window; because the leap is re-triggered whenever a bullet is in vision,
                // the boss stayed invulnerable through the whole fight (damage was zeroed before HP/quota).
                StartupInvincibleFrames = 36,
                ActiveFrames = PbPrimitivesOverride.Instance.getUnderlying().MagicRdfCntInfinite,
                CooldownFrames = 0,
                HitStunFrames = 0,
                BlockStunFrames = 0,
                Damage = 0,
                PushbackVelX = 0f,
                PushbackVelY = 0f,
                SelfLockVelX = 3.2f * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS,
                SelfLockVelY = 5.4f * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS,
                SelfLockVelYWhenFlying = PbPrimitivesOverride.Instance.getUnderlying().NoLockVel,
                HitboxOffsetX = 0f,
                HitboxOffsetY = 63f, // CapsuleHalfHeight 1.96875 world units * 32 PPU
                HitboxHalfSizeX = 0.5f,
                HitboxHalfSizeY = 0.5f,
                AnimName = "MeleeSlash3",
                BType = BulletType.Melee,
                MhType = MultiHitType.None,
                SimultaneousMultiHitCnt = 0,
                EmissionInduced = false,
                BlowUp = false,
                RemainsUponHit = true,
                GroundImpactMeleeCollision = false,
                DelaySelfVelToActive = false,
                NoHitAnim = true,
                HitAnimRdfCnt = 0,
                VanishingAnimRdfCnt = 0,
            };
            DemonFireSlimeLeapSlamAscendingHit.SetCancellableFrames(0, PbPrimitivesOverride.MAGIC_RDF_CNT_INFINITE);
            DemonFireSlimeLeapSlamAscendingHit.CancelTransit.Clear();
            DemonFireSlimeLeapSlamAscendingHit.UpsertCancelTransit(
                PbBuilders.EncodePatternForCancelTransit(PbPrimitivesOverride.Instance.getUnderlying().PatternDownB, false, false, false, false, false),
                DemonFireSlimeLeapSlamDescending1Id);
            var DemonFireSlimeLeapSlamDescendingHit = new BulletConfig(DemonFireSlimeLeapSlamBaseHit) {
                StartupFrames = 0,
                StartupInvincibleFrames = 0,
                ActiveFrames = PbPrimitivesOverride.Instance.getUnderlying().MagicRdfCntInfinite,
                CooldownFrames = 40,
                HitStunFrames = 42,
                BlockStunFrames = 30,
                Damage = 20,
                PushbackVelX = 2.0f * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS,
                PushbackVelY = 4.0f * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS,
                SelfLockVelX = 0f,
                SelfLockVelY = -7.0f * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS,
                SelfLockVelYWhenFlying = PbPrimitivesOverride.Instance.getUnderlying().NoLockVel,
                HitboxOffsetX = 0f,
                HitboxOffsetY = 22f,
                HitboxHalfSizeX = 44f,
                HitboxHalfSizeY = 42f,
                AnimName = "MeleeSlash3",
                MhType = MultiHitType.FromGroundImpact,
                SimultaneousMultiHitCnt = 0,
                EmissionInduced = false,
                BlowUp = false,
                RemainsUponHit = true,
                GroundImpactMeleeCollision = true,
                DelaySelfVelToActive = true,
                NoHitAnim = false,
                HitAnimRdfCnt = 45,
                VanishingAnimRdfCnt = 0,
            };
            DemonFireSlimeLeapSlamDescendingHit.SetCancellableFrames(0, 0);
            DemonFireSlimeLeapSlamDescendingHit.CancelTransit.Clear();
            var DemonFireSlimeLeapWaveHit = new BulletConfig(DemonFireSlimeGroundWaveHit) {
                StartupFrames = 0,
                EmissionInduced = false,
            };
            var DemonFireSlimeLeapSlam1 = new Skill {
                Id = DemonFireSlimeLeapSlam1Id,
                MpDelta = 200,
                RecoveryFrames = PbPrimitivesOverride.Instance.getUnderlying().MagicRdfCntInfinite,
                RecoveryFramesOnBlock = PbPrimitivesOverride.Instance.getUnderlying().MagicRdfCntInfinite,
                RecoveryFramesOnHit = PbPrimitivesOverride.Instance.getUnderlying().MagicRdfCntInfinite,
                InvocationType = SkillInvocation.RisingEdge,
                BoundChState = CharacterState.Atk5,
            }.AddHit(DemonFireSlimeLeapSlamAscendingHit);
            underlying.Add(DemonFireSlimeLeapSlam1.Id, DemonFireSlimeLeapSlam1);
            var DemonFireSlimeLeapSlamDescending1 = new Skill {
                Id = DemonFireSlimeLeapSlamDescending1Id,
                RecoveryFrames = DemonFireSlimeLeapSlamDescendingHit.ActiveFrames + DemonFireSlimeLeapSlamDescendingHit.CooldownFrames,
                RecoveryFramesOnBlock = DemonFireSlimeLeapSlamDescendingHit.ActiveFrames + DemonFireSlimeLeapSlamDescendingHit.CooldownFrames,
                RecoveryFramesOnHit = DemonFireSlimeLeapSlamDescendingHit.ActiveFrames + DemonFireSlimeLeapSlamDescendingHit.CooldownFrames,
                InvocationType = SkillInvocation.RisingEdge,
                BoundChState = CharacterState.Atk7,
            }.AddHit(DemonFireSlimeLeapSlamDescendingHit).AddHit(DemonFireSlimeLeapWaveHit);
            underlying.Add(DemonFireSlimeLeapSlamDescending1.Id, DemonFireSlimeLeapSlamDescending1);

            /*
            [RedRidinghood] Slide and dash skills, cloned from BladeGirl's movement skills so her cancel maps cannot leak
            into RedRidinghood (BladeGirlSliding otherwise carries PatternB/DownB -> BladeGirlCrouchSlashId).
            Keep BladeGirl's 21-rdf recovery and self-lock speed so the travel distance matches hers; the
            RedRidinghood clips are longer, so their tail is not reached before the state ends.
            */
            var BladeGirlAirDashing = underlying[PbPrimitivesOverride.BladeGirlAirDashingId];
            BladeGirlAirDashing.Hits[0].DodgeableEdFrame = 8; // dodge window [0, 8) = startup 4 + first 4 active frames
            var RedRidinghoodSliding = new Skill(BladeGirlSliding) {
                Id = RedRidinghoodSlidingId,
                RecoveryFrames = 21,
                RecoveryFramesOnBlock = 21,
                RecoveryFramesOnHit = 21,
                CancellableStFramesCompensation = 0,
            };
            RedRidinghoodSliding.Hits[0].CancelTransit.Clear();
            RedRidinghoodSliding.Hits[0].DodgeableEdFrame = 8; // inherited from BladeGirlSliding; explicit for clarity
            underlying.Add(RedRidinghoodSliding.Id, RedRidinghoodSliding);
            var RedRidinghoodInAirDashing = new Skill(BladeGirlAirDashing) {
                Id = RedRidinghoodInAirDashingId,
                RecoveryFrames = 21,
                RecoveryFramesOnBlock = 21,
                RecoveryFramesOnHit = 21,
            };
            RedRidinghoodInAirDashing.Hits[0].DodgeableEdFrame = 8; // inherited from BladeGirlAirDashing; explicit for clarity
            underlying.Add(RedRidinghoodInAirDashing.Id, RedRidinghoodInAirDashing);
            var RedRidinghoodDashing = new Skill(BladeGirlAirDashing) {
                Id = RedRidinghoodDashingId,
                RecoveryFrames = 21,
                RecoveryFramesOnBlock = 21,
                RecoveryFramesOnHit = 21,
                BoundChState = CharacterState.Dashing,
                AirDashQuotaDelta = 0,
            };
            var RedRidinghoodDashingHit1 = RedRidinghoodDashing.Hits[0];
            RedRidinghoodDashingHit1.DodgeableEdFrame = 8; // inherited from BladeGirlAirDashing; explicit for clarity
            RedRidinghoodDashingHit1.SelfLockVelX = 4.0f * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS;
            RedRidinghoodDashingHit1.SelfLockVelY = PbPrimitivesOverride.Instance.getUnderlying().NoLockVel;
            RedRidinghoodDashingHit1.SelfLockVelYWhenFlying = PbPrimitivesOverride.Instance.getUnderlying().NoLockVel;
            RedRidinghoodDashingHit1.AnimName = "";
            RedRidinghoodDashingHit1.VanishingAnimRdfCnt = 0;
            underlying.Add(RedRidinghoodDashing.Id, RedRidinghoodDashing);

            var RedRidinghoodGroundPistol1 = underlying[PbPrimitivesOverride.RedRidinghoodGroundPistol1Id];
            var RedRidinghoodGroundPistol1Hit1 = RedRidinghoodGroundPistol1.Hits[0];
            RedRidinghoodGroundPistol1Hit1.StartupFrames = 12; // "Atk1" fires at the 6th frame (idx 5) out of 12.
            RedRidinghoodGroundPistol1.RecoveryFrames = RedRidinghoodGroundPistol1Hit1.StartupFrames + RedRidinghoodGroundPistol1Hit1.CooldownFrames;
            RedRidinghoodGroundPistol1.RecoveryFramesOnHit = RedRidinghoodGroundPistol1.RecoveryFrames;
            RedRidinghoodGroundPistol1.RecoveryFramesOnBlock = RedRidinghoodGroundPistol1.RecoveryFrames;
            // Open the cancel window 2 rdf after startup and keep it open through the last cooldown rdf.
            // The PatternB -> next-pistol cancel transit is inherited from PbSkills.
            RedRidinghoodGroundPistol1Hit1.CancellableStFrame = RedRidinghoodGroundPistol1Hit1.StartupFrames + 2;
            RedRidinghoodGroundPistol1Hit1.CancellableEdFrame = RedRidinghoodGroundPistol1Hit1.StartupFrames + RedRidinghoodGroundPistol1Hit1.CooldownFrames + 1;
            RedRidinghoodGroundPistol1Hit1.UpsertCancelTransit(
                PbBuilders.EncodePatternForCancelTransit(PbPrimitivesOverride.Instance.getUnderlying().PatternDownE, false, false, false, false, false),
                RedRidinghoodSlidingId);
            RedRidinghoodGroundPistol1Hit1.UpsertCancelTransit(
                PbBuilders.EncodePatternForCancelTransit(PbPrimitivesOverride.Instance.getUnderlying().PatternFrontE, false, false, false, false, false),
                RedRidinghoodDashingId);
            RedRidinghoodGroundPistol1Hit1.UpsertCancelTransit(
                PbBuilders.EncodePatternForCancelTransit(PbPrimitivesOverride.Instance.getUnderlying().PatternFrontEHoldB, false, false, false, false, false),
                RedRidinghoodDashingId);
            var RedRidinghoodGroundPistol2 = underlying[PbPrimitivesOverride.RedRidinghoodGroundPistol2Id];
            var RedRidinghoodGroundPistol2Hit1 = RedRidinghoodGroundPistol2.Hits[0];
            RedRidinghoodGroundPistol2Hit1.StartupFrames = 15; // "Atk2" fires at the 7th frame (idx 6) out of 16.
            RedRidinghoodGroundPistol2.RecoveryFrames = RedRidinghoodGroundPistol2Hit1.StartupFrames + RedRidinghoodGroundPistol2Hit1.CooldownFrames;
            RedRidinghoodGroundPistol2.RecoveryFramesOnHit = RedRidinghoodGroundPistol2.RecoveryFrames;
            RedRidinghoodGroundPistol2.RecoveryFramesOnBlock = RedRidinghoodGroundPistol2.RecoveryFrames;
            RedRidinghoodGroundPistol2Hit1.CancellableStFrame = RedRidinghoodGroundPistol2Hit1.StartupFrames + 2;
            RedRidinghoodGroundPistol2Hit1.CancellableEdFrame = RedRidinghoodGroundPistol2Hit1.StartupFrames + RedRidinghoodGroundPistol2Hit1.CooldownFrames + 1;
            RedRidinghoodGroundPistol2Hit1.UpsertCancelTransit(
                PbBuilders.EncodePatternForCancelTransit(PbPrimitivesOverride.Instance.getUnderlying().PatternDownE, false, false, false, false, false),
                RedRidinghoodSlidingId);
            RedRidinghoodGroundPistol2Hit1.UpsertCancelTransit(
                PbBuilders.EncodePatternForCancelTransit(PbPrimitivesOverride.Instance.getUnderlying().PatternFrontE, false, false, false, false, false),
                RedRidinghoodDashingId);
            RedRidinghoodGroundPistol2Hit1.UpsertCancelTransit(
                PbBuilders.EncodePatternForCancelTransit(PbPrimitivesOverride.Instance.getUnderlying().PatternFrontEHoldB, false, false, false, false, false),
                RedRidinghoodDashingId);
            var RedRidinghoodGroundPistol3 = underlying[PbPrimitivesOverride.RedRidinghoodGroundPistol3Id];
            var RedRidinghoodGroundPistol3Hit1 = RedRidinghoodGroundPistol3.Hits[0];
            RedRidinghoodGroundPistol3Hit1.StartupFrames = 20; // "Atk3" fires at the 17th frame (idx 16) out of 25.
            RedRidinghoodGroundPistol3Hit1.CooldownFrames = 40;
            // 64 rdf matches the retimed 1072 ms Atk3 tag; the bullet's own lifetime stays 20+360+40.
            RedRidinghoodGroundPistol3.RecoveryFrames = 64;
            RedRidinghoodGroundPistol3.RecoveryFramesOnHit = RedRidinghoodGroundPistol3.RecoveryFrames;
            RedRidinghoodGroundPistol3.RecoveryFramesOnBlock = RedRidinghoodGroundPistol3.RecoveryFrames;
            // These three hits are copy-constructed from "PbSkills.BasicPistolBulletAir" too, so they also carry the deleted
            // "SFX/PistolEmit" address (it resolves to nothing now -- "SFX/PistolEmit1" is the registered clip) and would
            // fire silently. Repoint them to the same shot as the hunter pistol.
            RedRidinghoodGroundPistol1Hit1.FireballEmitSfxName = "gen_00_compensated";
            RedRidinghoodGroundPistol2Hit1.FireballEmitSfxName = "gen_00_compensated";
            RedRidinghoodGroundPistol3Hit1.FireballEmitSfxName = "gen_00_compensated";
            var HunterPistol = underlying[PbPrimitivesOverride.HunterPistolId];
            var HunterPistolHit1 = HunterPistol.Hits[0];
            var HunterPistolAir = underlying[PbPrimitivesOverride.HunterPistolAirId];
            var HunterPistolAirHit1 = HunterPistolAir.Hits[0];
            var HunterPistolWall = underlying[PbPrimitivesOverride.HunterPistolWallId];
            var HunterPistolWallHit1 = HunterPistolWall.Hits[0];
            var HunterPistolWalking = underlying[PbPrimitivesOverride.HunterPistolWalkingId];
            var HunterPistolWalkingHit1 = HunterPistolWalking.Hits[0];
            var HunterPistolCrouch = underlying[PbPrimitivesOverride.HunterPistolCrouchId];
            var HunterPistolCrouchHit1 = HunterPistolCrouch.Hits[0];
            //HunterPistolHit1.FireballEmitSfxName = "PistolEmit1_compensated";
            // One plain assignment per skill: each of these five bullets is its own "BulletConfig" (they only inherit the
            // base values by value-copy in "PbSkills"), so chaining through "HunterPistolHit1.FireballEmitSfxName" here
            // would be an extra indirection, not a shared field.
            // Play the raw gen_00 asset: the "_compensated" copy strips 1.5-8 kHz for a bright endpoint and
            // audibly dulls the shot on the current path.
            HunterPistolHit1.FireballEmitSfxName = "gen_00";
            HunterPistolAirHit1.FireballEmitSfxName = "gen_00";
            HunterPistolWallHit1.FireballEmitSfxName = "gen_00";
            HunterPistolWalkingHit1.FireballEmitSfxName = "gen_00";
            HunterPistolCrouchHit1.FireballEmitSfxName = "gen_00";
            // [NOTE] "HunterChargedPistol*" is deliberately untouched here: the charged skill and its bullet keep
            RedRidinghoodGroundPistol1Hit1.Speed = 9.0f * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS;
            RedRidinghoodGroundPistol1Hit1.AirLinearDamping = 0.5f;
            RedRidinghoodGroundPistol2Hit1.Speed = 9.0f * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS;
            RedRidinghoodGroundPistol2Hit1.AirLinearDamping = 0.5f;
            RedRidinghoodGroundPistol3Hit1.Speed = 9.0f * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS;
            RedRidinghoodGroundPistol3Hit1.AirLinearDamping = 0.5f;
            // [RedRidinghood] The old four-hit "InAirAtk1" volley is split into four single-shot skills bound to the
            // four single-flash Aseprite tags "InAirAtk1", "Atk4", "Atk5" and "Atk6". Each shot keeps the bullet
            // config of its original round ("Atk4..6" are rounds 2..4, including their staggered HitboxOffsetY and
            // AirLinearDamping), spends 1 "Atk1Magazine" quota, and ends after StartupFrames + CooldownFrames.
            // - InAirAtk1 keeps round 1's StartupFrames=11 (0.200 s; the "InAirAtk1" tag flashes on its 6th frame,
            //   5 * 40 ms in) and the volley's CooldownFrames=12.
            // - Atk4/Atk5/Atk6 use StartupFrames=1 (their tags flash on the very first frame) and inherit
            //   CooldownFrames=12.
            // - A one-hit skill must clear "SimultaneousMultiHitCnt" (the volley used it to burst-create rounds 2..4
            //   on the cast rdf) and "EmissionInduced", or the cast would advance "active_skill_hit" to 4. Each split
            //   shot also restores its own "FireballEmitSfxName", since it no longer shares the cast rdf with round 1.
            // - B-cancel windows run from the first active rdf (1 + StartupFrames) through recovery end
            //   (StartupFrames + 1 + CooldownFrames): InAirAtk1 -> Atk4 -> Atk5 -> Atk6, Atk6 has no cancel.
            //   "currEffInAir" is state-based ("inAirSet" in "PbConsts.h"): only InAirAtk1 is in that set, so the
            //   InAirAtk1 transit is encoded with currEffInAir=true while the Atk4/Atk5 transits use false (like
            //   DemonFireSlime's Atk5 cancel-transit) even though she is still physically in the air.
            var RedRidinghoodPistolAir = new Skill(BlackShooter1RapidFire) {
                Id = PbPrimitivesOverride.RedRidinghoodPistolAirId,
                BoundChState = CharacterState.InAirAtk1,
                // Keep her air shot on the pistol magazine instead of inheriting BlackShooter1's enemy MP cost.
                MpDelta = 0,
                Atk1MagazineDelta = 1,
            };
            var RedRidinghoodPistolAirHit1 = RedRidinghoodPistolAir.Hits[0];
            var RedRidinghoodPistolAirHit2 = RedRidinghoodPistolAir.Hits[1];
            var RedRidinghoodPistolAirHit3 = RedRidinghoodPistolAir.Hits[2];
            var RedRidinghoodPistolAirHit4 = RedRidinghoodPistolAir.Hits[3];
            RedRidinghoodPistolAirHit1.AnimName = "PistolBullet3";
            RedRidinghoodPistolAirHit2.AnimName = "PistolBullet3";
            RedRidinghoodPistolAirHit3.AnimName = "PistolBullet3";
            RedRidinghoodPistolAirHit4.AnimName = "PistolBullet3";
            RedRidinghoodPistolAirHit1.StartupFrames = 11; // 0.200 s
            int RedRidinghoodPistolAirCooldownFrames = RedRidinghoodPistolAirHit1.CooldownFrames; // 12 rdf, inherited from BlackShooter1RapidFire
            RedRidinghoodPistolAirHit1.SimultaneousMultiHitCnt = 0;
            RedRidinghoodPistolAirHit1.EmissionInduced = false;
            RedRidinghoodPistolAirHit1.CancellableStFrame = 1 + RedRidinghoodPistolAirHit1.StartupFrames;
            RedRidinghoodPistolAirHit1.CancellableEdFrame = RedRidinghoodPistolAirHit1.StartupFrames + 1 + RedRidinghoodPistolAirCooldownFrames;
            RedRidinghoodPistolAirHit1.UpsertCancelTransit(
                PbBuilders.EncodePatternForCancelTransit(PbPrimitivesOverride.Instance.getUnderlying().PatternB, true, false, false, false, false),
                RedRidinghoodPistolAirAtk4Id);
            RedRidinghoodPistolAir.Hits.Clear();
            RedRidinghoodPistolAir.AddHit(RedRidinghoodPistolAirHit1);
            RedRidinghoodPistolAir.RecoveryFrames = RedRidinghoodPistolAirHit1.StartupFrames + RedRidinghoodPistolAirCooldownFrames;
            RedRidinghoodPistolAir.RecoveryFramesOnBlock = RedRidinghoodPistolAir.RecoveryFrames;
            RedRidinghoodPistolAir.RecoveryFramesOnHit = RedRidinghoodPistolAir.RecoveryFrames;
            underlying.Add(RedRidinghoodPistolAir.Id, RedRidinghoodPistolAir);

            var RedRidinghoodPistolAirAtk4 = new Skill(RedRidinghoodPistolAir) {
                Id = RedRidinghoodPistolAirAtk4Id,
                BoundChState = CharacterState.Atk4,
            };
            RedRidinghoodPistolAirHit2.StartupFrames = 1;
            RedRidinghoodPistolAirHit2.CooldownFrames = RedRidinghoodPistolAirCooldownFrames;
            RedRidinghoodPistolAirHit2.SimultaneousMultiHitCnt = 0;
            RedRidinghoodPistolAirHit2.EmissionInduced = false;
            RedRidinghoodPistolAirHit2.FireballEmitSfxName = "gen_00_compensated";
            RedRidinghoodPistolAirHit2.CancellableStFrame = 1 + RedRidinghoodPistolAirHit2.StartupFrames;
            RedRidinghoodPistolAirHit2.CancellableEdFrame = RedRidinghoodPistolAirHit2.StartupFrames + 1 + RedRidinghoodPistolAirCooldownFrames;
            RedRidinghoodPistolAirHit2.UpsertCancelTransit(
                PbBuilders.EncodePatternForCancelTransit(PbPrimitivesOverride.Instance.getUnderlying().PatternB, false, false, false, false, false),
                RedRidinghoodPistolAirAtk5Id);
            RedRidinghoodPistolAirAtk4.Hits.Clear();
            RedRidinghoodPistolAirAtk4.AddHit(RedRidinghoodPistolAirHit2);
            RedRidinghoodPistolAirAtk4.RecoveryFrames = RedRidinghoodPistolAirHit2.StartupFrames + RedRidinghoodPistolAirCooldownFrames;
            RedRidinghoodPistolAirAtk4.RecoveryFramesOnBlock = RedRidinghoodPistolAirAtk4.RecoveryFrames;
            RedRidinghoodPistolAirAtk4.RecoveryFramesOnHit = RedRidinghoodPistolAirAtk4.RecoveryFrames;
            underlying.Add(RedRidinghoodPistolAirAtk4.Id, RedRidinghoodPistolAirAtk4);

            var RedRidinghoodPistolAirAtk5 = new Skill(RedRidinghoodPistolAir) {
                Id = RedRidinghoodPistolAirAtk5Id,
                BoundChState = CharacterState.Atk5,
            };
            RedRidinghoodPistolAirHit3.StartupFrames = 1;
            RedRidinghoodPistolAirHit3.CooldownFrames = RedRidinghoodPistolAirCooldownFrames;
            RedRidinghoodPistolAirHit3.SimultaneousMultiHitCnt = 0;
            RedRidinghoodPistolAirHit3.EmissionInduced = false;
            RedRidinghoodPistolAirHit3.FireballEmitSfxName = "gen_00_compensated";
            RedRidinghoodPistolAirHit3.CancellableStFrame = 1 + RedRidinghoodPistolAirHit3.StartupFrames;
            RedRidinghoodPistolAirHit3.CancellableEdFrame = RedRidinghoodPistolAirHit3.StartupFrames + 1 + RedRidinghoodPistolAirCooldownFrames;
            RedRidinghoodPistolAirHit3.UpsertCancelTransit(
                PbBuilders.EncodePatternForCancelTransit(PbPrimitivesOverride.Instance.getUnderlying().PatternB, false, false, false, false, false),
                RedRidinghoodPistolAirAtk6Id);
            RedRidinghoodPistolAirAtk5.Hits.Clear();
            RedRidinghoodPistolAirAtk5.AddHit(RedRidinghoodPistolAirHit3);
            RedRidinghoodPistolAirAtk5.RecoveryFrames = RedRidinghoodPistolAirHit3.StartupFrames + RedRidinghoodPistolAirCooldownFrames;
            RedRidinghoodPistolAirAtk5.RecoveryFramesOnBlock = RedRidinghoodPistolAirAtk5.RecoveryFrames;
            RedRidinghoodPistolAirAtk5.RecoveryFramesOnHit = RedRidinghoodPistolAirAtk5.RecoveryFrames;
            underlying.Add(RedRidinghoodPistolAirAtk5.Id, RedRidinghoodPistolAirAtk5);

            var RedRidinghoodPistolAirAtk6 = new Skill(RedRidinghoodPistolAir) {
                Id = RedRidinghoodPistolAirAtk6Id,
                BoundChState = CharacterState.Atk6,
            };
            RedRidinghoodPistolAirHit4.StartupFrames = 1;
            RedRidinghoodPistolAirHit4.CooldownFrames = RedRidinghoodPistolAirCooldownFrames;
            RedRidinghoodPistolAirHit4.SimultaneousMultiHitCnt = 0;
            RedRidinghoodPistolAirHit4.EmissionInduced = false;
            RedRidinghoodPistolAirHit4.FireballEmitSfxName = "gen_00_compensated";
            RedRidinghoodPistolAirHit4.CancelTransit.Clear();
            RedRidinghoodPistolAirHit4.CancellableStFrame = 0;
            RedRidinghoodPistolAirHit4.CancellableEdFrame = 0;
            RedRidinghoodPistolAirAtk6.Hits.Clear();
            RedRidinghoodPistolAirAtk6.AddHit(RedRidinghoodPistolAirHit4);
            RedRidinghoodPistolAirAtk6.RecoveryFrames = RedRidinghoodPistolAirHit4.StartupFrames + RedRidinghoodPistolAirCooldownFrames;
            RedRidinghoodPistolAirAtk6.RecoveryFramesOnBlock = RedRidinghoodPistolAirAtk6.RecoveryFrames;
            RedRidinghoodPistolAirAtk6.RecoveryFramesOnHit = RedRidinghoodPistolAirAtk6.RecoveryFrames;
            underlying.Add(RedRidinghoodPistolAirAtk6.Id, RedRidinghoodPistolAirAtk6);
            // [RedRidinghood] InAirAtk2 melee follow-up. Its 1260 ms clip is 76 rdf at 60 rdf/s.
            // The hitbox covers the lower part of her capsule: offset (0, -halfCapsuleHeight) and
            // half-size (halfCapsuleWidth, 0.5 * halfCapsuleHeight), in canvas pixels before "rectifyByPPU".
            var RedRidinghoodCfg = PbCharactersOverride.Instance.getUnderlying()[PbPrimitivesOverride.SPECIES_RED_RIDINGHOOD];
            float RedRidinghoodHalfCapsuleHeightPx = RedRidinghoodCfg.CapsuleHalfHeight * DEFAULT_PIXELS_PER_UNIT;
            float RedRidinghoodHalfCapsuleWidthPx = RedRidinghoodCfg.CapsuleRadius * DEFAULT_PIXELS_PER_UNIT;

            var RedRidinghoodAirMeleeHit1 = new BulletConfig(BladeGirlAirSlash1Hit1);
            RedRidinghoodAirMeleeHit1.StartupFrames = 16;
            RedRidinghoodAirMeleeHit1.ActiveFrames = 8;
            RedRidinghoodAirMeleeHit1.CooldownFrames = 35;
            RedRidinghoodAirMeleeHit1.HitboxOffsetX = 0f;
            RedRidinghoodAirMeleeHit1.HitboxOffsetY = -0.5f*RedRidinghoodHalfCapsuleHeightPx;
            RedRidinghoodAirMeleeHit1.HitboxHalfSizeX = 2*RedRidinghoodHalfCapsuleWidthPx;
            RedRidinghoodAirMeleeHit1.HitboxHalfSizeY = 0.8f * RedRidinghoodHalfCapsuleHeightPx;
            RedRidinghoodAirMeleeHit1.DelaySelfVelToActive = true;
            // InAirAtk2 is a melee follow-up, not a shot, so it uses the air-slash whoosh and spark.
            RedRidinghoodAirMeleeHit1.CharacterEmitSfxName = "Whoosh2";
            RedRidinghoodAirMeleeHit1.HitSfxName = "SlashHit1";
            RedRidinghoodAirMeleeHit1.HitVfxAnimName = "MeleeSlashAir";
            RedRidinghoodAirMeleeHit1.SetSelfLockVel(
                PbPrimitivesOverride.Instance.getUnderlying().NoLockVel,
                5.2f * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS,
                PbPrimitivesOverride.Instance.getUnderlying().NoLockVel);

            var RedRidinghoodAirMelee = new Skill {
                Id = RedRidinghoodAirMeleeId,
                BoundChState = CharacterState.InAirAtk2,
                Atk1MagazineDelta = 1,
                RecoveryFrames = (RedRidinghoodAirMeleeHit1.StartupFrames + RedRidinghoodAirMeleeHit1.ActiveFrames + RedRidinghoodAirMeleeHit1.CooldownFrames),
                RecoveryFramesOnBlock = (RedRidinghoodAirMeleeHit1.StartupFrames + RedRidinghoodAirMeleeHit1.ActiveFrames + RedRidinghoodAirMeleeHit1.CooldownFrames),
                RecoveryFramesOnHit = (RedRidinghoodAirMeleeHit1.StartupFrames + RedRidinghoodAirMeleeHit1.ActiveFrames + RedRidinghoodAirMeleeHit1.CooldownFrames),
            }.AddHit(RedRidinghoodAirMeleeHit1);
            underlying.Add(RedRidinghoodAirMelee.Id, RedRidinghoodAirMelee);

            HunterPistolHit1.Speed = 9.0f * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS;
            HunterPistolHit1.AirLinearDamping = 0.5f;
            HunterPistolHit1.Damage = 4;
            HunterPistolHit1.StartupFrames = 4;
            HunterPistolHit1.CooldownFrames = 6;
            HunterPistolHit1.CancellableStFrame = HunterPistolHit1.StartupFrames + 3;
            HunterPistolHit1.CancellableEdFrame = HunterPistolHit1.StartupFrames + HunterPistolHit1.CooldownFrames + 1;
            HunterPistol.RecoveryFrames = HunterPistolHit1.StartupFrames + HunterPistolHit1.CooldownFrames;
            HunterPistol.RecoveryFramesOnBlock = HunterPistol.RecoveryFrames;
            HunterPistol.RecoveryFramesOnHit = HunterPistol.RecoveryFrames;
            HunterPistolAirHit1.Speed = HunterPistolHit1.Speed;
            HunterPistolAirHit1.AirLinearDamping = HunterPistolHit1.AirLinearDamping;
            HunterPistolAirHit1.Damage = HunterPistolHit1.Damage;
            HunterPistolAirHit1.StartupFrames = HunterPistolHit1.StartupFrames;
            HunterPistolAirHit1.CooldownFrames = HunterPistolHit1.CooldownFrames;
            HunterPistolAirHit1.CancellableStFrame = HunterPistolAirHit1.StartupFrames + 3;
            HunterPistolAirHit1.CancellableEdFrame = HunterPistolAirHit1.StartupFrames + HunterPistolAirHit1.CooldownFrames + 1;
            HunterPistolAir.RecoveryFrames = HunterPistolAirHit1.StartupFrames + HunterPistolAirHit1.CooldownFrames;
            HunterPistolAir.RecoveryFramesOnBlock = HunterPistolAir.RecoveryFrames;
            HunterPistolAir.RecoveryFramesOnHit = HunterPistolAir.RecoveryFrames;
            HunterPistolWallHit1.Speed = HunterPistolHit1.Speed;
            HunterPistolWallHit1.AirLinearDamping = HunterPistolHit1.AirLinearDamping;
            HunterPistolWallHit1.Damage = HunterPistolHit1.Damage;
            HunterPistolWallHit1.StartupFrames = HunterPistolHit1.StartupFrames;
            HunterPistolWallHit1.CooldownFrames = HunterPistolHit1.CooldownFrames;
            HunterPistolWallHit1.CancellableStFrame = HunterPistolWallHit1.StartupFrames + 3;
            HunterPistolWallHit1.CancellableEdFrame = HunterPistolWallHit1.StartupFrames + HunterPistolWallHit1.CooldownFrames + 1;
            HunterPistolWall.RecoveryFrames = HunterPistolWallHit1.StartupFrames + HunterPistolWallHit1.CooldownFrames;
            HunterPistolWall.RecoveryFramesOnBlock = HunterPistolWall.RecoveryFrames;
            HunterPistolWall.RecoveryFramesOnHit = HunterPistolWall.RecoveryFrames;
            HunterPistolWalkingHit1.Speed = HunterPistolHit1.Speed;
            HunterPistolWalkingHit1.AirLinearDamping = HunterPistolHit1.AirLinearDamping;
            HunterPistolWalkingHit1.Damage = HunterPistolHit1.Damage;
            HunterPistolWalkingHit1.StartupFrames = HunterPistolHit1.StartupFrames;
            HunterPistolWalkingHit1.CooldownFrames = HunterPistolHit1.CooldownFrames;
            HunterPistolWalkingHit1.CancellableStFrame = HunterPistolWalkingHit1.StartupFrames + 3;
            HunterPistolWalkingHit1.CancellableEdFrame = HunterPistolWalkingHit1.StartupFrames + HunterPistolWalkingHit1.CooldownFrames + 1;
            HunterPistolWalking.RecoveryFrames = HunterPistolWalkingHit1.StartupFrames + HunterPistolWalkingHit1.CooldownFrames;
            HunterPistolWalking.RecoveryFramesOnBlock = HunterPistolWalking.RecoveryFrames;
            HunterPistolWalking.RecoveryFramesOnHit = HunterPistolWalking.RecoveryFrames;
            HunterPistolCrouchHit1.Speed = HunterPistolHit1.Speed;
            HunterPistolCrouchHit1.AirLinearDamping = HunterPistolHit1.AirLinearDamping;
            HunterPistolCrouchHit1.Damage = HunterPistolHit1.Damage;
            HunterPistolCrouchHit1.StartupFrames = HunterPistolHit1.StartupFrames;
            HunterPistolCrouchHit1.CooldownFrames = HunterPistolHit1.CooldownFrames;
            HunterPistolCrouchHit1.CancellableStFrame = HunterPistolCrouchHit1.StartupFrames + 3;
            HunterPistolCrouchHit1.CancellableEdFrame = HunterPistolCrouchHit1.StartupFrames + HunterPistolCrouchHit1.CooldownFrames + 1;
            HunterPistolCrouch.RecoveryFrames = HunterPistolCrouchHit1.StartupFrames + HunterPistolCrouchHit1.CooldownFrames;
            HunterPistolCrouch.RecoveryFramesOnBlock = HunterPistolCrouch.RecoveryFrames;
            HunterPistolCrouch.RecoveryFramesOnHit = HunterPistolCrouch.RecoveryFrames;
            // [BountyHunter] Slide through enemies: omit soft pushback during the slide (single-hit Melee).
            var BountyhunterSliding = underlying[PbPrimitivesOverride.HunterSlidingId];
            BountyhunterSliding.Hits[0].OmitSoftPushback = true;
            BountyhunterSliding.Hits[0].DodgeableEdFrame = 8; // dodge window [0, 8) = startup 4 + first 4 active frames
            /*
            [Policeman1] Keep HunterPistol's quick 4-rdf draw and 6-rdf round tail, but hold the officer in
            recovery for 50 rdf from cast (5/6 second at 60 Hz); one shot every 10 rdf was too oppressive.
            The 168 ms three-pose Atk1 is unchanged and holds its last pose for the rest of the longer recovery.
            */
            var Policeman1Pistol1 = underlying[PbPrimitivesOverride.Policeman1Pistol1Id];
            var Policeman1Pistol1Hit1 = Policeman1Pistol1.Hits[0];
            Policeman1Pistol1Hit1.StartupFrames = 4;
            Policeman1Pistol1Hit1.CooldownFrames = 6;
            Policeman1Pistol1Hit1.CancellableStFrame = Policeman1Pistol1Hit1.StartupFrames + 3;
            Policeman1Pistol1Hit1.CancellableEdFrame = Policeman1Pistol1Hit1.StartupFrames + Policeman1Pistol1Hit1.CooldownFrames + 1;
            Policeman1Pistol1.RecoveryFrames = 50; // 5/6 second at 60 rdf/s
            Policeman1Pistol1.RecoveryFramesOnBlock = Policeman1Pistol1.RecoveryFrames;
            Policeman1Pistol1.RecoveryFramesOnHit = Policeman1Pistol1.RecoveryFrames;
            Policeman1Pistol1Hit1.FireballEmitSfxName = "gen_00_compensated";
            // [BlackShooter2] The aiming ray is cast from the bullet's own muzzle offset, so this also sets where the line
            // starts on his sprite (canvas pixels: his arm hangs around y=18..24 with the feet at y=33).
            underlying[9001u].Hits[0].SetHitboxOffsets(16f, 18f);
            // [BlackShooter2] The pistol round's hitbox is fitted to the SMALLEST "Active" frame of "PistolBullet3" (14x10 px),
            // so it can never extend past the visible bullet on any frame of its flight.
            var BlackShooter2Pistol = underlying[PbPrimitives.BlackShooter2PistolId];
            var BlackShooter2PistolHit1 = BlackShooter2Pistol.Hits[0];
            BlackShooter2PistolHit1.HitboxHalfSizeX = 7f;
            BlackShooter2PistolHit1.HitboxHalfSizeY = 5f;
            // [AdhocBomb/AdhocFreezerBomb] Both pickable bombs throw on the same timing: the projectile starts up
            // in 15 rdf and the skill recovers in StartupFrames + CooldownFrames = 35 rdf.
            var AdhocBomb = underlying[PbPrimitivesOverride.AdhocBombId];
            var AdhocBombProjectile = AdhocBomb.Hits[0];
            AdhocBombProjectile.StartupFrames = 15;
            AdhocBombProjectile.CooldownFrames = 20;
            AdhocBomb.RecoveryFrames = AdhocBombProjectile.StartupFrames + AdhocBombProjectile.CooldownFrames;
            AdhocBomb.RecoveryFramesOnBlock = AdhocBomb.RecoveryFrames;
            AdhocBomb.RecoveryFramesOnHit = AdhocBomb.RecoveryFrames;
            var AdhocFreezerBomb = underlying[PbPrimitivesOverride.AdhocFreezerBombId];
            var AdhocFreezerBombProjectile = AdhocFreezerBomb.Hits[0];
            AdhocFreezerBombProjectile.StartupFrames = 15;
            AdhocFreezerBombProjectile.CooldownFrames = 20;
            AdhocFreezerBomb.RecoveryFrames = AdhocFreezerBombProjectile.StartupFrames + AdhocFreezerBombProjectile.CooldownFrames;
            AdhocFreezerBomb.RecoveryFramesOnBlock = AdhocFreezerBomb.RecoveryFrames;
            AdhocFreezerBomb.RecoveryFramesOnHit = AdhocFreezerBomb.RecoveryFrames;
            rectifyByPPU();
            _initialized = true;
            return _initialized;
        }
        private void rectifyByPPU() {
            foreach (var s in underlying.Values) {
                foreach (var b in s.Hits) {
                    b.BeamVisualSizeY /= DEFAULT_PIXELS_PER_UNIT;
                    b.HitboxHalfSizeX /= DEFAULT_PIXELS_PER_UNIT;
                    b.HitboxHalfSizeY /= DEFAULT_PIXELS_PER_UNIT;
                    b.HitboxOffsetX /= DEFAULT_PIXELS_PER_UNIT;
                    b.HitboxOffsetY /= DEFAULT_PIXELS_PER_UNIT;
                    b.HitboxSizeIncX /= DEFAULT_PIXELS_PER_UNIT;
                    b.HitboxSizeIncY /= DEFAULT_PIXELS_PER_UNIT;
                    b.Speed /= DEFAULT_PIXELS_PER_UNIT;
                    if (PbPrimitivesOverride.Instance.getUnderlying().NoLockVel != b.SelfLockVelX) {
                        b.SelfLockVelX /= DEFAULT_PIXELS_PER_UNIT;
                    }
                    if (PbPrimitivesOverride.Instance.getUnderlying().NoLockVel != b.SelfLockVelY) {
                        b.SelfLockVelY /= DEFAULT_PIXELS_PER_UNIT;
                    }
                    if (PbPrimitivesOverride.Instance.getUnderlying().NoLockVel != b.SelfLockVelYWhenFlying) {
                        b.SelfLockVelYWhenFlying /= DEFAULT_PIXELS_PER_UNIT;
                    }
                    if (PbPrimitivesOverride.Instance.getUnderlying().NoLockVel != b.PushbackVelX) {
                        b.PushbackVelX /= DEFAULT_PIXELS_PER_UNIT;
                    }
                    if (PbPrimitivesOverride.Instance.getUnderlying().NoLockVel != b.PushbackVelY) {
                        b.PushbackVelY /= DEFAULT_PIXELS_PER_UNIT;
                    }
                    // "BulletConfig.missile_vision_*" are lengths too (see "PbSkills.HopperMissileDemo"); "MissileAngularSpeed" is rad/s, hence NOT rectified here.
                    if (b.HasMissileVisionOffsetX) {
                        b.MissileVisionOffsetX = b.MissileVisionOffsetX / DEFAULT_PIXELS_PER_UNIT;
                    }
                    if (b.HasMissileVisionOffsetY) {
                        b.MissileVisionOffsetY = b.MissileVisionOffsetY / DEFAULT_PIXELS_PER_UNIT;
                    }
                    if (b.HasMissileVisionHalfHeight) {
                        b.MissileVisionHalfHeight = b.MissileVisionHalfHeight / DEFAULT_PIXELS_PER_UNIT;
                    }
                    if (b.HasMissileVisionTopRadius) {
                        b.MissileVisionTopRadius = b.MissileVisionTopRadius / DEFAULT_PIXELS_PER_UNIT;
                    }
                    if (b.HasMissileVisionBottomRadius) {
                        b.MissileVisionBottomRadius = b.MissileVisionBottomRadius / DEFAULT_PIXELS_PER_UNIT;
                    }
                    if (b.HasSpinPivotOffsetX) {
                        b.SpinPivotOffsetX = b.SpinPivotOffsetX / DEFAULT_PIXELS_PER_UNIT;
                    }
                    if (b.HasSpinPivotOffsetY) {
                        b.SpinPivotOffsetY = b.SpinPivotOffsetY / DEFAULT_PIXELS_PER_UNIT;
                    }
                    if (b.HasVisionOffsetX) {
                        b.VisionOffsetX = b.VisionOffsetX / DEFAULT_PIXELS_PER_UNIT;
                    }
                    if (b.HasVisionOffsetY) {
                        b.VisionOffsetY = b.VisionOffsetY / DEFAULT_PIXELS_PER_UNIT;
                    }
                    if (b.HasVisionSizeX) {
                        b.VisionSizeX = b.VisionSizeX / DEFAULT_PIXELS_PER_UNIT;
                    }
                    if (b.HasVisionSizeY) {
                        b.VisionSizeY = b.VisionSizeY / DEFAULT_PIXELS_PER_UNIT;
                    }
                    /*
                    [REMINDER] A summoned NPC is spawned at the carrier bullet's own "HitboxOffsetX/Y" (see "BaseBattle::summonNpc"), which is already rectified above -- "BulletConfig" no longer carries a separate summon offset list.
                    */
                }
            }
        }
    }
}
