using System;
using jtshared;

namespace JoltCSharp {
    public class PbPrimitives {

        public PbPrimitives() {

        }
        
        public static float StdYAxisAngularSpeedPerRdf = (float)Math.PI/4; // rads/rdf
        public static float OnWallYAxisAngularSpeedPerRdf = (float)Math.PI/24; // rads/rdf, this is a bit slower than "StdYAxisAngularSpeedPerRdf" to allow players to tap a "direction" at least 1 InputFrameDownsync before tapping "jump" -- instead of requiring to tap them altogether at the exact same InputFrameDownsync, kindly note that when on wall a character only needs to turn 90 degrees before detaching 
        public static uint BladeGirlGroundSlash1Id = 1, BladeGirlGroundSlash2Id = 2, BladeGirlGroundSlash3Id = 3, BladeGirlGroundSuperSlashId = 4, BladeGirlSlidingId = 5, BladeGirlDiverImpactId = 6, BladeGirlSlidingSlashId = 7, BladeGirlCrouchSlashId = 8, BladeGirlAirSlash1Id = 9, BladeGirlAirSlash2Id = 10, BladeGirlDragonPunchId = 11, BladeGirlGroundBackDashingId = 12, BladeGirlAirDashingId = 13;

        public static uint HunterPistolWallId = 128, HunterPistolId = 129, HunterPistolAirId = 130, HunterPistolWalkingId = 131, HunterDragonPunchId = 132, HunterAirSlashId = 133, HunterSlidingId = 134, HunterGroundBackDashingId = 135, HunterPistolCrouchId = 136, HunterChargedPistolId = 137, HunterChargedPistolAirId = 138, HunterChargedPistolCrouchId = 139, HunterChargedPistolWallId = 140, HunterChargedPistolWalkingId = 141;
        public static float HunterPistolOffsetY = 28f, HunterPistolOffsetYOnWall = 28f, HunterPistolOffsetYAir = 30f, HunterPistolOffsetYCrouch = 20f;

        public static uint RedRidinghoodGroundPistol1Id = 142, RedRidinghoodGroundPistol2Id = 143, RedRidinghoodGroundPistol3Id = 144, RedRidinghoodPistolAirId = 145;
        public static float RedRidinghoodPistolOffsetY = 28f, RedRidinghoodPistolOffsetYOnWall = 28f, RedRidinghoodPistolOffsetYAir = 30f, RedRidinghoodPistolOffsetYCrouch = 20f;

        public static uint BlackSaber1GroundSlash1Id = 1024, BlackSaber1AirSlash1Id = 1025;

        public static uint BlackShooter1RapidFireId = 1026;
        public static float BlackShooter1RapidFireOffsetY = 20f;

        public static uint BlackThrower1TimedBombId = 1027;
        public static float BlackThrower1TimedBombOffsetY = 20f;

        public static uint ShieldGuard1GroundSlashId = 1028, ShieldGuard1AirSlashId = 1029;

        public static uint Bat1BiteId = 1030;
        public static uint FireBat1BiteId = 1044;

        public static uint BlackSaber2GroundSlash1Id = 1031, BlackSaber2AirSlash1Id = 1032;

        public static uint BlackShooter2CannonId = 1033, BlackShooter2PistolId = 9001;
        public static float BlackShooter2CannonOffsetY = 20f;

        public static uint Wolverine1GroundSlash1Id = 1034, Wolverine1GroundSlash2Id = 1035, Wolverine1GroundSlash3Id = 1036, Wolverine1AirSlash1Id = 1037, Wolverine1BackDashingId = 1038, Wolverine1GroundSlash1NoComboId = 1039;

        public static uint Wolverine1Summon1Id = 1040;

        /*
        [DEMO] The "hopper_missile" authoring sample of "PbSkills.HopperMissileDemo", see the comment there. Deliberately NOT referenced by any "CharacterConfig.init_skill_transit" nor "BulletConfig.cancel_transit", i.e. no character can fire it until someone wires it up -- "FrontendTest/TestCase48/49/50" drive it directly through a pre-populated "RenderFrame".
        */
        public static uint HopperMissileDemoId = 1041;

        public static uint AdhocBombId = 1042;
        // The freezing variant is a separate ad-hoc skill so the regular Bomb keeps its BlowUp blast.
        // "PbSkillsOverride" ids run through 1060, hence 1061.
        public static uint AdhocFreezerBombId = 1061;

        /*
        [Commented out 2027-01-02 per request — new skills from the character/bullet backlog session.]
        // [CB-06] Auto two-stage melee lash: hit 0 Melee x FromPrevHitActualOrActiveTimeUp (first
        // slash hit-confirms immediately; a whiff spawns the follow-up at the end of Active), hit 1
        // Melee x None. Deliberately not wired to any "CharacterConfig.init_skill_transit" yet.
        public static uint AutoTwoStageMeleeLashId = 1062;

        // [CB-07] Contact-fused bouncing bomb: hit 0 MechanicalBouncerSpherical x FromPrevHitAnyway
        // (bounces off terrain, detonates on character/harder-bullet contact), hit 1 MagicalFireball
        // explosion child. GoblinBomb art after CB-02. Not wired to any character yet.
        public static uint ContactFusedBombId = 1063;

        // [CB-08] Ballistic arrow: single MechanicalCartridge that arcs under gravity and rotates to
        // follow velocity. BoltHead art after CB-02. Not wired to any character yet.
        public static uint BallisticArrowId = 1064;

        // [CB-09] Impact-fan arrow: hit 0 MechanicalCartridge x FromPrevHitAnyway; hits 1-3 a
        // SimultaneousMultiHitCnt 2/1/0 fan of MechanicalCartridges at -15/0/+15 degrees. Not wired yet.
        public static uint ImpactFanArrowId = 1065;

        // [CB-10] Contact-burst fireball (a) and bomb arrow (b), sharing one zero-speed burst child.
        public static uint ContactBurstFireballId = 1066, BombArrowId = 1067;

        // [CB-14] Ice freeze carrier: IcePick projectile with ShortFreezer buff + ice elemental attrs.
        public static uint IcePickFreezeId = 1068;

        // [CB-19] Thunder paralyze carrier: BoltHead projectile with LongParalyzer buff + thunder attrs.
        public static uint BoltHeadParalyzeId = 1069;

        // [CB-19] Fire carrier (third spell): MagicalFireball with FireBullet art + fire attrs, no debuff.
        public static uint FireBallId = 1070;
        */

        // DemonFireSlime's remaining ground-attack skills (the old Smash1/Atk2 entry was removed).
        public static uint DemonFireSlimeCleave1Id = 1045, DemonFireSlimeFireBreath1Id = 1047, DemonFireSlimeCastSpell1Id = 1048;

        // Policeman1's single pistol shot, cloned from RedRidinghoodGroundPistol1 without its combo transit.
        public static uint Policeman1Pistol1Id = 1054;

        // Acrobat1's PatternB (Atk1) three-hit thunder super, ported from BrightWitch's pickable super "ThunderBolt".
        public static uint ThunderBoltId = 1057;

        /*
        [WARNING] A "summonee_species_id" NPC is spawned at its carrier bullet's "HitboxOffsetX", thus these are ABSOLUTE world units (not capsule-radius multiples) and their x-components are mirrored by the summoner's facing direction.

        Derived from "Wolverine1.CapsuleRadius = 12" and "BlackSaber1.CapsuleRadius = 6":
        - nearest >= 12 + 6 + 6 = 24
        - stagger >= 2*6 + 6 = 18
        */
        public static float Wolverine1SummonOffsetX1 = 24f, Wolverine1SummonOffsetX2 = 42f, Wolverine1SummonOffsetX3 = 60f;
        public static float Wolverine1SummonOffsetY = 0f;

        public static uint TerrainSpikeId = 8192;
        public const uint DefaultAirJumpSkillId = 8193;

        public const uint SPECIES_NONE_CH = 0;
        public const uint SPECIES_BLADEGIRL = 1;
        public const uint SPECIES_BOUNTYHUNTER = 7;

        public const uint SPECIES_BLACKSABER1 = 12;
        public const uint SPECIES_BLACKSHOOTER1 = 13;
        public const uint SPECIES_BLACKTHROWER1 = 14;
        public const uint SPECIES_DEFENSE_TOWER_1 = 15;

        public const uint SPECIES_BLACKSABER2 = 16;
        public const uint SPECIES_BLACKSHOOTER2 = 17;

        public const uint SPECIES_HEADQUARTER1 = 18;
        public const uint SPECIES_SHIELDGUARD1 = 19;
        public const uint SPECIES_SHIELDGUARD2 = 20;
        public const uint SPECIES_RIDERGUARD1 = 21;

        public const uint SPECIES_BAT1 = 22;
        // FireBat1: Bat1's sibling. Same skills and behaviour, but never goes anti-gravity, is 1.5x Bat1's body in
        // every length, and is unpushable (PseudoKinematicFactor 1.0).
        public const uint SPECIES_FIRE_BAT1 = 31;
        public const uint SPECIES_WOLF1 = 23;
        public const uint SPECIES_WOLVERINE1 = 24;

        public const uint SPECIES_PARIS_POLICE_CHIEF = 25;
        public const uint SPECIES_POLICEMAN1 = 26;
        public const uint SPECIES_POLICEMAN2 = 27;
        public const uint SPECIES_POLICEWOMAN1 = 28;
        public const uint SPECIES_RED_RIDINGHOOD = 29;
        public const uint SPECIES_GOLEM = 30;
        public const uint SPECIES_DEMONFIRESLIME = 32;
        // Acrobat1: the 3D rigged jester imported from the Acrobat A FBX; same config and state set as BlackShooter1.
        public const uint SPECIES_ACROBAT1 = 33;
        public const uint SPECIES_IRONCLAD_CRAB = 34;
        // [Commented out 2027-01-02 per request — new character from the character/bullet backlog session.]
        // SalamandarWitch: the CB-05 pilot / CB-19 elemental witch. Tagged sheet "SalamandarWitch.aseprite".
        // public const uint SPECIES_SALAMANDARWITCH = 35;

        public const uint SPECIES_BLACKSABER1_TEST_NO_VISION = 2049;
        public const uint SPECIES_BLACKSABER1_TEST_WITH_VISION = 2050;
        public const uint SPECIES_WOLVERINE1_TEST_WITH_VISION = 2051;
        public const uint SPECIES_BLACKTHROWER1_TEST_WITH_VISION = 2052;
        public const uint SPECIES_BAT1_TEST_WITH_VISION = 2053;
        public const uint SPECIES_FIRE_BAT1_TEST_WITH_VISION = 2054;

        public const uint TRT_NONE = 0;
        public const uint TRT_BY_INIT_DELAY = 1;
        public const uint TRT_BY_MOVEMENT = 2;
        public const uint TRT_BY_ATTACK = 3;
        public const uint TRT_BY_PATTERN_F = 4;
        public const uint TRT_INDI_WAVE_NPC_SPAWNER = 5;
        public const uint TRT_INDI_WAVE_PICKABLE_SPAWNER = 6;
        public const uint TRT_SAVE_POINT_ONLY = 8;
        public const uint TRT_VICTORY = 11;
        public const uint TRT_FLIP_FLOP = 12;
        // Reflecting Pool trading chest (Pattern-F interaction; matches "TRT_REFLECTING_POOL" in "PbConsts.h").
        public const uint TRT_REFLECTING_POOL = 10;

        public const uint TPT_NONE = 0;
        public const uint TPT_CONVEYOR_BELT = 3;
        public const uint TPT_BRICK = 5;
        public const uint TPT_BOSS_DOOR = 6;
        public const uint TPT_SPRING = 8;
        public const uint TPT_RIGID = 10;
        public const uint TPT_POWDER_BUCKET = 11;

        public const int   DEFAULT_MELEE_HIT_SELF_STUN_FRAMES = (BATTLE_DYNAMICS_FPS / 15);
        public const float DEFAULT_MIN_FALLING_VEL_Y = -4.5f;

        public const uint VISION_SEARCH_INTERVAL_IMMEDIATE_U = (1u << 0);
        public const uint VISION_SEARCH_INTERVAL_FAST_U = (1u << 2);
        public const uint VISION_SEARCH_INTERVAL_MID_U = (1u << 3);
        public const uint VISION_SEARCH_INTERVAL_SLOW_U = (1u << 4);
        public const int VISION_SEARCH_INTERVAL_IMMEDIATE = (int)VISION_SEARCH_INTERVAL_IMMEDIATE_U;
        public const int VISION_SEARCH_INTERVAL_FAST = (int)VISION_SEARCH_INTERVAL_FAST_U;
        public const int VISION_SEARCH_INTERVAL_MID = (int)VISION_SEARCH_INTERVAL_MID_U;
        public const int VISION_SEARCH_INTERVAL_SLOW = (int)VISION_SEARCH_INTERVAL_SLOW_U;

        public const int BATTLE_DYNAMICS_FPS = 60;
        public const int MAGIC_QUOTA_INFINITE = 65535;
        public const int MAGIC_RDF_CNT_INFINITE = 65535;

        public const int INPUT_SCALE_FRAMES = 2;
        public const int INPUT_SCALE = (1 << INPUT_SCALE_FRAMES);
        public const int FRONTEND_WS_RECV_BYTE_LENGTH = 8196;
        public const int JUMP_HOLDING_RDF_CNT_THRESHOLD_1 = (BATTLE_DYNAMICS_FPS >> 3) + (BATTLE_DYNAMICS_FPS >> 4);
        public const int JUMP_HOLDING_IFD_CNT_THRESHOLD_1 = (int)(1.0 * JUMP_HOLDING_RDF_CNT_THRESHOLD_1 + INPUT_SCALE - 1) / INPUT_SCALE; // Ceiled  

        public const int JUMP_HOLDING_RDF_CNT_THRESHOLD_2 = (BATTLE_DYNAMICS_FPS >> 1) + (BATTLE_DYNAMICS_FPS >> 4);
        public const int JUMP_HOLDING_IFD_CNT_THRESHOLD_2 = (int)(1.0 * JUMP_HOLDING_RDF_CNT_THRESHOLD_2 + INPUT_SCALE - 1) / INPUT_SCALE;

        public const int DEFAULT_BACKEND_INPUT_BUFFER_SIZE = ((30 * BATTLE_DYNAMICS_FPS) >> INPUT_SCALE_FRAMES) + 1;

        public const int DEBUFF_ARR_IDX_ELEMENTAL = 0;

        public const float GRAVITY_Y_MAGNITUDE = 0.30f * BATTLE_DYNAMICS_FPS * BATTLE_DYNAMICS_FPS;

        public const int ROOM_ID_NONE = 0;        

        public const long ROOM_STATE_IMPOSSIBLE = 0;
        public const long ROOM_STATE_IDLE = 1;
        public const long ROOM_STATE_WAITING = 2;
        public const long ROOM_STATE_PREPARE = 3;
        public const long ROOM_STATE_IN_BATTLE = 4;
        public const long ROOM_STATE_IN_SETTLEMENT = 5;
        public const long ROOM_STATE_STOPPED = 6;
        public const long ROOM_STATE_FRONTEND_AWAITING_AUTO_REJOIN = 7;
        public const long ROOM_STATE_FRONTEND_AWAITING_MANUAL_REJOIN = 8;
        public const long ROOM_STATE_FRONTEND_REJOINING = 9;

        // Deliberately NOT using enum for "player battle states" to make use of "C# CompareAndExchange" 
        public const long PLAYER_BATTLE_STATE_IMPOSSIBLE = -2;
        public const long PLAYER_BATTLE_STATE_ADDED_PENDING_BATTLE_COLLIDER_ACK = 0;
        public const long PLAYER_BATTLE_STATE_READDED_PENDING_FORCE_RESYNC = 1;
        public const long PLAYER_BATTLE_STATE_ACTIVE = 2;
        public const long PLAYER_BATTLE_STATE_DISCONNECTED = 3;
        public const long PLAYER_BATTLE_STATE_LOST = 4;
        public const long PLAYER_BATTLE_STATE_EXPELLED_DURING_GAME = 5;
        public const long PLAYER_BATTLE_STATE_EXPELLED_IN_DISMISSAL = 6;

        protected PrimitiveConsts? underlying;
        protected virtual bool lazyInit() {
            if (null != underlying) return true;
            underlying = new PrimitiveConsts {
              BattleDynamicsFps = BATTLE_DYNAMICS_FPS,

              RoomIdNone = 0,

              RoomStateImpossible = 0,
              RoomStateIdle = 1,
              RoomStateWaiting = 2,
              RoomStatePrepare = 3,
              RoomStateInBattle = 4,
              RoomStateInSettlement = 5,
              RoomStateStopped = 6,
              RoomStateFrontendAwaitingAutoRejoin = 7,
              RoomStateFrontendAwaitingManualRejoin = 8,
              RoomStateFrontendRejoining = 9,

              PlayerBattleStateImpossible = -2,
              PlayerBattleStateAddedPendingBattleColliderAck = 0,
              PlayerBattleStateReaddedPendingForceResync = 1,
              PlayerBattleStateActive = 2,
              PlayerBattleStateDisconnected = 3,
              PlayerBattleStateLost = 4,
              PlayerBattleStateExpelledDuringGame = 5,
              PlayerBattleStateExpelledInDismissal = 6,

              UpsyncMsgActPlayerColliderAck = 1,
              UpsyncMsgActPlayerCmd = 2,
              UpsyncMsgActHolepunchBackendUdpTunnel = 3,
              UpsyncMsgActHolepunchPeerUdpAddr = 4,

              TerminatingRenderFrameId = 0,
              TerminatingInputFrameId = 0,
              TerminatingLowerPartRdfCnt = -1,

              DownsyncMsgActBattleColliderInfo = 1,
              DownsyncMsgActInputBatch = 2,
              DownsyncMsgActBattleStopped = 3,
              DownsyncMsgActForcedResync = 4,
              DownsyncMsgActPeerInputBatch = 5,
              DownsyncMsgActPeerUdpAddr = 6,
              DownsyncMsgActBattleReadyToStart = -1,
              DownsyncMsgActBattleStart = 0,
              DownsyncMsgActPlayerDisconnected = -96,
              DownsyncMsgActPlayerReaddedAndAcked = -97,
              DownsyncMsgActPlayerAddedAndAcked = -98,
              DownsyncMsgWsClosed = -99,
              DownsyncMsgWsOpen = -100,

              MagicJoinIndexInvalid = 0xFFFFFFFF,
              MagicJoinIndexSrvUdpTunnel = 0,
              MagicQuotaInfinite = MAGIC_QUOTA_INFINITE,
              MagicRdfCntInfinite = MAGIC_RDF_CNT_INFINITE,

              MagicLastSentInputFrameIdNormalAdded = -1,
              MagicLastSentInputFrameIdReadded = -2,

              MaxBtnHoldingRdfCnt = MAGIC_RDF_CNT_INFINITE,
              MaxFlyingRdfCnt = MAGIC_RDF_CNT_INFINITE,

              /*
              The claim bits that grant air mobility: the two highest bits of "skill_tree_state", so the persistent
              skill-ladder bits can grow from bit 0 without colliding with them.
              */
              AirJumpQuotaClaimMask = 1UL << 62,
              AirDashQuotaClaimMask = 1UL << 63,
              DefaultSlipJumpGracePeriodRdfCnt = 15,
              DefaultMinSpeedForRestitution = 1.0f * BATTLE_DYNAMICS_FPS, // i.e. "1 pixel per RenderFrame" 
              MaxReversePushbackFramesToRecover = 30,
              SpeedNotHitNotSpecified = 0,
              DefaultPreallocNpcCapacity = 24, // 1 serialized "CharacterDownsync" is around 112 bytes per experiment, (7465 - 7017)/(28-24) 
              DefaultPreallocBulletCapacity = 128, // 1 serialized "Bullet" is around 18.5 bytes per experiment, (7465 - 7317)/(56 - 48)
              DefaultPreallocTrapCapacity = 12,
              DefaultPreallocTriggerCapacity = 15,
              DefaultPreallocPickableCapacity = 32,
              DefaultPreallocPreparedTriggerUdCapacity = 64,
              DefaultPerCharacterBuffCapacity = 1,
              DefaultPerCharacterDebuffCapacity = 1,
              DefaultPerCharacterInventoryCapacity = 1,
              DefaultPerCharacterImmuneBulletRecordCapacity = 5,

              GravityY = -GRAVITY_Y_MAGNITUDE,
              GravityYJumpHolding = -0.6f * GRAVITY_Y_MAGNITUDE,

              DefaultPatrolCueWaivingFrames = 150, // in the count of render frames, should be big enough for any NPC to move across the largest patrol cue
              NoPatrolCueId = 0,

              StickToGroundCorrectionLength = 1.0f,

              DefaultPickableHurtboxHalfSizeX = 10f,
              DefaultPickableHurtboxHalfSizeY = 12f,
              DefaultPickableDisappearingAnimFrames = 10,
              DefaultPickableConsumedAnimFrames = 10,
              DefaultPickableRisingVelY = 8f,
              DefaultPickableStartupFrames = 45,
              DefaultPickableLifetimeRdfCnt = 60 * BATTLE_DYNAMICS_FPS,

              DefaultPhySysSubstepCnt = 1,
              DefaultPhySysNumVelSteps = 10u, // If not set, the JoltPhysics default is 10
              DefaultPhySysNumPosSteps = 2u, // If not set, the JoltPhysics default is 2

              DefaultBlockStunFrames = 10,
              DefaultBlownupFramesForFlying = 30,

              DefaultGaugeIncByHit = 5,
              DefaultAwakingFrames = 8,
              InputDelayFrames = 2, // in the count of render frames
              InputScaleFrames = INPUT_SCALE_FRAMES, // inputDelayedAndScaledFrameId = ((originalFrameId - InputDelayFrames) >> InputScaleFrames)
              MaxChasingRenderFramesPerUpdate = (3 << INPUT_SCALE_FRAMES),
              MagicFramesToBeOnWall = (BATTLE_DYNAMICS_FPS >> 2),
              MagicFramesToBeOnWallAirJump = (BATTLE_DYNAMICS_FPS >> 1),

              DyingFramesToRecover = 100, // MUST BE SAME FOR EVERY CHARACTER FOR FAIRNESS!

              ParriedFramesToRecover = 25,
              ParriedFramesToStartCancellable = 6,

              NoSkill = 0,
              NoSkillHit = 0,

              NoLockVel = -65535f,
              CrouchForcingCeilingDotThreshold = MathF.Cos((float)Math.PI / 8),
              UpsyncStIfdIdTolerance = 8,

              InvalidDefaultPlayerId = "INVALID_PLAYER_ID",
              TerminatingCharacterId = 0,
              TerminatingTrapId = 0,
              TerminatingTriggerId = 0,
              TerminatingTriggerGroupId = 0,
              TerminatingPickableId = 0,
              TerminatingBulletId = 0,
              TerminatingBulletTeamId = 0, // Default for proto int32 to save space
              TerminatingBuffSpeciesId = 0, // Default for proto int32 to save space in "CharacterDownsync.killedToDropBuffSpeciesId"
              TerminatingDebuffSpeciesId = 0,
              TerminatingConsumableSpeciesId = 0, // Default for proto int32 to save space in "CharacterDownsync.killedToDropConsumableSpeciesId"

              FrontendWsRecvBytelength = FRONTEND_WS_RECV_BYTE_LENGTH, // Expirically enough and not too big to have a graphic smoothness impact when receiving

              JammedBtnHoldingRdfCnt = -1,

              InAirDashGracePeriodRdfCnt = 3,
              InAirJumpGracePeriodRdfCnt = 6,

              SpAtkLookupFrames = 5,

              PatternIdUnableToOp = -2,
              PatternIdNoOp = -1,
              PatternB = 1,
              PatternUpB = 2,
              PatternDownB = 3,
              PatternHoldB = 4,
              PatternDownA = 5,
              PatternA = 19,
              PatternReleasedB = 6,

              PatternE = 7,
              PatternFrontE = 8,
              PatternBackE = 9,
              PatternUpE = 10,
              PatternDownE = 11,
              PatternHoldE = 12,

              PatternEHoldB = 13,
              PatternFrontEHoldB = 14,
              PatternBackEHoldB = 15,
              PatternUpEHoldB = 16,
              PatternDownEHoldB = 17,
              PatternHoldEHoldB = 18,

              PatternInventorySlotC = 1024,
              PatternInventorySlotD = 1025,
              PatternInventorySlotBc = 1026,

              PatternHoldInventorySlotC = 1027,
              PatternHoldInventorySlotD = 1028,

              PatternF = 1029,
              PatternL = 1030,
              PatternR = 1031,

              DefaultAirLinearDamping = 0.2f,
              BaumgarteFactor = 0.5f, // If not set, the JoltPhysics default is 0.2, and value range is [0, 1]
              PenetrationSlop = 0.02f, // If not set, the JoltPhysics default is 0.02 (unit: meter)
              MaxPenetrationDistance = 0.2f, // If not set, the JoltPhysics default is 0.2 (unit: meter)

              StairsPTerrainPriority = 0.35f,
              StairsNTerrainPriority = -0.15f,
              SlipjumpableTerrainPriority = -0.15f,
              RegularSlopeTerrainPriority = 0.30f,
              LandingCandidateTerrainPriority = 0.40f, // [REMINDER] Slightly higher than "StairsPTerrainPriority" by design.

              DefaultSlipjumpXShrinkFactor = 0.30f,
              DefaultCrouchingYShrinkFactor = 0.95f,
              DefaultHalfThickness = 0.01f,
              DefaultBarrierHalfThickness = 65536.0f * 0.5f,
              DefaultBlHalfLength = 0.01f,
              DefaultTpHalfLength = 0.01f,
              LengthEps = 0.001f,
              LengthEpsSquared = 0.000001f,
              LengthNearlySameEps = 0.001f,
              LengthNearlySameEpsSquared = 0.000001f,
              DefaultAimingRayLength = 2048f,
              CollisionTolerance = 0.05f,
              SpeculativeContactDistance = 0.02f, // If not set, the JoltPhysics default is 0.02

              DefaultRevengeRdfCountdown = 5*BATTLE_DYNAMICS_FPS,

              EleWeaknessDefaultYield = 1.5f,
              EleResistanceDefaultYield = 0.5f,

              DebuffArrayIdxElemental = 0,

              EstimatedSecondsPerRdf = (1.0f / BATTLE_DYNAMICS_FPS),
              InputScale = INPUT_SCALE,
              DefaultBackendInputBufferSize = DEFAULT_BACKEND_INPUT_BUFFER_SIZE,

              DefaultFramesToShowDamaged = (int)(1.2 * BATTLE_DYNAMICS_FPS),
              DefaultFramesToContinueCombo = (int)(0.8f * BATTLE_DYNAMICS_FPS),
              DefaultTrRecoveryFrames = (int)(3.0 * BATTLE_DYNAMICS_FPS),
              DefaultFleeingGracePeriodRdfCnt = 2 * BATTLE_DYNAMICS_FPS,

              BackendWsRecvBytelength = (FRONTEND_WS_RECV_BYTE_LENGTH + (FRONTEND_WS_RECV_BYTE_LENGTH >> 1)), // Slightly larger than FrontendWsRecvBytelength because it has to receive some initial collider information

              BtnBHoldingRdfCntThreshold2 = BATTLE_DYNAMICS_FPS + (BATTLE_DYNAMICS_FPS >> 1),
              BtnBHoldingRdfCntThreshold1 = (BATTLE_DYNAMICS_FPS >> 2) + (BATTLE_DYNAMICS_FPS >> 3),

              JumpHoldingRdfCntThreshold1 = JUMP_HOLDING_RDF_CNT_THRESHOLD_1,
              JumpHoldingIfdCntThreshold1 = JUMP_HOLDING_IFD_CNT_THRESHOLD_1,

              JumpHoldingRdfCntThreshold2 = JUMP_HOLDING_RDF_CNT_THRESHOLD_2,
              JumpHoldingIfdCntThreshold2 = JUMP_HOLDING_IFD_CNT_THRESHOLD_2,

              BtnEHoldingRdfCntThreshold1 = JUMP_HOLDING_RDF_CNT_THRESHOLD_2,
              BtnEHoldingIfdCntThreshold1 = JUMP_HOLDING_IFD_CNT_THRESHOLD_2,

              StartingRenderFrameId = 1,
              StartingInputFrameId = 1,

              DefaultChFriction = 0.01f, 
              DefaultChRestitution = 0.0f,
              GroundDashingChFriction = 0.001f, 
              AntiPushChFriction = 0.1f, 
              WalkstoppingChFriction = 125.0f,
              FallstoppingChFriction = 90.0f, 

              DefaultBarrierFriction = 0.1f, 
              DefaultBarrierRestitution = 0.0f,

              DefaultBulletFriction = 0.2f, 
              DefaultBulletRestitution = 0.1f, 

              DefaultTrapFriction = 0.2f, 
              DefaultTrapRestitution = 0f, 

              TerrainSpikeSkillId = TerrainSpikeId,
              DefaultTrapBulletTeamId = 1024, 

              Elets = new AtkEleTypes {
                  None = 0,
                  Fire = 1,
                  Water = 2,
                  Thunder = 3,
                  Rock = 4,
                  Wind = 5,
                  Ice = 6,
              },

              Trts = new TriggerTypes {
                  None = TRT_NONE,
                  Victory = TRT_VICTORY,
                  ByInitDelay = TRT_BY_INIT_DELAY,
                  ByMovement = TRT_BY_MOVEMENT,
                  ByAttack = TRT_BY_ATTACK,
                  ByPatternF = TRT_BY_PATTERN_F,

                  IndiWaveNpcSpawner = TRT_INDI_WAVE_NPC_SPAWNER,
                  IndiWavePickableSpawner = TRT_INDI_WAVE_PICKABLE_SPAWNER,

                  SavePoint = TRT_SAVE_POINT_ONLY,

                  FlipFlop = TRT_FLIP_FLOP,
              },

              Tpts = new TrapTypes {
                  None = TPT_NONE,

                  ConveyorBelt = TPT_CONVEYOR_BELT,
                  Brick = TPT_BRICK,

                  BossDoor = TPT_BOSS_DOOR,  

                  Spring = TPT_SPRING,

                  RigidToy = TPT_RIGID,
                  PowderBucket = TPT_POWDER_BUCKET,
              },

              Pkts = new PickableTypes {
                  None = 0,
                  HpSmall = 1,
                  MpSmall = 2,
                  InvCRefillSmall = 3,
                  InvDRefillSmall = 4,
                  VehicleSedan1 = 5,
                  Coin = 6,
                  DragonCrystal = 7,
                  Bomb = 8,
                  FreezerBomb = 9,
              },

              ChSpecies = new ChSpeciesConsts {
                  None = SPECIES_NONE_CH,
                  Bladegirl = SPECIES_BLADEGIRL,
                  Bountyhunter = SPECIES_BOUNTYHUNTER,

                  Blacksaber1 = SPECIES_BLACKSABER1,
                  Blackshooter1 = SPECIES_BLACKSHOOTER1,
                  Blackthrower1 = SPECIES_BLACKTHROWER1,

                  Blacksaber2 = SPECIES_BLACKSABER2,
                  Blackshooter2 = SPECIES_BLACKSHOOTER2,

                  Headquarter1 = SPECIES_HEADQUARTER1,
                  Shieldguard1 = SPECIES_SHIELDGUARD1,
                  Shieldguard2 = SPECIES_SHIELDGUARD2,
                  Riderguard1 = SPECIES_RIDERGUARD1,

                  Bat1 = SPECIES_BAT1,
                  Firebat1 = SPECIES_FIRE_BAT1,
                  Demonfireslime = SPECIES_DEMONFIRESLIME,
                  Acrobat1 = SPECIES_ACROBAT1,
                  IroncladCrab = SPECIES_IRONCLAD_CRAB,
                  Wolf1 = SPECIES_WOLF1,
                  Wolverine1 = SPECIES_WOLVERINE1,

                  ParisPoliceChief = SPECIES_PARIS_POLICE_CHIEF,
                  Policeman1 = SPECIES_POLICEMAN1,
                  Policeman2 = SPECIES_POLICEMAN2,
                  Policewoman1 = SPECIES_POLICEWOMAN1,
                  RedRidinghood = SPECIES_RED_RIDINGHOOD,
                  Golem = SPECIES_GOLEM,
                  DefenseTower1 = SPECIES_DEFENSE_TOWER_1,

                  Blacksaber1TestNoVision = SPECIES_BLACKSABER1_TEST_NO_VISION,
                  Blacksaber1TestWithVision = SPECIES_BLACKSABER1_TEST_WITH_VISION,
                  Blackthrower1TestWithVision = SPECIES_BLACKTHROWER1_TEST_WITH_VISION,
                  Wolverine1TestWithVision = SPECIES_WOLVERINE1_TEST_WITH_VISION,
                  Bat1TestWithVision = SPECIES_BAT1_TEST_WITH_VISION,
                  Firebat1TestWithVision = SPECIES_FIRE_BAT1_TEST_WITH_VISION,
              },

              DebuffSpecies = new DebuffSpecies {
                  None = 0,
                  ShortFrozen = 1,
                  ShortParalyzed = 2,
                  LongFrozen = 3,
                  LongParalyzed = 4,
              },
            };
            return true;
        }
        
        public PrimitiveConsts getUnderlying() {
            if (!lazyInit() || null == underlying) {
                throw new ArgumentNullException("Failed to initialize the underlying of PbPrimitives");
            }
            return underlying;
        }
    }
}
