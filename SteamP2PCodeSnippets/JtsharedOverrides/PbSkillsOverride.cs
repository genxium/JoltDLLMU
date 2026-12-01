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
            BladeGirlDiverImpactHit1.MeleeHitSelfStunFrames = PbPrimitivesOverride.DEFAULT_MELEE_HIT_SELF_STUN_FRAMES;

            BladeGirlGroundSlash1Hit1.Damage = 8;
            BladeGirlGroundSlash1Hit1.HitboxOffsetX = 24.5f; // "Atk1" f34: loose-red box 53..86 x 38..76 (995 px, 75.0%)
            BladeGirlGroundSlash1Hit1.HitboxOffsetY = 30.5f;
            BladeGirlGroundSlash1Hit1.HitboxHalfSizeX = 17f;
            BladeGirlGroundSlash1Hit1.HitboxHalfSizeY = 19.5f;
            BladeGirlGroundSlash1Hit1.HitSfxName = "SlashHit1";
            BladeGirlGroundSlash1Hit1.CharacterEmitSfxName = "Whoosh1";
            BladeGirlGroundSlash1Hit1.MeleeHitSelfStunFrames = 0;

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

            var BladeGirlCrouchSlash1 = underlying[PbPrimitivesOverride.BladeGirlCrouchSlashId];
            var BladeGirlCrouchSlash1Hit1 = BladeGirlCrouchSlash1.Hits[0];
            BladeGirlCrouchSlash1Hit1.HitboxOffsetX = 27f; // "CrouchAtk1" f134: loose-red box 68..97 x 67..80 (319 px, 76.0%)
            BladeGirlCrouchSlash1Hit1.HitboxOffsetY = 14f;
            BladeGirlCrouchSlash1Hit1.HitboxHalfSizeX = 15f;
            BladeGirlCrouchSlash1Hit1.HitboxHalfSizeY = 7f;

            var BladeGirlDragonPunch = underlying[PbPrimitivesOverride.BladeGirlDragonPunchId];
            var BladeGirlDragonPunchHit1 = BladeGirlDragonPunch.Hits[0];
            BladeGirlDragonPunchHit1.HitboxOffsetX = 15.5f; // "Atk6" f137: loose-red box 44..80 x 1..71 (1976 px, 75.2%)
            BladeGirlDragonPunchHit1.HitboxOffsetY = 37.5f;
            BladeGirlDragonPunchHit1.HitboxHalfSizeX = 18.5f;
            BladeGirlDragonPunchHit1.HitboxHalfSizeY = 35.5f;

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

            HOW CONSECUTIVE HITS ARE SCHEDULED IN THIS ENGINE (see "BaseBattle::postPhysicsUpdateMTBarrier2"):
            there is no per-hit timer. A skill's "hits[i+1]" bullet is only created when the "hits[i]" bullet actually vanishes,
            and that happens in two cases:
            - the bullet touched something and "RemainsUponHit == false", or
            - "MhType == FromPrevHitActualOrActiveTimeUp" and its active window just ran out.
            Everything else ("FromPrevHitAnyway" and friends) only chains when the bullet is force-vanished, e.g. because the
            attacker's ch_state/skill ended -- which is how "Wolverine1Summon1" chains, but far too late for a combo here.
            So hits[0..2] use "FromPrevHitActualOrActiveTimeUp" with a short 2-rdf active window, and each following
            "StartupFrames" is measured from the frame its bullet is created:
            hits[0] active 13 -> (startup 10) hits[1] active 24 -> (startup 11) hits[2] active 36 -> (startup 5) hits[3] active 42.
            A whiffed stage vanishes 2 rdf later instead of on contact, so everything after it drifts up to +2 rdf per whiff
            (hits[3] then lands at 44, 46 or 48 rdf at worst) -- that is the price of this engine having no per-hit timer.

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
                // See "PbCharactersOverride" for the capacity side ("GaugedMagazineIv", quota cap 2, "GaugeRequired == 100").
                SuperAtkGaugeDelta = 1,
            };

            var BladeGirlGroundSlash4Hit1 = new BulletConfig(BladeGirlGroundSlash3Hit1)
                .SetStartupFrames(12) // 200 ms, the "f83" cleave
                .SetActiveFrames(2)   // [WARNING] Deliberately short, see the scheduling note above; this is also the hit window
                .SetCooldownFrames(1)
                .SetDamage(10)
                .SetMeleeHitSelfStunFrames(PbPrimitivesOverride.BATTLE_DYNAMICS_FPS / 12) // the same feedback as "Atk3"
                // "f83": bright slash arc 42..100 x 64..81, pivot == (55.5, 87). NOTE: the arc is much thinner than "Atk1/2/3"'s,
                // so the strict "slash-red/box-area >= 75%" fit would collapse to its dense right tip (68..97 x 67..80). The box
                // below covers the whole visible sweep instead, which is what the cleave should actually hit.
                .SetHitboxOffsets(15.5f, 15f)
                .SetHitboxHalfSizes(29f, 9f)
                .SetPushbacks(0.5f * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS, -0.5f * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS)
                // [REMINDER] "false" is intended: "hits[1]" is only spawned when this bullet vanishes, and "false" makes it vanish
                // on contact -- i.e. the follow-up cuts are hit-confirmed, exactly like a real combo finisher.
                .SetRemainsUponHit(false)
                .SetMhType(MultiHitType.FromPrevHitActualOrActiveTimeUp);

            var BladeGirlGroundSlash4Hit2 = new BulletConfig(BladeGirlGroundSlash4Hit1)
                .SetStartupFrames(10) // hits[0] vanishes on contact at ~rdf 13, first active frame == 13 + 10 + 1 == 24 rdf == 400 ms (f85)
                .SetActiveFrames(2)
                .SetCooldownFrames(1)
                .SetDamage(6)
                .SetHitStunFrames(18) // spin ticks must not stun-lock as long as the finisher
                .SetMeleeHitSelfStunFrames(0)
                // "f85": bright crescent marks 37..97 x 59..83, pivot == (62, 87) -- the whirl's first pass in front of her.
                .SetHitboxOffsets(5f, 16.5f)
                .SetHitboxHalfSizes(30f, 12f)
                .SetPushbacks(0.3f * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS, -0.3f * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS)
                .SetRemainsUponHit(false)
                .SetMhType(MultiHitType.FromPrevHitActualOrActiveTimeUp);

            var BladeGirlGroundSlash4Hit3 = new BulletConfig(BladeGirlGroundSlash4Hit2)
                .SetStartupFrames(11) // hits[1] vanishes on contact at ~rdf 24, first active frame == 24 + 11 + 1 == 36 rdf == 600 ms (f87)
                .SetActiveFrames(2)
                .SetCooldownFrames(1)
                .SetDamage(6)
                .SetHitStunFrames(18) // same light tick as hits[1]; kept explicit so the two spin passes can be tuned independently
                .SetMeleeHitSelfStunFrames(0)
                // "f87": bright crescent marks 21..92 x 57..76, pivot == (55, 87) -- the whirl's second pass, which now reaches
                // behind her as well because her body has turned around by then.
                .SetHitboxOffsets(1.5f, 21f)
                .SetHitboxHalfSizes(35.5f, 9.5f)
                .SetPushbacks(0.3f * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS, -0.3f * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS)
                .SetRemainsUponHit(false)
                .SetMhType(MultiHitType.FromPrevHitActualOrActiveTimeUp);

            var BladeGirlGroundSlash4Hit4 = new BulletConfig(BladeGirlGroundSlash4Hit3)
                .SetStartupFrames(5)    // hits[2] vanishes on contact at ~rdf 36, first active frame == 36 + 5 + 1 == 42 rdf == 700 ms (f88)
                .SetActiveFrames(8)
                .SetCooldownFrames(23)  // 36 + 5 + 8 + 23 == 72 == "RecoveryFrames"
                .SetDamage(14)
                .SetHitStunFrames(40)
                .SetMeleeHitSelfStunFrames(PbPrimitivesOverride.DEFAULT_MELEE_HIT_SELF_STUN_FRAMES)
                // "f88": bright slash arc 7..35 x 58..78, pivot == (23, 87). The arc itself sits slightly BEHIND her (the spin carried
                // the blade past her back), so the box is widened forward to 50 in canvas X: it then still reaches an opponent that
                // the earlier hits just pushed away, while covering the whole visible arc. Tighten it to (-1.5f, 18f) / (15f, 12f)
                // if the finisher should follow the art pixel-exactly instead of the gameplay.
                .SetHitboxOffsets(4.5f, 18f)    // canvas x 5..50
                .SetHitboxHalfSizes(22.5f, 12f) // canvas y 57.5..81.5
                .SetPushbacks(1.5f * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS, -0.5f * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS)
                .SetRemainsUponHit(false)
                .SetMhType(MultiHitType.None); // last hit of the skill, no 5th bullet
            BladeGirlGroundSlash4Hit4.HitSfxName = "SlashHit2"; // heavier impact than the "SlashHit1" of the spin ticks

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
            // [NOTE] Included literally ("all slash bullets"); remove this block if the super should stay committed
            // (it costs "SuperAtkGaugeDelta == 1", so dash-cancelling it spends the gauge).
            BladeGirlGroundSlash4Hit1.CancellableStFrame = BladeGirlGroundSlash4Hit1.StartupFrames; // 12
            BladeGirlGroundSlash4Hit1.CancellableEdFrame = BladeGirlGroundSlash4Hit1.StartupFrames + BladeGirlGroundSlash4Hit1.ActiveFrames + BladeGirlGroundSlash4Hit1.CooldownFrames + 1; // 12 + 2 + 1 + 1
            BladeGirlGroundSlash4Hit2.CancellableStFrame = BladeGirlGroundSlash4Hit1.StartupFrames;
            BladeGirlGroundSlash4Hit2.CancellableEdFrame = BladeGirlGroundSlash4Hit2.StartupFrames + BladeGirlGroundSlash4Hit2.ActiveFrames + BladeGirlGroundSlash4Hit2.CooldownFrames + 1; // 10 + 2 + 1 + 1
            BladeGirlGroundSlash4Hit3.CancellableStFrame = BladeGirlGroundSlash4Hit1.StartupFrames;
            BladeGirlGroundSlash4Hit3.CancellableEdFrame = BladeGirlGroundSlash4Hit3.StartupFrames + BladeGirlGroundSlash4Hit3.ActiveFrames + BladeGirlGroundSlash4Hit3.CooldownFrames + 1; // 11 + 2 + 1 + 1
            BladeGirlGroundSlash4Hit4.CancellableStFrame = BladeGirlGroundSlash4Hit1.StartupFrames;
            BladeGirlGroundSlash4Hit4.CancellableEdFrame = BladeGirlGroundSlash4Hit4.StartupFrames + BladeGirlGroundSlash4Hit4.ActiveFrames + BladeGirlGroundSlash4Hit4.CooldownFrames + 1; // 5 + 8 + 23 + 1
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

            var WolverineGroundSlash1 = underlying[PbPrimitivesOverride.Wolverine1GroundSlash1Id];
            var WolverineGroundSlash1Hit1 = WolverineGroundSlash1.Hits[0];
            WolverineGroundSlash1Hit1.StartupInvincibleFrames = 0;
            WolverineGroundSlash1Hit1.HitboxOffsetX = 20f;
            WolverineGroundSlash1Hit1.HitboxOffsetY = 34f;
            WolverineGroundSlash1Hit1.HitboxHalfSizeX = 20f;
            WolverineGroundSlash1Hit1.HitboxHalfSizeY = 8f;
            WolverineGroundSlash1Hit1.StartupFrames = 50;
            WolverineGroundSlash1Hit1.HitSfxName = "SlashHit1";
            WolverineGroundSlash1Hit1.CharacterEmitSfxName = "SlowClawWhoosh1";

            /*
            [Wolverine1] "Wolverine1Summon1Id" plays the "Atk4" tag of "Wolverine1.aseprite", which is the appended best-fit sequence:
            a six-pose recoil ping-pong (BackDashing 110,111,112,113,112,111), then the roar/command poses cloned from "Atk2" 49-51
            as the clip tail, so the wall impact freezes on the command pose for "CooldownFrames" -- exactly when the 3 BlackSabers drop in.
            [REMINDER] "JoltCharacterAnimController" resolves a state's AnimationClip with "Enum.TryParse(clip.name)", so the bound
            state must be "Atk4" -- a state "Wolverine1" otherwise never uses. Left at its "Atk1" default the super would play the
            claw slash instead of the summon windup/retreat.
            */
            var WolverineSummon1 = underlying[PbPrimitivesOverride.Wolverine1Summon1Id];
            WolverineSummon1.BoundChState = CharacterState.Atk4;
            /*
            [REMINDER] With the infinite active phase the post-wall part of the state lasts exactly "CooldownFrames" (the wall impact
            sets "frames_to_recover = cooldown_frames"), and the carrier -- hence the 3 BlackSabers -- spawns when the state ends.
            The "commit" part of the "Atk4" clip is the last 3 poses (Atk2 f49-f51 = 249 ms ≈ 15 RDFs) and starts right after the
            30-RDF intro loop, so the cooldown must be 15 for that part to play out fully instead of being cut mid-roar. The whole
            clip is now 9 poses x 83 ms = 747 ms (~44.8 RDFs).
            */
            WolverineSummon1.Hits[0].CooldownFrames = 15;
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

            var RedRidinghoodGroundPistol1 = underlying[PbPrimitivesOverride.RedRidinghoodGroundPistol1Id];
            var RedRidinghoodGroundPistol1Hit1 = RedRidinghoodGroundPistol1.Hits[0];
            RedRidinghoodGroundPistol1Hit1.StartupFrames = 12; // "Atk1" fires at the 6th frame (idx 5) out of 12.
            RedRidinghoodGroundPistol1.RecoveryFrames = RedRidinghoodGroundPistol1Hit1.StartupFrames + RedRidinghoodGroundPistol1Hit1.CooldownFrames;
            RedRidinghoodGroundPistol1.RecoveryFramesOnHit = RedRidinghoodGroundPistol1.RecoveryFrames;
            RedRidinghoodGroundPistol1.RecoveryFramesOnBlock = RedRidinghoodGroundPistol1.RecoveryFrames;

            var RedRidinghoodGroundPistol2 = underlying[PbPrimitivesOverride.RedRidinghoodGroundPistol2Id];
            var RedRidinghoodGroundPistol2Hit1 = RedRidinghoodGroundPistol2.Hits[0];
            RedRidinghoodGroundPistol2Hit1.StartupFrames = 15; // "Atk2" fires at the 7th frame (idx 6) out of 16.
            RedRidinghoodGroundPistol2.RecoveryFrames = RedRidinghoodGroundPistol2Hit1.StartupFrames + RedRidinghoodGroundPistol2Hit1.CooldownFrames;
            RedRidinghoodGroundPistol2.RecoveryFramesOnHit = RedRidinghoodGroundPistol2.RecoveryFrames;
            RedRidinghoodGroundPistol2.RecoveryFramesOnBlock = RedRidinghoodGroundPistol2.RecoveryFrames;

            var RedRidinghoodGroundPistol3 = underlying[PbPrimitivesOverride.RedRidinghoodGroundPistol3Id];
            var RedRidinghoodGroundPistol3Hit1 = RedRidinghoodGroundPistol3.Hits[0];
            RedRidinghoodGroundPistol3Hit1.StartupFrames = 20; // "Atk3" fires at the 17th frame (idx 16) out of 25.
            RedRidinghoodGroundPistol3Hit1.CooldownFrames = 40;
            RedRidinghoodGroundPistol3.RecoveryFrames = RedRidinghoodGroundPistol3Hit1.StartupFrames + RedRidinghoodGroundPistol3Hit1.CooldownFrames;
            RedRidinghoodGroundPistol3.RecoveryFramesOnHit = RedRidinghoodGroundPistol3.RecoveryFrames;
            RedRidinghoodGroundPistol3.RecoveryFramesOnBlock = RedRidinghoodGroundPistol3.RecoveryFrames;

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
            HunterPistolHit1.FireballEmitSfxName = "gen_00_compensated";
            HunterPistolAirHit1.FireballEmitSfxName = HunterPistolHit1.FireballEmitSfxName;
            HunterPistolWallHit1.FireballEmitSfxName = HunterPistolHit1.FireballEmitSfxName;
            HunterPistolWalkingHit1.FireballEmitSfxName = HunterPistolHit1.FireballEmitSfxName;
            HunterPistolCrouchHit1.FireballEmitSfxName = HunterPistolHit1.FireballEmitSfxName;

            // [NOTE] "HunterChargedPistol*" is deliberately untouched here: the charged skill and its bullet keep

            RedRidinghoodGroundPistol1Hit1.Speed = 9.0f * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS;
            RedRidinghoodGroundPistol1Hit1.AirLinearDamping = 0.5f;

            RedRidinghoodGroundPistol2Hit1.Speed = 9.0f * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS;
            RedRidinghoodGroundPistol2Hit1.AirLinearDamping = 0.5f;

            RedRidinghoodGroundPistol3Hit1.Speed = 9.0f * PbPrimitivesOverride.BATTLE_DYNAMICS_FPS;
            RedRidinghoodGroundPistol3Hit1.AirLinearDamping = 0.5f;

            // [NOTE] "RedRidinghoodPistolAirId" has no entry in the skill table (engine-side skill), so there is
            // nothing to assign here; it keeps its original values.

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

                    /*
                    [REMINDER] A summoned NPC is spawned at the carrier bullet's own "HitboxOffsetX/Y" (see "BaseBattle::summonNpc"), which is already rectified above -- "BulletConfig" no longer carries a separate summon offset list.
                    */
                }
            }
        }
    }
}
