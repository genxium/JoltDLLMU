using Google.Protobuf.Collections;
using jtshared;
using System;
using static JoltCSharp.PbPrimitives;
using static jtshared.PbBuilders;

namespace JoltCSharp {
     
    public class PbSkills {
        private PrimitiveConsts primitiveConsts;
        public PbSkills(PrimitiveConsts primitiveConsts) {
            this.primitiveConsts = primitiveConsts;
        }

        public static System.Numerics.Quaternion cTurn45DegsWrtZAxis = System.Numerics.Quaternion.CreateFromAxisAngle(System.Numerics.Vector3.UnitZ, 0.7853981625f);
        public static System.Numerics.Quaternion cTurn60DegsWrtZAxis = System.Numerics.Quaternion.CreateFromAxisAngle(System.Numerics.Vector3.UnitZ, 1.0472f);
        /* [Commented out 2027-01-02 per request.]
        public static System.Numerics.Quaternion cTurn22_5DegsWrtZAxis = System.Numerics.Quaternion.CreateFromAxisAngle(System.Numerics.Vector3.UnitZ, 0.3927f);
        public static System.Numerics.Quaternion cTurn15DegsWrtZAxis = System.Numerics.Quaternion.CreateFromAxisAngle(System.Numerics.Vector3.UnitZ, 0.2618f);
        public static System.Numerics.Quaternion cTurnNeg15DegsWrtZAxis = System.Numerics.Quaternion.CreateFromAxisAngle(System.Numerics.Vector3.UnitZ, -0.2618f);
        */

        protected MapField<uint, Skill>? underlying;
       
        protected virtual bool lazyInit() {
            if (null != underlying) return true;
             BulletConfig BasicPistolBulletAir = new BulletConfig {
                StartupFrames = 6,
                              ActiveFrames = 360,
                              HitStunFrames = 8,
                              BlockStunFrames = 7,
                              CooldownFrames = 11,
                              Damage = 10,
                              PushbackVelX = primitiveConsts.NoLockVel,
                              PushbackVelY = primitiveConsts.NoLockVel,
                              SelfLockVelX = primitiveConsts.NoLockVel,
                              SelfLockVelY = primitiveConsts.NoLockVel,
                              SelfLockVelYWhenFlying = primitiveConsts.NoLockVel,
                              HitboxOffsetX = 16f,
                              HitboxOffsetY = HunterPistolOffsetYAir,
                              HitboxHalfSizeX = 2,
                              HitboxHalfSizeY = 2,
                              AnimName = "PistolBullet1",
                              Speed = 6.0f * BATTLE_DYNAMICS_FPS,
                              Hardness = 4,
                              HitAnimRdfCnt = 45,
                              VanishingAnimRdfCnt = 25,
                              // [WARNING] For "MechanicalCartridge", don't set "PushbackVelX" or "PushbackVelY", instead set density of the bullet and rely on the Physics engine to calculate impulse.
                              BType = BulletType.MechanicalCartridge,
                              FireballEmitSfxName = "PistolEmit",
                              HitSfxName = "Piercing",
                              HitOnRockSfxName = "Vanishing8",
                              CancellableStFrame = 11,
                              CancellableEdFrame = 19,
            };

             BulletConfig BasicPistolBulletGround = new BulletConfig(BasicPistolBulletAir)
                .SetHitboxOffsets(16f, HunterPistolOffsetY)
                .SetAllowsWalking(true)
                .SetAllowsCrouching(true);

             BulletConfig BasicPistolBulletCrouch = new BulletConfig(BasicPistolBulletAir)
                .SetSelfLockVel(0, 0, 0)
                .SetHitboxOffsets(11f, HunterPistolOffsetYCrouch);

             BulletConfig BasicPistolBulletWalking = new BulletConfig(BasicPistolBulletAir)
                .SetHitboxOffsets(22f, HunterPistolOffsetY)
                .SetAllowsWalking(true)
                .SetAllowsCrouching(true);

             BulletConfig BasicPistolBulletOnWall = new BulletConfig(BasicPistolBulletAir)
                .SetHitboxOffsets(BasicPistolBulletAir.HitboxOffsetX, HunterPistolOffsetYOnWall);

             Skill HunterPistolWall = new Skill {
                Id = HunterPistolWallId,
                   RecoveryFrames = BasicPistolBulletAir.StartupFrames+BasicPistolBulletAir.CooldownFrames,
                   RecoveryFramesOnBlock = BasicPistolBulletAir.StartupFrames+BasicPistolBulletAir.CooldownFrames,
                   RecoveryFramesOnHit = BasicPistolBulletAir.StartupFrames+BasicPistolBulletAir.CooldownFrames,
                   InvocationType = SkillInvocation.RisingEdge,
                   BoundChState = CharacterState.OnWallAtk1,
                   Atk1MagazineDelta = 1,
            }.AddHit(new BulletConfig(BasicPistolBulletOnWall)
                    .UpsertCancelTransit(EncodePatternForCancelTransit(primitiveConsts.PatternUpB, true, false, true, false, false), HunterAirSlashId)
                    );

             Skill HunterPistol = new Skill {
                Id = HunterPistolId,
                   RecoveryFrames = HunterPistolWall.RecoveryFrames,
                   RecoveryFramesOnBlock = HunterPistolWall.RecoveryFramesOnBlock,
                   RecoveryFramesOnHit = HunterPistolWall.RecoveryFramesOnHit,
                   InvocationType = SkillInvocation.RisingEdge,
                   BoundChState = CharacterState.Atk1,
                   Atk1MagazineDelta = 1,
            }
            .AddHit(new BulletConfig(BasicPistolBulletGround)
                    .UpsertCancelTransit(EncodePatternForCancelTransit(primitiveConsts.PatternUpB, false, false, false, false, false), HunterDragonPunchId)
                    .UpsertCancelTransit(EncodePatternForCancelTransit(primitiveConsts.PatternUpB, false, false, false, false, true), HunterDragonPunchId)
                    .UpsertCancelTransit(EncodePatternForCancelTransit(primitiveConsts.PatternDownB, false, false, false, false, false), HunterPistolCrouchId)
                    .UpsertCancelTransit(EncodePatternForCancelTransit(primitiveConsts.PatternDownB, false, false, false, false, true), HunterPistolCrouchId)
                   );

             Skill HunterPistolAir = new Skill {
                Id = HunterPistolAirId,
                   RecoveryFrames = HunterPistolWall.RecoveryFrames,
                   RecoveryFramesOnBlock = HunterPistolWall.RecoveryFramesOnBlock,
                   RecoveryFramesOnHit = HunterPistolWall.RecoveryFramesOnHit,
                   InvocationType = SkillInvocation.RisingEdge,
                   BoundChState = CharacterState.InAirAtk1,
                   Atk1MagazineDelta = 1,
            }
            .AddHit(new BulletConfig(BasicPistolBulletAir)
                    .UpsertCancelTransit(EncodePatternForCancelTransit(primitiveConsts.PatternUpB, true, false, false, false, false), HunterAirSlashId)
                   );

             Skill HunterPistolWalking = new Skill {
                Id = HunterPistolWalkingId,
                   RecoveryFrames = HunterPistolWall.RecoveryFrames,
                   RecoveryFramesOnBlock = HunterPistolWall.RecoveryFramesOnBlock,
                   RecoveryFramesOnHit = HunterPistolWall.RecoveryFramesOnHit,
                   InvocationType = SkillInvocation.RisingEdge,
                   BoundChState = CharacterState.WalkingAtk1,
                   Atk1MagazineDelta = 1,
            }
            .AddHit(new BulletConfig(BasicPistolBulletWalking)
                    .UpsertCancelTransit(EncodePatternForCancelTransit(primitiveConsts.PatternUpB, false, false, false, false, false), HunterDragonPunchId)
                    .UpsertCancelTransit(EncodePatternForCancelTransit(primitiveConsts.PatternUpB, false, false, false, false, true), HunterDragonPunchId)
                    .UpsertCancelTransit(EncodePatternForCancelTransit(primitiveConsts.PatternDownB, false, false, false, false, false), HunterPistolCrouchId)
                    .UpsertCancelTransit(EncodePatternForCancelTransit(primitiveConsts.PatternDownB, false, false, false, false, true), HunterPistolCrouchId)
                   );

             Skill HunterPistolCrouch = new Skill {
                Id = HunterPistolCrouchId,
                   RecoveryFrames = HunterPistolWall.RecoveryFrames,
                   RecoveryFramesOnBlock = HunterPistolWall.RecoveryFramesOnBlock,
                   RecoveryFramesOnHit = HunterPistolWall.RecoveryFramesOnHit,
                   InvocationType = SkillInvocation.RisingEdge,
                   BoundChState = CharacterState.CrouchAtk1,
                   Atk1MagazineDelta = 1,
            }
            .AddHit(new BulletConfig(BasicPistolBulletCrouch)
                    .UpsertCancelTransit(EncodePatternForCancelTransit(primitiveConsts.PatternUpB, false, true, false, false, false), HunterDragonPunchId)
                   );

            /////////////////////////////////////////////////////////////////////////////////////////
             BulletConfig BasicChargedPistolBulletAir = new BulletConfig {
                StartupFrames = 6,
                              ActiveFrames = 360,
                              HitStunFrames = MAGIC_RDF_CNT_INFINITE,
                              BlowUp = true,
                              BlockStunFrames = 18,
                              CooldownFrames = 11,
                              Damage = 28,
                              PushbackVelX = 3.0f * BATTLE_DYNAMICS_FPS,
                              PushbackVelY = 4.0f * BATTLE_DYNAMICS_FPS,
                              SelfLockVelX = primitiveConsts.NoLockVel,
                              SelfLockVelY = primitiveConsts.NoLockVel,
                              SelfLockVelYWhenFlying = primitiveConsts.NoLockVel,
                              HitboxOffsetX = 16f,
                              HitboxOffsetY = HunterPistolOffsetYAir,
                              HitboxHalfSizeX = 2,
                              HitboxHalfSizeY = 2,
                              AnimName = "PistolBullet2",
                              Speed = 8.5f * BATTLE_DYNAMICS_FPS,
                              Hardness = 10,
                              HitAnimRdfCnt = 45,
                              VanishingAnimRdfCnt = 25,
                              GuardBreakerExtraHitCnt = 6,
                              // [WARNING] For "MechanicalCartridge", don't set "PushbackVelX" or "PushbackVelY", instead set density of the bullet and rely on the Physics engine to calculate impulse.
                              BType = BulletType.MechanicalCartridge,
                              FireballEmitSfxName = "ChargedPistolEmit",
                              HitSfxName = "Piercing",
                              HitOnRockSfxName = "Vanishing8",
                              CancellableStFrame = 11,
                              CancellableEdFrame = 19,
            };

             BulletConfig BasicChargedPistolBulletGround = new BulletConfig(BasicChargedPistolBulletAir)
                .SetHitboxOffsets(16f, HunterPistolOffsetY)
                .SetAllowsWalking(true)
                .SetAllowsCrouching(true);

             BulletConfig BasicChargedPistolBulletCrouch = new BulletConfig(BasicChargedPistolBulletAir)
                .SetSelfLockVel(0, 0, 0)
                .SetHitboxOffsets(11f, HunterPistolOffsetYCrouch);

             BulletConfig BasicChargedPistolBulletWalking = new BulletConfig(BasicChargedPistolBulletAir)
                .SetHitboxOffsets(22f, HunterPistolOffsetY)
                .SetAllowsWalking(true)
                .SetAllowsCrouching(true);

             BulletConfig BasicChargedPistolBulletOnWall = new BulletConfig(BasicChargedPistolBulletAir)
                .SetHitboxOffsets(BasicChargedPistolBulletAir.HitboxOffsetX, HunterPistolOffsetYOnWall);

             Skill HunterChargedPistolWall = new Skill {
                Id = HunterChargedPistolWallId,
                   RecoveryFrames = BasicChargedPistolBulletAir.StartupFrames+BasicChargedPistolBulletAir.CooldownFrames,
                   RecoveryFramesOnBlock = BasicChargedPistolBulletAir.StartupFrames+BasicChargedPistolBulletAir.CooldownFrames,
                   RecoveryFramesOnHit = BasicChargedPistolBulletAir.StartupFrames+BasicChargedPistolBulletAir.CooldownFrames,
                   InvocationType = SkillInvocation.FallingEdge,
                   BoundChState = CharacterState.OnWallAtk1,
                   Atk1MagazineDelta = 1,
            }.AddHit(new BulletConfig(BasicChargedPistolBulletOnWall)
                    .UpsertCancelTransit(EncodePatternForCancelTransit(primitiveConsts.PatternUpB, true, false, true, false, false), HunterAirSlashId)
                    );

             Skill HunterChargedPistol = new Skill {
                Id = HunterChargedPistolId,
                   RecoveryFrames = HunterChargedPistolWall.RecoveryFrames,
                   RecoveryFramesOnBlock = HunterChargedPistolWall.RecoveryFramesOnBlock,
                   RecoveryFramesOnHit = HunterChargedPistolWall.RecoveryFramesOnHit,
                   InvocationType = SkillInvocation.FallingEdge,
                   BoundChState = CharacterState.Atk1,
                   Atk1MagazineDelta = 1,
            }
            .AddHit(new BulletConfig(BasicChargedPistolBulletGround)
                    .UpsertCancelTransit(EncodePatternForCancelTransit(primitiveConsts.PatternUpB, false, false, false, false, false), HunterDragonPunchId)
                    .UpsertCancelTransit(EncodePatternForCancelTransit(primitiveConsts.PatternUpB, false, false, false, false, true), HunterDragonPunchId)
                   );

             Skill HunterChargedPistolAir = new Skill {
                Id = HunterChargedPistolAirId,
                   RecoveryFrames = HunterChargedPistolWall.RecoveryFrames,
                   RecoveryFramesOnBlock = HunterChargedPistolWall.RecoveryFramesOnBlock,
                   RecoveryFramesOnHit = HunterChargedPistolWall.RecoveryFramesOnHit,
                   InvocationType = SkillInvocation.FallingEdge,
                   BoundChState = CharacterState.InAirAtk1,
                   Atk1MagazineDelta = 1,
            }
            .AddHit(new BulletConfig(BasicChargedPistolBulletAir)
                    .UpsertCancelTransit(EncodePatternForCancelTransit(primitiveConsts.PatternUpB, true, false, false, false, false), HunterAirSlashId)
                   );

             Skill HunterChargedPistolWalking = new Skill {
                Id = HunterChargedPistolWalkingId,
                   RecoveryFrames = HunterChargedPistolWall.RecoveryFrames,
                   RecoveryFramesOnBlock = HunterChargedPistolWall.RecoveryFramesOnBlock,
                   RecoveryFramesOnHit = HunterChargedPistolWall.RecoveryFramesOnHit,
                   InvocationType = SkillInvocation.FallingEdge,
                   BoundChState = CharacterState.WalkingAtk1,
                   Atk1MagazineDelta = 1,
            }
            .AddHit(new BulletConfig(BasicChargedPistolBulletWalking)
                    .UpsertCancelTransit(EncodePatternForCancelTransit(primitiveConsts.PatternUpB, false, false, false, false, false), HunterDragonPunchId)
                    .UpsertCancelTransit(EncodePatternForCancelTransit(primitiveConsts.PatternUpB, false, false, false, false, true), HunterDragonPunchId)
                   );

             Skill HunterChargedPistolCrouch = new Skill {
                Id = HunterChargedPistolCrouchId,
                   RecoveryFrames = HunterChargedPistolWall.RecoveryFrames,
                   RecoveryFramesOnBlock = HunterChargedPistolWall.RecoveryFramesOnBlock,
                   RecoveryFramesOnHit = HunterChargedPistolWall.RecoveryFramesOnHit,
                   InvocationType = SkillInvocation.FallingEdge,
                   BoundChState = CharacterState.CrouchAtk1,
                   Atk1MagazineDelta = 1,
            }
            .AddHit(new BulletConfig(BasicChargedPistolBulletCrouch)
                    .UpsertCancelTransit(EncodePatternForCancelTransit(primitiveConsts.PatternUpB, false, true, false, false, false), HunterDragonPunchId)
                   );
            /////////////////////////////////////////////////////////////////////////////////////////

             BulletConfig BasicBladeHit1 = new BulletConfig {
                StartupFrames = 5,
                              StartupInvincibleFrames = 3,
                              ActiveFrames = 12,
                              HitStunFrames = 18,
                              BlockStunFrames = 8,
                              CooldownFrames = 5,
                              Damage = 10,
                              PushbackVelX = 0.3f * BATTLE_DYNAMICS_FPS,
                              PushbackVelY = primitiveConsts.NoLockVel,
                              SelfLockVelX = 0,
                              SelfLockVelY = primitiveConsts.NoLockVel,
                              SelfLockVelYWhenFlying = primitiveConsts.NoLockVel,
                              HitboxOffsetX = 11f,
                              HitboxOffsetY = 17f,
                              HitboxHalfSizeX = 12f,
                              HitboxHalfSizeY = 17f,
                              CancellableStFrame = 10,
                              CancellableEdFrame = 21,
                              AnimName = "MeleeSlash1",
                              HitAnimRdfCnt = 45,
                              VanishingAnimRdfCnt = 25,
                              BType = BulletType.Melee,
                              Hardness = 5,
                              GuardBreakerExtraHitCnt = 1,
                              ReflectFireballXIfNotHarder = true,
                              CharacterEmitSfxName = "SlashEmitSpd1",
                              HitSfxName="Melee_Hit2",
                              RemainsUponHit = true,
            };

             BulletConfig BasicBladeHit2 = new BulletConfig {
                StartupFrames = 6,
                              StartupInvincibleFrames = 3,
                              ActiveFrames = 12,
                              HitStunFrames = 20,
                              BlockStunFrames = 8,
                              CooldownFrames = 6,
                              Damage = 8,
                              PushbackVelX = 0.5f * BATTLE_DYNAMICS_FPS,
                              PushbackVelY = primitiveConsts.NoLockVel,
                              SelfLockVelX = 0.1f * BATTLE_DYNAMICS_FPS,
                              SelfLockVelY = primitiveConsts.NoLockVel,
                              SelfLockVelYWhenFlying = primitiveConsts.NoLockVel,
                              HitboxOffsetX = 12f,
                              HitboxOffsetY = 17f,
                              HitboxHalfSizeX = 13f,
                              HitboxHalfSizeY = 18f,
                              CancellableStFrame = 11,
                              CancellableEdFrame = 24,
                              AnimName = "MeleeSlash1",
                              HitAnimRdfCnt = 45,
                              VanishingAnimRdfCnt = 25,
                              BType = BulletType.Melee,
                              Hardness = 6,
                              GuardBreakerExtraHitCnt = 1,
                              ReflectFireballXIfNotHarder = true,
                              CharacterEmitSfxName = "SlashEmitSpd2",
                              HitSfxName="Melee_Hit2",
                              RemainsUponHit = true,
            };

             BulletConfig BasicBladeHit3 = new BulletConfig {
                StartupFrames = 15,
                              StartupInvincibleFrames = 10,
                              ActiveFrames = 12,
                              HitStunFrames = 40,
                              BlockStunFrames = 8,
                              CooldownFrames = 25,
                              Damage = 15,
                              PushbackVelX = 0.5f * BATTLE_DYNAMICS_FPS,
                              PushbackVelY = -0.5f * BATTLE_DYNAMICS_FPS,
                              SelfLockVelX = 0.2f * BATTLE_DYNAMICS_FPS,
                              SelfLockVelY = primitiveConsts.NoLockVel,
                              SelfLockVelYWhenFlying = primitiveConsts.NoLockVel,
                              HitboxOffsetX = 23f,
                              HitboxOffsetY = 17f,
                              HitboxHalfSizeX = 23f,
                              HitboxHalfSizeY = 18f,
                              AnimName = "MeleeSlash1",
                              HitAnimRdfCnt = 45,
                              VanishingAnimRdfCnt = 25,
                              BType = BulletType.Melee,
                              Hardness = 7,
                              GuardBreakerExtraHitCnt = 1,
                              ReflectFireballXIfNotHarder = true,
                              CharacterEmitSfxName = "SlashEmitSpd3",
                              HitSfxName="Melee_Hit2",
                              RemainsUponHit = true,
            };

             BulletConfig BasicBladeCrouchHit1 = new BulletConfig {
                StartupFrames = 5,
                              StartupInvincibleFrames = 2,
                              ActiveFrames = 12,
                              HitStunFrames = 18,
                              BlockStunFrames = 8,
                              CooldownFrames = 4,
                              Damage = 5,
                              PushbackVelX = 0.3f * BATTLE_DYNAMICS_FPS,
                              PushbackVelY = primitiveConsts.NoLockVel,
                              SelfLockVelX = 0,
                              SelfLockVelY = primitiveConsts.NoLockVel,
                              SelfLockVelYWhenFlying = primitiveConsts.NoLockVel,
                              HitboxOffsetX = 10f,
                              HitboxOffsetY = 13f,
                              HitboxHalfSizeX = 18f,
                              HitboxHalfSizeY = 6f,
                              CancellableStFrame = 10,
                              CancellableEdFrame = 24,
                              AnimName = "MeleeSlash1",
                              HitAnimRdfCnt = 45,
                              VanishingAnimRdfCnt = 25,
                              BType = BulletType.Melee,
                              Hardness = 4,
                              GuardBreakerExtraHitCnt = 1,
                              ReflectFireballXIfNotHarder = true,
                              CharacterEmitSfxName = "SlashEmitSpd1",
                              HitSfxName="Melee_Hit2",
                              RemainsUponHit = false,
                              MeleeHitSelfStunFrames = PbPrimitives.DEFAULT_MELEE_HIT_SELF_STUN_FRAMES,
            };

             BulletConfig BasicBladeAirHit1 = new BulletConfig(BasicBladeHit1)
                .SetActiveFrames(16)
                .SetCancellableFrames(0, 0)
                .SetHitboxOffsets(12f, 16f)
                .SetHitboxHalfSizes(13f, 16f)
                .SetRemainsUponHit(false)
                .SetMeleeHitSelfStunFrames(PbPrimitives.DEFAULT_MELEE_HIT_SELF_STUN_FRAMES)
                .SetSelfLockVel(primitiveConsts.NoLockVel, primitiveConsts.NoLockVel, primitiveConsts.NoLockVel);

            BulletConfig BladeGirlGroundSlash1Hit1 = new BulletConfig(BasicBladeHit1)
                    .SetRemainsUponHit(false)
                    .SetMeleeHitSelfStunFrames(10)
                    .UpsertCancelTransit(EncodePatternForCancelTransit(primitiveConsts.PatternB, false, false, false, false, false), BladeGirlGroundSlash2Id)
                    .UpsertCancelTransit(EncodePatternForCancelTransit(primitiveConsts.PatternDownB, false, false, false, false, false), BladeGirlCrouchSlashId);

             Skill BladeGirlGroundSlash1 = new Skill {
                Id = BladeGirlGroundSlash1Id,
                   RecoveryFrames = BasicBladeHit1.StartupFrames+BasicBladeHit1.ActiveFrames+BasicBladeHit1.CooldownFrames,
                   RecoveryFramesOnBlock = BasicBladeHit1.StartupFrames+BasicBladeHit1.ActiveFrames+BasicBladeHit1.CooldownFrames,
                   RecoveryFramesOnHit = BasicBladeHit1.StartupFrames+BasicBladeHit1.ActiveFrames+BasicBladeHit1.CooldownFrames,
                   InvocationType = SkillInvocation.RisingEdge,
                   BoundChState = CharacterState.Atk1
            }.AddHit(BladeGirlGroundSlash1Hit1);

             Skill BladeGirlGroundSlash2 = new Skill {
                Id = BladeGirlGroundSlash2Id,
                   RecoveryFrames = BasicBladeHit2.StartupFrames+BasicBladeHit2.ActiveFrames+BasicBladeHit2.CooldownFrames,
                   RecoveryFramesOnBlock = BasicBladeHit2.StartupFrames+BasicBladeHit2.ActiveFrames+BasicBladeHit2.CooldownFrames,
                   RecoveryFramesOnHit = BasicBladeHit2.StartupFrames+BasicBladeHit2.ActiveFrames+BasicBladeHit2.CooldownFrames,
                   InvocationType = SkillInvocation.RisingEdge,
                   BoundChState = CharacterState.Atk2
            }.AddHit(
                    new BulletConfig(BasicBladeHit2)
                    .UpsertCancelTransit(EncodePatternForCancelTransit(primitiveConsts.PatternB, false, false, false, false, false), BladeGirlGroundSlash3Id)
                    .UpsertCancelTransit(EncodePatternForCancelTransit(primitiveConsts.PatternDownB, false, false, false, false, false), BladeGirlCrouchSlashId)
                    );

             Skill BladeGirlGroundSlash3 = new Skill {
                Id = BladeGirlGroundSlash3Id,
                   RecoveryFrames = BasicBladeHit3.StartupFrames+BasicBladeHit3.ActiveFrames+BasicBladeHit3.CooldownFrames,
                   RecoveryFramesOnBlock = BasicBladeHit3.StartupFrames+BasicBladeHit3.ActiveFrames+BasicBladeHit3.CooldownFrames,
                   RecoveryFramesOnHit = BasicBladeHit3.StartupFrames+BasicBladeHit3.ActiveFrames+BasicBladeHit3.CooldownFrames,
                   InvocationType = SkillInvocation.RisingEdge,
                   BoundChState = CharacterState.Atk3
            }.AddHit(BasicBladeHit3);

             Skill BladeGirlCrouchSlash1 = new Skill {
                Id = BladeGirlCrouchSlashId,
                   RecoveryFrames = BasicBladeCrouchHit1.StartupFrames+BasicBladeCrouchHit1.ActiveFrames+BasicBladeCrouchHit1.CooldownFrames,
                   RecoveryFramesOnBlock = BasicBladeCrouchHit1.StartupFrames+BasicBladeCrouchHit1.ActiveFrames+BasicBladeCrouchHit1.CooldownFrames,
                   RecoveryFramesOnHit = BasicBladeCrouchHit1.StartupFrames+BasicBladeCrouchHit1.ActiveFrames+BasicBladeCrouchHit1.CooldownFrames,
                   InvocationType = SkillInvocation.RisingEdge,
                   BoundChState = CharacterState.CrouchAtk1
            }.AddHit(BasicBladeCrouchHit1);

             Skill BladeGirlAirSlash1 = new Skill {
                Id = BladeGirlAirSlash1Id,
                   RecoveryFrames = BasicBladeAirHit1.StartupFrames+BasicBladeAirHit1.ActiveFrames+BasicBladeAirHit1.CooldownFrames,
                   RecoveryFramesOnBlock = BasicBladeAirHit1.StartupFrames+BasicBladeAirHit1.ActiveFrames+BasicBladeAirHit1.CooldownFrames,
                   RecoveryFramesOnHit = BasicBladeAirHit1.StartupFrames+BasicBladeAirHit1.ActiveFrames+BasicBladeAirHit1.CooldownFrames,
                   InvocationType = SkillInvocation.RisingEdge,
                   BoundChState = CharacterState.InAirAtk1
            }.AddHit(BasicBladeAirHit1);

             BulletConfig BasicGroundDashingHit1 = new BulletConfig {
                StartupFrames = 4,
                              StartupInvincibleFrames = 2,
                              ActiveFrames = 12,
                              CooldownFrames = 5,
                              PushbackVelX = primitiveConsts.NoLockVel,
                              PushbackVelY = primitiveConsts.NoLockVel,
                              SelfLockVelX = 4.2f * BATTLE_DYNAMICS_FPS,
                              SelfLockVelY = primitiveConsts.NoLockVel,
                              SelfLockVelYWhenFlying = primitiveConsts.NoLockVel,
                              BType = BulletType.Melee,
                              CharacterEmitSfxName = "SlashEmitSpd1",
            };

             BulletConfig BasicAirDashingHit1 = new BulletConfig {
                StartupFrames = 4,
                              StartupInvincibleFrames = 2,
                              ActiveFrames = 12,
                              CooldownFrames = 5,
                              PushbackVelX = primitiveConsts.NoLockVel,
                              PushbackVelY = primitiveConsts.NoLockVel,
                              SelfLockVelX = 4.0f * BATTLE_DYNAMICS_FPS,
                              SelfLockVelY = 0,
                              SelfLockVelYWhenFlying = 0,
                              BType = BulletType.Melee,
                              CharacterEmitSfxName = "SlashEmitSpd1",
                              VanishingAnimRdfCnt = 25,
                              AnimName = "AirDashRipple",
            };

             BulletConfig BasicSlidingHit1 = new BulletConfig {
                StartupFrames = 4,
                              StartupInvincibleFrames = 2,
                              ActiveFrames = 12,
                              CooldownFrames = 5,
                              VanishingAnimRdfCnt = 25,
                              PushbackVelX = primitiveConsts.NoLockVel,
                              PushbackVelY = primitiveConsts.NoLockVel,
                              SelfLockVelX = 4.0f * BATTLE_DYNAMICS_FPS,
                              SelfLockVelY = primitiveConsts.NoLockVel,
                              SelfLockVelYWhenFlying = primitiveConsts.NoLockVel,
                              BType = BulletType.Melee,
                              CharacterEmitSfxName = "SlashEmitSpd2",
                              AnimName = "SlidingDust",
            };

             Skill BladeGirlSliding = new Skill {
                Id = BladeGirlSlidingId,
                   RecoveryFrames = BasicSlidingHit1.StartupFrames+BasicSlidingHit1.ActiveFrames+BasicSlidingHit1.CooldownFrames,
                   RecoveryFramesOnBlock = BasicSlidingHit1.StartupFrames+BasicSlidingHit1.ActiveFrames+BasicSlidingHit1.CooldownFrames,
                   RecoveryFramesOnHit = BasicSlidingHit1.StartupFrames+BasicSlidingHit1.ActiveFrames+BasicSlidingHit1.CooldownFrames,
                   InvocationType = SkillInvocation.RisingEdge,
                   BoundChState = CharacterState.Sliding
            }.AddHit(
                    new BulletConfig(BasicSlidingHit1)
                    .SetCancellableFrames(11, 19)
                    .UpsertCancelTransit(EncodePatternForCancelTransit(primitiveConsts.PatternB, false, false, false, false, false), BladeGirlCrouchSlashId)
                    .UpsertCancelTransit(EncodePatternForCancelTransit(primitiveConsts.PatternDownB, false, false, false, false, false), BladeGirlCrouchSlashId)
                    )
            ;

             Skill BladeGirlAirDashing = new Skill {
                Id = BladeGirlAirDashingId,
                   RecoveryFrames = BasicAirDashingHit1.StartupFrames+BasicAirDashingHit1.ActiveFrames+BasicAirDashingHit1.CooldownFrames,
                   RecoveryFramesOnBlock = BasicAirDashingHit1.StartupFrames+BasicAirDashingHit1.ActiveFrames+BasicAirDashingHit1.CooldownFrames,
                   RecoveryFramesOnHit = BasicAirDashingHit1.StartupFrames+BasicAirDashingHit1.ActiveFrames+BasicAirDashingHit1.CooldownFrames,
                   InvocationType = SkillInvocation.RisingEdge,
                   AirDashQuotaDelta = 1,
                   BoundChState = CharacterState.InAirDashing
            }.AddHit(
                    new BulletConfig(BasicAirDashingHit1)
                    );

            BulletConfig BladeGirlDragonPunchHit1 = new BulletConfig(BladeGirlGroundSlash1Hit1)
                .SetBlowUp(false)
                .SetBlowUpOnAirHitOnly(true)
                .SetHitStunFrames(MAGIC_RDF_CNT_INFINITE)
                .SetBlockStunFrames(10)
                .SetStartupFrames(5)
                .SetActiveFrames(21)
                .SetCooldownFrames(20)
                .SetCancellableFrames(0, 0)
                .SetHitboxOffsets(13f, 28f)
                .SetDelaySelfVelToActive(true)
                .SetHitboxHalfSizes(8f, 24f)
                .SetRemainsUponHit(true)
                .SetPushbacks(3.0f * BATTLE_DYNAMICS_FPS, 4.0f * BATTLE_DYNAMICS_FPS)
                .SetSelfLockVel(1.8f * BATTLE_DYNAMICS_FPS, 6.0f * BATTLE_DYNAMICS_FPS, primitiveConsts.NoLockVel);

            Skill BladeGirlDragonPunch = new Skill {
                Id = BladeGirlDragonPunchId,
                   RecoveryFrames = BladeGirlDragonPunchHit1.StartupFrames + BladeGirlDragonPunchHit1.ActiveFrames + BladeGirlDragonPunchHit1.CooldownFrames,
                   RecoveryFramesOnBlock = BladeGirlDragonPunchHit1.StartupFrames + BladeGirlDragonPunchHit1.ActiveFrames + BladeGirlDragonPunchHit1.CooldownFrames,
                   RecoveryFramesOnHit = BladeGirlDragonPunchHit1.StartupFrames + BladeGirlDragonPunchHit1.ActiveFrames + BladeGirlDragonPunchHit1.CooldownFrames,
                   InvocationType = SkillInvocation.RisingEdge,
                   BoundChState = CharacterState.Atk6
            }.AddHit(BladeGirlDragonPunchHit1);

            BulletConfig BladeGirlDiverImpactHit1 = new BulletConfig {
                StartupFrames = 5,
                              StartupInvincibleFrames = 3,
                              ActiveFrames = primitiveConsts.MagicRdfCntInfinite,
                              HitStunFrames = 18,
                              BlockStunFrames = 8,
                              CooldownFrames = 16,
                              Damage = 0,
                              GroundImpactMeleeCollision = true,
                              PushbackVelX = 0,
                              PushbackVelY = -0.5f*BATTLE_DYNAMICS_FPS,
                              SelfLockVelX = 0,
                              SelfLockVelY = -16f*BATTLE_DYNAMICS_FPS,
                              SelfLockVelYWhenFlying = primitiveConsts.NoLockVel,
                              HitboxOffsetX = 11f,
                              HitboxOffsetY = 17f,
                              HitboxHalfSizeX = 2f,
                              HitboxHalfSizeY = 2f,
                              CancellableStFrame = 0,
                              CancellableEdFrame = 0,
                              HitAnimRdfCnt = 45,
                              VanishingAnimRdfCnt = 25,
                              BType = BulletType.Melee,
                              Hardness = 5,
                              AnimName = "MeleeSlash1",
                              GuardBreakerExtraHitCnt = 2,
                              CharacterEmitSfxName = "SlashEmitSpd1",
                              HitSfxName="Melee_Hit2",
                              RemainsUponHit = false,
                              MhType = MultiHitType.FromPrevHitAnyway,
            }; 

            Skill BladeGirlDiverImpact = new Skill {
                Id = BladeGirlDiverImpactId,
                   RecoveryFrames = BladeGirlDiverImpactHit1.StartupFrames + BladeGirlDiverImpactHit1.ActiveFrames + BladeGirlDiverImpactHit1.CooldownFrames,
                   RecoveryFramesOnBlock = BladeGirlDiverImpactHit1.StartupFrames + BladeGirlDiverImpactHit1.ActiveFrames + BladeGirlDiverImpactHit1.CooldownFrames,
                   RecoveryFramesOnHit = BladeGirlDiverImpactHit1.StartupFrames + BladeGirlDiverImpactHit1.ActiveFrames + BladeGirlDiverImpactHit1.CooldownFrames,
                   InvocationType = SkillInvocation.RisingEdge,
                   BoundChState = CharacterState.Atk7
            }.AddHit(BladeGirlDiverImpactHit1);

             Skill BountyhunterSliding = new Skill {
                Id = HunterSlidingId,
                   RecoveryFrames = BasicSlidingHit1.StartupFrames+BasicSlidingHit1.ActiveFrames+BasicSlidingHit1.CooldownFrames,
                   RecoveryFramesOnBlock = BasicSlidingHit1.StartupFrames+BasicSlidingHit1.ActiveFrames+BasicSlidingHit1.CooldownFrames,
                   RecoveryFramesOnHit = BasicSlidingHit1.StartupFrames+BasicSlidingHit1.ActiveFrames+BasicSlidingHit1.CooldownFrames,
                   InvocationType = SkillInvocation.RisingEdge,
                   BoundChState = CharacterState.Sliding
            }.AddHit(
                    new BulletConfig(BasicSlidingHit1)
                    );

             BulletConfig SlowBladeHit1 = new BulletConfig(BasicBladeHit1)
                .SetStartupFrames(26)
                .SetActiveFrames(4)
                .SetCooldownFrames(6)
                ; 

             BulletConfig SlowBladeAirHit1 = new BulletConfig(SlowBladeHit1)
                .SetSelfLockVel(primitiveConsts.NoLockVel, primitiveConsts.NoLockVel, primitiveConsts.NoLockVel);

             Skill BlackSaber1AirSlash1 = new Skill {
                Id = BlackSaber1AirSlash1Id,
                   RecoveryFrames = SlowBladeAirHit1.StartupFrames+SlowBladeAirHit1.ActiveFrames+SlowBladeAirHit1.CooldownFrames,
                   RecoveryFramesOnBlock = SlowBladeAirHit1.StartupFrames+SlowBladeAirHit1.ActiveFrames+SlowBladeAirHit1.CooldownFrames,
                   RecoveryFramesOnHit = SlowBladeAirHit1.StartupFrames+SlowBladeAirHit1.ActiveFrames+SlowBladeAirHit1.CooldownFrames,
                   InvocationType = SkillInvocation.RisingEdge,
                   BoundChState = CharacterState.InAirAtk1
            }.AddHit(SlowBladeAirHit1);

             Skill BlackSaber1GroundSlash1 = new Skill {
                Id = BlackSaber1GroundSlash1Id,
                   RecoveryFrames = SlowBladeHit1.StartupFrames+SlowBladeHit1.ActiveFrames+SlowBladeHit1.CooldownFrames,
                   RecoveryFramesOnBlock = SlowBladeHit1.StartupFrames+SlowBladeHit1.ActiveFrames+SlowBladeHit1.CooldownFrames,
                   RecoveryFramesOnHit = SlowBladeHit1.StartupFrames+SlowBladeHit1.ActiveFrames+SlowBladeHit1.CooldownFrames,
                   InvocationType = SkillInvocation.RisingEdge,
                   BoundChState = CharacterState.Atk1
            }.AddHit(SlowBladeHit1);

             BulletConfig BasicRapidFireHit1 = new BulletConfig {
                StartupFrames = 45,
                              ActiveFrames = 60,
                              HitStunFrames = 8,
                              BlockStunFrames = 8,
                              CooldownFrames = 12,
                              Damage = 2,
                              PushbackVelX = primitiveConsts.NoLockVel,
                              PushbackVelY = primitiveConsts.NoLockVel,
                              SelfLockVelX = 0,
                              SelfLockVelY = primitiveConsts.NoLockVel,
                              SelfLockVelYWhenFlying = primitiveConsts.NoLockVel,
                              HitboxOffsetX = 16f,
                              HitboxOffsetY = BlackShooter1RapidFireOffsetY,
                              HitboxHalfSizeX = 2,
                              HitboxHalfSizeY = 2,
                              AnimName = "MiniBullet1",
                              Speed = 6.5f * BATTLE_DYNAMICS_FPS,
                              Hardness = 4,
                              HitAnimRdfCnt = 45,
                              VanishingAnimRdfCnt = 25,
                              // [WARNING] For "MechanicalCartridge", don't set "PushbackVelX" or "PushbackVelY", instead set density of the bullet and rely on the Physics engine to calculate impulse.
                              BType = BulletType.MechanicalCartridge,
                              FireballEmitSfxName = "PistolEmit",
                              HitSfxName = "Piercing",
                              HitOnRockSfxName = "Vanishing7",
                              RenderRotationAlongVelocity = false,
                              SimultaneousMultiHitCnt = 3,
                              // Carry the muzzle pose from the shooter at Startup -> Active, so a moving shooter
                              // leaves its current muzzle instead of the emission-frame position.
                              StartupCarriesHitboxOffset = true,
            };

             BulletConfig BasicRapidFireHit2 = new BulletConfig(BasicRapidFireHit1)
                .SetStartupFrames(BasicRapidFireHit1.StartupFrames + 9)
                .SetHitboxOffsets(16f, BlackShooter1RapidFireOffsetY + 4f)
                .SetSimultaneousMultiHitCnt(2);
             BasicRapidFireHit2.EmissionInduced = true;

             BulletConfig BasicRapidFireHit3 = new BulletConfig(BasicRapidFireHit2)
                .SetStartupFrames(BasicRapidFireHit2.StartupFrames + 9)
                .SetHitboxOffsets(16f, BlackShooter1RapidFireOffsetY - 4f)
                .SetSimultaneousMultiHitCnt(1);

             BulletConfig BasicRapidFireHit4 = new BulletConfig(BasicRapidFireHit3)
                .SetStartupFrames(BasicRapidFireHit3.StartupFrames + 9)
                .SetHitboxOffsets(16f, BlackShooter1RapidFireOffsetY - 2f)
                .SetMhType(MultiHitType.None)
                .SetSimultaneousMultiHitCnt(0);

             Skill BlackShooter1RapidFire = new Skill{
                Id = BlackShooter1RapidFireId,
                   RecoveryFrames = BasicRapidFireHit1.StartupFrames+BasicRapidFireHit1.CooldownFrames,
                   RecoveryFramesOnBlock = BasicRapidFireHit1.StartupFrames+BasicRapidFireHit1.CooldownFrames,
                   RecoveryFramesOnHit = BasicRapidFireHit1.StartupFrames+BasicRapidFireHit1.CooldownFrames,
                   MpDelta = 260,
                   InvocationType = SkillInvocation.RisingEdge,
                   BoundChState = CharacterState.Atk1,
            }
            .AddHit(BasicRapidFireHit1) 
                .AddHit(BasicRapidFireHit2) 
                .AddHit(BasicRapidFireHit3) 
                .AddHit(BasicRapidFireHit4); 

             BulletConfig BasicTimedBombHit1 = new BulletConfig {
                StartupFrames = 80,
                              ActiveFrames = 180,
                              HitStunFrames = 0,
                              BlockStunFrames = 4,
                              CooldownFrames = 40,
                              Damage = 0,
                              PushbackVelX = primitiveConsts.NoLockVel,
                              PushbackVelY = primitiveConsts.NoLockVel,
                              SelfLockVelX = 0,
                              SelfLockVelY = primitiveConsts.NoLockVel,
                              SelfLockVelYWhenFlying = primitiveConsts.NoLockVel,
                              HitboxOffsetX = 16f,
                              HitboxOffsetY = 14f,
                              HitboxHalfSizeX = 5f,
                              HitboxHalfSizeY = 5f,
                              AnimName = "TimedBomb1",
                              Speed = 3.5f * BATTLE_DYNAMICS_FPS,
                              Hardness = 1,
                              HitAnimRdfCnt = 45,
                              VanishingAnimRdfCnt = 25,
                              BType = BulletType.MechanicalBouncerSpherical,
                              FireballEmitSfxName = "PistolEmit",
                              HitSfxName = "Piercing",
                              HitOnRockSfxName = "Vanishing8",
                              MhType = MultiHitType.FromPrevHitActualOrActiveTimeUp,
                              InitQ = new PbQuat {
                                  X = cTurn45DegsWrtZAxis.X,
                                  Y = cTurn45DegsWrtZAxis.Y,
                                  Z = cTurn45DegsWrtZAxis.Z,
                                  W = cTurn45DegsWrtZAxis.W,
                              },
                              NoHitAnim = true,
                              Restitution = 0.92f,
                              GravityFactor = 0.55f,
            };

             BulletConfig BasicTimedBombHit2 = new BulletConfig {
                StartupFrames = 4,
                              ActiveFrames = 8,
                              HitStunFrames = MAGIC_RDF_CNT_INFINITE,
                              BlowUp = true,
                              BlockStunFrames = 60,
                              CooldownFrames = 12,
                              Damage = 36,
                              PushbackVelX = 3.5f * BATTLE_DYNAMICS_FPS,
                              PushbackVelY = 5.5f * BATTLE_DYNAMICS_FPS,
                              SelfLockVelX = primitiveConsts.NoLockVel,
                              SelfLockVelY = primitiveConsts.NoLockVel,
                              SelfLockVelYWhenFlying = primitiveConsts.NoLockVel,
                              HitboxOffsetX = 0f,
                              HitboxOffsetY = 0f,
                              HitboxHalfSizeX = 16f,
                              HitboxHalfSizeY = 16f,
                              Hardness = 8,
                              HitAnimRdfCnt = 45,
                              VanishingAnimRdfCnt = 25,
                              BType = BulletType.MagicalFireball,
                              FireballEmitSfxName = "PistolEmit",
                              HitSfxName = "Piercing",
                              HitOnRockSfxName = "Vanishing8",
                              MhInheritsSpin = true,
            };

             Skill BlackThrower1TimedBomb = new Skill{
                Id = BlackThrower1TimedBombId,
                   RecoveryFrames = BasicTimedBombHit1.StartupFrames+BasicTimedBombHit1.CooldownFrames,
                   RecoveryFramesOnBlock = BasicTimedBombHit1.StartupFrames+BasicTimedBombHit1.CooldownFrames,
                   RecoveryFramesOnHit = BasicTimedBombHit1.StartupFrames+BasicTimedBombHit1.CooldownFrames,
                   MpDelta = 220,
                   InvocationType = SkillInvocation.RisingEdge,
                   BoundChState = CharacterState.Atk1,
            }
            .AddHit(BasicTimedBombHit1) 
            .AddHit(BasicTimedBombHit2);

             // The projectile's startup/cooldown follow the authored throw animation: the bomb leaves the hand
             // at 30 rdf (0.5s) and the caster recovers at 60 rdf (1.0s), so the full "AdhocBomb" clip fits the state.
             BulletConfig AdhocBombProjectile = new BulletConfig(BasicTimedBombHit1)
                .SetStartupFrames(30)
                .SetActiveFrames(90)
                .SetCooldownFrames(30)
                .SetSelfLockVel(0, 0, 0)
                .SetHitboxOffsets(16f, 20f)
                .SetHitboxHalfSizes(5f, 5f);

             // The regular Bomb keeps the original explosive blast.
             BulletConfig AdhocBombExplosion = new BulletConfig(BasicTimedBombHit2) {
                 BlowUp = true,
             }.SetDamage(30);

             Skill AdhocBomb = new Skill{
                Id = AdhocBombId,
                   RecoveryFrames = AdhocBombProjectile.StartupFrames+AdhocBombProjectile.CooldownFrames,
                   RecoveryFramesOnBlock = AdhocBombProjectile.StartupFrames+AdhocBombProjectile.CooldownFrames,
                   RecoveryFramesOnHit = AdhocBombProjectile.StartupFrames+AdhocBombProjectile.CooldownFrames,
                   MpDelta = 0,
                   InvocationType = SkillInvocation.RisingEdge,
                   BoundChState = CharacterState.AdhocBomb,
            }
            .AddHit(AdhocBombProjectile)
            .AddHit(AdhocBombExplosion);

             // FreezerBomb is the freezing variant, cloned from the regular Bomb above.
             BulletConfig AdhocFreezerBombProjectile = new BulletConfig(AdhocBombProjectile);

             // Mirrors "PbBuffs.ShortFreezer". The blast freezes instead of launching: a hit carrying both
             // "BlowUp" and an associated Freeze lets "BlownUp1" win (see "TestCase89"), so "BlowUp" is
             // cleared here.
             BuffConfig AdhocFreezerBombShortFreezer = new BuffConfig {
                 SpeciesId = 1,
                 StockType = BuffStockType.Timed,
                 Stock = 480,
                 XformChSpeciesId = primitiveConsts.ChSpecies.None,
             }.AddAssociatedDebuff(primitiveConsts.DebuffSpecies.ShortFrozen);

             // The blast is a wide static shockwave: "RemainsUponHit" keeps it from vanishing on the first victim, so
             // every character inside the 128 x 96 px box is frozen once during the Active window (per-victim immune
             // records stop a lingering explosion from hitting the same target twice).
             BulletConfig AdhocFreezerBombExplosion = new BulletConfig(BasicTimedBombHit2) {
                 BuffConfig = AdhocFreezerBombShortFreezer,
                 BlowUp = false,
                 PushbackVelX = 0f,
                 PushbackVelY = primitiveConsts.NoLockVel,
                 RemainsUponHit = true,
                 HitboxOffsetX = 0f,
                 HitboxOffsetY = 0f,
                 HitboxHalfSizeX = 64f,
                 HitboxHalfSizeY = 48f,
                 HitVfxAnimName = "FreezerBombHit",
                 // "FreezerBombHit" is 5 x 40 ms (0.16 s) -> ceil(0.16 * 60) + margin = 16 rdf.
                 HitAnimRdfCnt = 16,
             }.SetDamage(1);

             Skill AdhocFreezerBomb = new Skill{
                Id = AdhocFreezerBombId,
                   RecoveryFrames = AdhocFreezerBombProjectile.StartupFrames+AdhocFreezerBombProjectile.CooldownFrames,
                   RecoveryFramesOnBlock = AdhocFreezerBombProjectile.StartupFrames+AdhocFreezerBombProjectile.CooldownFrames,
                   RecoveryFramesOnHit = AdhocFreezerBombProjectile.StartupFrames+AdhocFreezerBombProjectile.CooldownFrames,
                   MpDelta = 0,
                   InvocationType = SkillInvocation.RisingEdge,
                   BoundChState = CharacterState.AdhocBomb,
            }
            .AddHit(AdhocFreezerBombProjectile)
            .AddHit(AdhocFreezerBombExplosion);

             BulletConfig SlowBladeHit2 = new BulletConfig(BasicBladeHit1)
                .SetDamage(18)
                .SetStartupFrames(26)
                .SetActiveFrames(4)
                .SetCooldownFrames(6)
                ; 

             BulletConfig SlowBladeAirHit2 = new BulletConfig(SlowBladeHit2)
                .SetSelfLockVel(primitiveConsts.NoLockVel, primitiveConsts.NoLockVel, primitiveConsts.NoLockVel);

             Skill ShieldGuard1AirSlash = new Skill {
                Id = ShieldGuard1AirSlashId,
                   RecoveryFrames = SlowBladeAirHit2.StartupFrames+SlowBladeAirHit2.ActiveFrames+SlowBladeAirHit2.CooldownFrames,
                   RecoveryFramesOnBlock = SlowBladeAirHit2.StartupFrames+SlowBladeAirHit2.ActiveFrames+SlowBladeAirHit2.CooldownFrames,
                   RecoveryFramesOnHit = SlowBladeAirHit2.StartupFrames+SlowBladeAirHit2.ActiveFrames+SlowBladeAirHit2.CooldownFrames,
                   InvocationType = SkillInvocation.RisingEdge,
                   BoundChState = CharacterState.InAirAtk1
            }.AddHit(SlowBladeAirHit2);

             Skill ShieldGuard1GroundSlash = new Skill {
                Id = ShieldGuard1GroundSlashId,
                   RecoveryFrames = SlowBladeHit2.StartupFrames+SlowBladeHit2.ActiveFrames+SlowBladeHit2.CooldownFrames,
                   RecoveryFramesOnBlock = SlowBladeHit2.StartupFrames+SlowBladeHit2.ActiveFrames+SlowBladeHit2.CooldownFrames,
                   RecoveryFramesOnHit = SlowBladeHit2.StartupFrames+SlowBladeHit2.ActiveFrames+SlowBladeHit2.CooldownFrames,
                   InvocationType = SkillInvocation.RisingEdge,
                   BoundChState = CharacterState.Atk1
            }.AddHit(SlowBladeHit2);

             Skill Bat1Bite = new Skill {
                Id = Bat1BiteId,
                   RecoveryFrames = SlowBladeAirHit1.StartupFrames+SlowBladeAirHit1.ActiveFrames+SlowBladeAirHit1.CooldownFrames,
                   RecoveryFramesOnBlock = SlowBladeAirHit1.StartupFrames+SlowBladeAirHit1.ActiveFrames+SlowBladeAirHit1.CooldownFrames,
                   RecoveryFramesOnHit = SlowBladeAirHit1.StartupFrames+SlowBladeAirHit1.ActiveFrames+SlowBladeAirHit1.CooldownFrames,
                   InvocationType = SkillInvocation.RisingEdge,
                   BoundChState = CharacterState.Atk1
            }.AddHit(new BulletConfig(SlowBladeAirHit1).SetDamage(6));

             // FireBat1's bite: Bat1Bite under a new skill id, over its own bullet config so the two can diverge later
             // without touching Bat1. Same template ("SlowBladeAirHit1") and damage, i.e. today they behave identically.
             BulletConfig FireBat1BiteHit1 = new BulletConfig(SlowBladeAirHit1);

             Skill FireBat1Bite = new Skill {
                Id = FireBat1BiteId,
                   RecoveryFrames = FireBat1BiteHit1.StartupFrames+FireBat1BiteHit1.ActiveFrames+FireBat1BiteHit1.CooldownFrames,
                   RecoveryFramesOnBlock = FireBat1BiteHit1.StartupFrames+FireBat1BiteHit1.ActiveFrames+FireBat1BiteHit1.CooldownFrames,
                   RecoveryFramesOnHit = FireBat1BiteHit1.StartupFrames+FireBat1BiteHit1.ActiveFrames+FireBat1BiteHit1.CooldownFrames,
                   InvocationType = SkillInvocation.RisingEdge,
                   BoundChState = CharacterState.Atk1
            }.AddHit(new BulletConfig(FireBat1BiteHit1).SetDamage(6));

             BulletConfig BlackShooter2CannonHit1 = new BulletConfig(BasicChargedPistolBulletGround) {
                // MechanicalCartridge with BountyHunter's pistol hardness ("BasicPistolBulletAir" = 4).
                BType = BulletType.MechanicalCartridge,
                Hardness = 4,
            };
             Skill BlackShooter2Cannon = new Skill {
                Id = BlackShooter2CannonId,
                   RecoveryFrames = BasicChargedPistolBulletAir.StartupFrames+BasicChargedPistolBulletAir.CooldownFrames,
                   RecoveryFramesOnBlock = BasicChargedPistolBulletAir.StartupFrames+BasicChargedPistolBulletAir.CooldownFrames,
                   RecoveryFramesOnHit = BasicChargedPistolBulletAir.StartupFrames+BasicChargedPistolBulletAir.CooldownFrames,
                   InvocationType = SkillInvocation.FallingEdge,
                   BoundChState = CharacterState.Atk1,
                   Atk1MagazineDelta = 1,
            }
            .AddHit(BlackShooter2CannonHit1
                    .SetHitboxOffsets(BasicChargedPistolBulletGround.HitboxOffsetX, BlackShooter2CannonOffsetY)
                    .SetIgnoreSlipJumpablePlatforms(true)
            );

             Skill BlackShooter2Pistol = new Skill {
                Id = BlackShooter2PistolId,
                   RecoveryFrames = 136,
                   RecoveryFramesOnBlock = 136,
                   RecoveryFramesOnHit = 136,
                   InvocationType = SkillInvocation.RisingEdge,
                   BoundChState = CharacterState.Atk1,
            }
            .AddHit(new BulletConfig(BasicPistolBulletAir)
                    .SetHitboxOffsets(16f, RedRidinghoodPistolOffsetY)
                    .SetStartupFrames(120)
                    .SetCooldownFrames(16)
                    .SetHitboxHalfSizes(8f, 8f)
                    .SetDamage(15)
                    .SetAnimName("PistolBullet3")
                    .SetSelfLockVel(0f, primitiveConsts.NoLockVel, 0)
                    .SetPushbacks(2.0f * BATTLE_DYNAMICS_FPS, primitiveConsts.NoLockVel)
                     .SetAllowsWalking(false)
                     .SetAirLinearDamping(0.2f)
                     .SetStartupCarriesHitboxOffset(true)
                     .SetIgnoreSlipJumpablePlatforms(true)
            );
             BlackShooter2Pistol.Hits[0].FireballEmitSfxName = "gen_00_compensated";

             Skill BlackSaber2AirSlash1 = new Skill {
                Id = BlackSaber2AirSlash1Id,
                   RecoveryFrames = SlowBladeAirHit1.StartupFrames+SlowBladeAirHit1.ActiveFrames+SlowBladeAirHit1.CooldownFrames,
                   RecoveryFramesOnBlock = SlowBladeAirHit1.StartupFrames+SlowBladeAirHit1.ActiveFrames+SlowBladeAirHit1.CooldownFrames,
                   RecoveryFramesOnHit = SlowBladeAirHit1.StartupFrames+SlowBladeAirHit1.ActiveFrames+SlowBladeAirHit1.CooldownFrames,
                   InvocationType = SkillInvocation.RisingEdge,
                   BoundChState = CharacterState.InAirAtk1
            }.AddHit(new BulletConfig(SlowBladeAirHit1).SetDamage(15));

             Skill BlackSaber2GroundSlash1 = new Skill {
                Id = BlackSaber2GroundSlash1Id,
                   RecoveryFrames = SlowBladeHit1.StartupFrames+SlowBladeHit1.ActiveFrames+SlowBladeHit1.CooldownFrames,
                   RecoveryFramesOnBlock = SlowBladeHit1.StartupFrames+SlowBladeHit1.ActiveFrames+SlowBladeHit1.CooldownFrames,
                   RecoveryFramesOnHit = SlowBladeHit1.StartupFrames+SlowBladeHit1.ActiveFrames+SlowBladeHit1.CooldownFrames,
                   InvocationType = SkillInvocation.RisingEdge,
                   BoundChState = CharacterState.Atk1
            }.AddHit(new BulletConfig(SlowBladeHit1).SetDamage(15));

             BulletConfig SlowButPowerfulBladeHit1 = new BulletConfig {
                StartupFrames = 50,
                              StartupInvincibleFrames = 5,
                              ActiveFrames = 10,
                              HitStunFrames = 56,
                              BlockStunFrames = 40,
                              CooldownFrames = 20,
                              Damage = 30,
                              PushbackVelX = 0.7f * BATTLE_DYNAMICS_FPS,
                              PushbackVelY = primitiveConsts.NoLockVel,
                              SelfLockVelX = 0,
                              SelfLockVelY = primitiveConsts.NoLockVel,
                              SelfLockVelYWhenFlying = primitiveConsts.NoLockVel,
                              HitboxOffsetX = 18f,
                              HitboxOffsetY = 17f,
                              HitboxHalfSizeX = 32f,
                              HitboxHalfSizeY = 20f,
                              AnimName = "MeleeSlash1",
                              HitAnimRdfCnt = 45,
                              VanishingAnimRdfCnt = 25,
                              BType = BulletType.Melee,
                              Hardness = 5,
                              GuardBreakerExtraHitCnt = 1,
                              ReflectFireballXIfNotHarder = true,
                              CharacterEmitSfxName = "SlashEmitSpd1",
                              HitSfxName="Melee_Hit2",
                              RemainsUponHit = true,
            };

            BulletConfig SlowButPowerfulBladeAirHit1 = new BulletConfig(SlowButPowerfulBladeHit1)
                .SetStartupFrames(30)
                .SetActiveFrames(8)
                .SetCooldownFrames(22)
                .SetCancellableFrames(0, 0)
                .SetRemainsUponHit(false)
                .SetMeleeHitSelfStunFrames(PbPrimitives.DEFAULT_MELEE_HIT_SELF_STUN_FRAMES)
                .SetSelfLockVel(primitiveConsts.NoLockVel, primitiveConsts.NoLockVel, primitiveConsts.NoLockVel);

             BulletConfig SlowButPowerfulBladeHit2 = new BulletConfig {
                StartupFrames = 25,
                              StartupInvincibleFrames = 5,
                              ActiveFrames = 5,
                              HitStunFrames = 30,
                              BlockStunFrames = 40,
                              CooldownFrames = 44,
                              Damage = 15,
                              PushbackVelX = 0.4f * BATTLE_DYNAMICS_FPS,
                              PushbackVelY = 3f * BATTLE_DYNAMICS_FPS,
                              SelfLockVelX = 0.1f * BATTLE_DYNAMICS_FPS,
                              SelfLockVelY = primitiveConsts.NoLockVel,
                              SelfLockVelYWhenFlying = primitiveConsts.NoLockVel,
                              HitboxOffsetX = 18f,
                              HitboxOffsetY = 17f,
                              HitboxHalfSizeX = 32f,
                              HitboxHalfSizeY = 20f,
                              AnimName = "MeleeSlash1",
                              HitAnimRdfCnt = 45,
                              VanishingAnimRdfCnt = 25,
                              BType = BulletType.Melee,
                              Hardness = 7,
                              GuardBreakerExtraHitCnt = 8,
                              ReflectFireballXIfNotHarder = true,
                              CharacterEmitSfxName = "SlashEmitSpd1",
                              HitSfxName="Melee_Hit2",
                              RemainsUponHit = true,
            };

             BulletConfig SlowButPowerfulBladeHit3 = new BulletConfig {
                StartupFrames = 35,
                              StartupInvincibleFrames = 5,
                              ActiveFrames = 10,
                              HitStunFrames = MAGIC_RDF_CNT_INFINITE,
                              BlowUp = true,
                              BlockStunFrames = 40,
                              CooldownFrames = 40,
                              Damage = 30,
                              PushbackVelX = 0,
                              PushbackVelY = primitiveConsts.NoLockVel,
                              SelfLockVelX = 0,
                              SelfLockVelY = primitiveConsts.NoLockVel,
                              SelfLockVelYWhenFlying = primitiveConsts.NoLockVel,
                              HitboxOffsetX = 38f,
                              HitboxOffsetY = 17f,
                              HitboxHalfSizeX = 32f,
                              HitboxHalfSizeY = 20f,
                              AnimName = "MeleeSlash1",
                              HitAnimRdfCnt = 45,
                              VanishingAnimRdfCnt = 25,
                              BType = BulletType.Melee,
                              Hardness = 10,
                              GuardBreakerExtraHitCnt = 20,
                              ReflectFireballXIfNotHarder = true,
                              CharacterEmitSfxName = "SlashEmitSpd1",
                              HitSfxName="Melee_Hit2",
                              RemainsUponHit = true,
            };

             Skill WolverineAirSlash1 = new Skill {
                Id = Wolverine1AirSlash1Id,
                   RecoveryFrames = SlowButPowerfulBladeAirHit1.StartupFrames+SlowButPowerfulBladeAirHit1.ActiveFrames+SlowButPowerfulBladeAirHit1.CooldownFrames,
                   RecoveryFramesOnBlock = SlowButPowerfulBladeAirHit1.StartupFrames+SlowButPowerfulBladeAirHit1.ActiveFrames+SlowButPowerfulBladeAirHit1.CooldownFrames,
                   RecoveryFramesOnHit = SlowButPowerfulBladeAirHit1.StartupFrames+SlowButPowerfulBladeAirHit1.ActiveFrames+SlowButPowerfulBladeAirHit1.CooldownFrames,
                   InvocationType = SkillInvocation.RisingEdge,
                   BoundChState = CharacterState.InAirAtk1
            }.AddHit(SlowButPowerfulBladeAirHit1);

             Skill WolverineGroundSlash1NoCombo = new Skill {
                Id = Wolverine1GroundSlash1NoComboId,
                   RecoveryFrames = SlowButPowerfulBladeHit1.StartupFrames+SlowButPowerfulBladeHit1.ActiveFrames+SlowButPowerfulBladeHit1.CooldownFrames,
                   RecoveryFramesOnBlock = SlowButPowerfulBladeHit1.StartupFrames+SlowButPowerfulBladeHit1.ActiveFrames+SlowButPowerfulBladeHit1.CooldownFrames,
                   RecoveryFramesOnHit = SlowButPowerfulBladeHit1.StartupFrames+SlowButPowerfulBladeHit1.ActiveFrames+SlowButPowerfulBladeHit1.CooldownFrames,
                   InvocationType = SkillInvocation.RisingEdge,
                   BoundChState = CharacterState.Atk1
            }.AddHit(SlowButPowerfulBladeHit1);

             Skill WolverineGroundSlash1 = new Skill {
                Id = Wolverine1GroundSlash1Id,
                   RecoveryFrames = SlowButPowerfulBladeHit1.StartupFrames+SlowButPowerfulBladeHit1.ActiveFrames+SlowButPowerfulBladeHit1.CooldownFrames,
                   RecoveryFramesOnBlock = SlowButPowerfulBladeHit1.StartupFrames+SlowButPowerfulBladeHit1.ActiveFrames+SlowButPowerfulBladeHit1.CooldownFrames,
                   RecoveryFramesOnHit = SlowButPowerfulBladeHit1.StartupFrames+SlowButPowerfulBladeHit1.ActiveFrames+SlowButPowerfulBladeHit1.CooldownFrames,
                   InvocationType = SkillInvocation.RisingEdge,
                   BoundChState = CharacterState.Atk1,
                   MpDelta = 100,
            }.AddHit(new BulletConfig(SlowButPowerfulBladeHit1)
                     .SetCancellableFrames(SlowButPowerfulBladeHit1.StartupFrames+SlowButPowerfulBladeHit1.ActiveFrames+4, SlowButPowerfulBladeHit1.StartupFrames+SlowButPowerfulBladeHit1.ActiveFrames+SlowButPowerfulBladeHit1.CooldownFrames+1)
                    .UpsertCancelTransit(EncodePatternForCancelTransit(primitiveConsts.PatternB, false, false, false, false, false), Wolverine1GroundSlash2Id)
            );

             Skill WolverineGroundSlash2 = new Skill {
                Id = Wolverine1GroundSlash2Id,
                   RecoveryFrames = SlowButPowerfulBladeHit2.StartupFrames+SlowButPowerfulBladeHit2.ActiveFrames+SlowButPowerfulBladeHit2.CooldownFrames,
                   RecoveryFramesOnBlock = SlowButPowerfulBladeHit2.StartupFrames+SlowButPowerfulBladeHit2.ActiveFrames+SlowButPowerfulBladeHit2.CooldownFrames,
                   RecoveryFramesOnHit = SlowButPowerfulBladeHit2.StartupFrames+SlowButPowerfulBladeHit2.ActiveFrames+SlowButPowerfulBladeHit2.CooldownFrames,
                   InvocationType = SkillInvocation.RisingEdge,
                   BoundChState = CharacterState.Atk2,
                   MpDelta = 150,
            }.AddHit(new BulletConfig(SlowButPowerfulBladeHit2)
                    .SetCancellableFrames(SlowButPowerfulBladeHit2.StartupFrames+SlowButPowerfulBladeHit2.ActiveFrames+4, SlowButPowerfulBladeHit2.StartupFrames+SlowButPowerfulBladeHit2.ActiveFrames+SlowButPowerfulBladeHit2.CooldownFrames+1)
                    .UpsertCancelTransit(EncodePatternForCancelTransit(primitiveConsts.PatternB, false, false, false, false, false), Wolverine1GroundSlash3Id)
            );

             Skill WolverineGroundSlash3 = new Skill {
                Id = Wolverine1GroundSlash3Id,
                   RecoveryFrames = SlowButPowerfulBladeHit3.StartupFrames+SlowButPowerfulBladeHit3.ActiveFrames+SlowButPowerfulBladeHit3.CooldownFrames,
                   RecoveryFramesOnBlock = SlowButPowerfulBladeHit3.StartupFrames+SlowButPowerfulBladeHit3.ActiveFrames+SlowButPowerfulBladeHit3.CooldownFrames,
                   RecoveryFramesOnHit = SlowButPowerfulBladeHit3.StartupFrames+SlowButPowerfulBladeHit3.ActiveFrames+SlowButPowerfulBladeHit3.CooldownFrames,
                   InvocationType = SkillInvocation.RisingEdge,
                   BoundChState = CharacterState.Atk3,
                   MpDelta = 150,
            }.AddHit(SlowButPowerfulBladeHit3);

             /*
             "Wolverine1Summon1Id" is a two-stage super attack.

             - hits[0] is an infinite-active, 0-damage melee "windup". It also RETREATS Wolverine1 by assigning a negative "SelfLockVelX" (facing-relative, see "BaseBattle::processDelayedBulletSelfVel").
               Its real purpose is to terminate on wall contact: "WallImpactMeleeCollision" truncates the attack in "BaseBattle::postStepSingleChdStateCorrection", and once Wolverine1's <active_skill_id, active_skill_hit> no longer matches the bullet's, the bullet is force-vanished and "MhType == FromPrevHitAnyway" spawns hits[1].
             - hits[1..3] are three "BulletType.Summon" carriers, one BlackSaber1 each. A carrier never collides: it takes the "BulletType::Summon" early-return of "BaseBattle::CalcSingleStep"'s post-physics job, which spawns the NPC of its "summonee_species_id" on its FIRST ACTIVE frame.

             [REMINDER] The stagger between the three carriers is a PURE per-bullet "StartupFrames" delay, the same idiom as
             "BlackShooter1RapidFire" staggers its 4 hits:
               - hits[1] carries "SimultaneousMultiHitCnt == 2", hence "BaseBattle::addNewCharacterBulletToNextFrame"
                 also creates hits[2] and hits[3] within the SAME RenderFrame (each hit's own nonzero count asks for
                 another one round the loop), and all three get their own "HitboxOffsetX";
               - each carrier then becomes "Active" -- i.e. spawns its NPC -- after ITS OWN "StartupFrames", so with
                 "startup_frames" 8/30/52 the three NPCs pop in exactly 22 rdf (== 366.67 ms) apart;
               - that same Active rdf is also where the carrier is tripped into "Vanishing" (see
                 "BaseBattle::CalcSingleStep"), hence its "Active" phase lasts exactly ONE rdf and "ActiveFrames" no
                 longer controls how long a swirl holds.
             All three carriers are "MultiHitType.None": the burst is created by "SimultaneousMultiHitCnt" and the stagger is
             each carrier's own "StartupFrames", i.e. there is NO "mh_type" chaining involved and the summon never depends
             on any predecessor's "ActiveFrames".
             [WARNING] hits[0] MUST keep "SimultaneousMultiHitCnt == 0", otherwise the carriers would also be created on the
             CAST frame instead of on the windup's wall-impact vanish.
             */
             BulletConfig WolverineSummonWindup = new BulletConfig {
                StartupFrames = 10,
                // Infinite startup invincibility covers the variable-length wall retreat; wall impact lowers it
                // to CooldownFrames.
                StartupInvincibleFrames = primitiveConsts.MagicRdfCntInfinite,
                              ActiveFrames = primitiveConsts.MagicRdfCntInfinite,
                              CooldownFrames = 10,
                              Damage = 0,
                              HitStunFrames = 0,
                              BlockStunFrames = 0,
                              PushbackVelX = primitiveConsts.NoLockVel,
                              PushbackVelY = primitiveConsts.NoLockVel,
                              SelfLockVelX = -2.5f * BATTLE_DYNAMICS_FPS,
                              SelfLockVelY = primitiveConsts.NoLockVel,
                              SelfLockVelYWhenFlying = primitiveConsts.NoLockVel,
                              /*
                              [REMINDER] This bullet exists ONLY as the "FromPrevHitAnyway" chain source: its real termination is the OWNER's skill ending (wall impact -> "CooldownFrames" -> state end), not a hit. "RemainsUponHit" below keeps that true even when the near-point hitbox overlaps a character on the retreat path.

                              The hitbox is a near-point placed exactly at Wolverine1's origin ("offset 0, 1x1 pre-PPU pixels", i.e. ~0.06x0.06 world units after "rectifyByPPU"), so that the player standing right next to him -- the AI only casts below 10% HP, i.e. in melee range -- is NOT inside it on the first active frame and the 0-damage melee registers no hit before the chain is due.
                              */
                              HitboxOffsetX = 0f,
                              HitboxOffsetY = 0f,
                              HitboxHalfSizeX = 1f,
                              HitboxHalfSizeY = 1f,
                              BType = BulletType.Melee,
                              MhType = MultiHitType.FromPrevHitAnyway,
                              Hardness = 999,
                              RemainsUponHit = true, /* The near-point hitbox still sweeps the whole retreat path, so any character (not just the player) that happens to be behind Wolverine1 would force-vanish the bullet and spawn the carriers mid-retreat; the windup is meant to end only when the owner's skill ends after the wall impact. */
                              WallImpactMeleeCollision = true,
                              GroundImpactMeleeCollision = false,
                              AllowsWalking = false,
                              DelaySelfVelToActive = true,
                              NoHitAnim = true,
                              VanishingAnimRdfCnt = 0,
             };

             BulletConfig WolverineSummonCarrier1 = new BulletConfig {
                StartupFrames = 8, // 1st BlackSaber pops in at (carrier creation rdf + 8 + 2), see the note above
                              ActiveFrames = 12,
                              CooldownFrames = 2,
                              Damage = 0,
                              BType = BulletType.Summon,
                              MhType = MultiHitType.None, // the stagger lives in "StartupFrames", NOT in a multi-hit chain
                              SimultaneousMultiHitCnt = 2, // also create "hits[2]" and "hits[3]" within this SAME RenderFrame
                              NoHitAnim = true,
                              VanishingAnimRdfCnt = 12,
                              AnimName = "SummonCarrier",
                              HitboxOffsetX = Wolverine1SummonOffsetX1,
                              HitboxOffsetY = Wolverine1SummonOffsetY,
                              HitboxHalfSizeX = 0f,
                              HitboxHalfSizeY = 0f,
             };
             WolverineSummonCarrier1.SummoneeSpeciesId = SPECIES_BLACKSABER1;

             BulletConfig WolverineSummonCarrier2 = new BulletConfig {
                StartupFrames = 30, // 22 rdf after the 1st
                              ActiveFrames = 12,
                              CooldownFrames = 2,
                              Damage = 0,
                              BType = BulletType.Summon,
                              MhType = MultiHitType.None,
                              SimultaneousMultiHitCnt = 1, // also create "hits[3]" within this SAME RenderFrame
                              EmissionInduced = true,
                              NoHitAnim = true,
                              VanishingAnimRdfCnt = 12,
                              AnimName = "SummonCarrier",
                              HitboxOffsetX = Wolverine1SummonOffsetX2,
                              HitboxOffsetY = Wolverine1SummonOffsetY,
                              HitboxHalfSizeX = 0f,
                              HitboxHalfSizeY = 0f,
             };
             WolverineSummonCarrier2.SummoneeSpeciesId = SPECIES_BLACKSABER1;

             BulletConfig WolverineSummonCarrier3 = new BulletConfig {
                StartupFrames = 52, // 22 rdf after the 2nd
                              ActiveFrames = 12, // [REMINDER] Not the swirl's hold time any more, see the note above
                              CooldownFrames = 2,
                              Damage = 0,
                              BType = BulletType.Summon,
                              MhType = MultiHitType.None,
                              SimultaneousMultiHitCnt = 0, // last carrier, nothing left to create
                              EmissionInduced = true,
                              NoHitAnim = true,
                              VanishingAnimRdfCnt = 12,
                              AnimName = "SummonCarrier",
                              HitboxOffsetX = Wolverine1SummonOffsetX3,
                              HitboxOffsetY = Wolverine1SummonOffsetY,
                              HitboxHalfSizeX = 0f,
                              HitboxHalfSizeY = 0f,
             };
             WolverineSummonCarrier3.SummoneeSpeciesId = SPECIES_BLACKSABER1;

             Skill WolverineSummon1 = new Skill {
                Id = Wolverine1Summon1Id,
                   RecoveryFrames = WolverineSummonWindup.StartupFrames+WolverineSummonWindup.ActiveFrames+WolverineSummonWindup.CooldownFrames,
                   RecoveryFramesOnBlock = WolverineSummonWindup.StartupFrames+WolverineSummonWindup.ActiveFrames+WolverineSummonWindup.CooldownFrames,
                   RecoveryFramesOnHit = WolverineSummonWindup.StartupFrames+WolverineSummonWindup.ActiveFrames+WolverineSummonWindup.CooldownFrames,
                   InvocationType = SkillInvocation.RisingEdge,
                   BoundChState = CharacterState.Atk4,
                   SuperAtkGaugeDelta = 1,
             }.AddHit(WolverineSummonWindup).AddHit(WolverineSummonCarrier1).AddHit(WolverineSummonCarrier2).AddHit(WolverineSummonCarrier3);

             Skill RedRidinghoodGroundPistol1 = new Skill {
                Id = RedRidinghoodGroundPistol1Id,
                   RecoveryFrames = 60,
                   RecoveryFramesOnBlock = 60,
                   RecoveryFramesOnHit = 60,
                   InvocationType = SkillInvocation.RisingEdge,
                   BoundChState = CharacterState.Atk1,
                   // [RedRidinghood] Every pistol shot spends 1 quota of her "Atk1Magazine" (badge "Pistol", quota 15, refilled
                   // after "FramesToRecover" = 25 rdf), the same way as "HunterPistol*"/"BlackShooter2Cannon". The decrement in
                   // "BaseBattle::verifyAndApplySkill" needs BOTH "atk1_uses_magazine()" and "0 < atk1_magazine_delta()"; the
                   // character flag was already on while the delta was left at 0, hence the quota never depleted.
                   Atk1MagazineDelta = 1,
            }.AddHit(
                    new BulletConfig(BasicPistolBulletAir)
                    .SetHitboxOffsets(16f, RedRidinghoodPistolOffsetY)
                    .SetStartupFrames(25)
                    .SetCooldownFrames(35)
                    .SetHitboxHalfSizes(8f, 8f)
                    .SetDamage(15)
                    .SetAnimName("PistolBullet3")
                    .SetSelfLockVel(0f, primitiveConsts.NoLockVel, 0)
                    .SetPushbacks(2.0f * BATTLE_DYNAMICS_FPS, primitiveConsts.NoLockVel)
                    .SetCancellableFrames(40, 60)
                    .SetAirLinearDamping(6.0f)
                    .UpsertCancelTransit(EncodePatternForCancelTransit(primitiveConsts.PatternB, false, false, false, false, false), RedRidinghoodGroundPistol2Id)
            );

             Skill RedRidinghoodGroundPistol2 = new Skill {
                Id = RedRidinghoodGroundPistol2Id,
                   RecoveryFrames = 76,
                   RecoveryFramesOnBlock = 76,
                   RecoveryFramesOnHit = 76,
                   InvocationType = SkillInvocation.RisingEdge,
                   BoundChState = CharacterState.Atk2,
                   Atk1MagazineDelta = 1,
            }.AddHit(
                    new BulletConfig(BasicPistolBulletAir)
                    .SetHitboxOffsets(16f, RedRidinghoodPistolOffsetY)
                    .SetStartupFrames(30)
                    .SetCooldownFrames(46)
                    .SetHitboxHalfSizes(8f, 8f)
                    .SetDamage(15)
                    .SetAnimName("PistolBullet3")
                    .SetSelfLockVel(0f, primitiveConsts.NoLockVel, 0)
                    .SetPushbacks(0f * BATTLE_DYNAMICS_FPS, 8f * BATTLE_DYNAMICS_FPS)
                    .SetCancellableFrames(40, 76)
                    .SetAirLinearDamping(-1.0f)
                    .UpsertCancelTransit(EncodePatternForCancelTransit(primitiveConsts.PatternB, false, false, false, false, false), RedRidinghoodGroundPistol3Id)
                    );

             Skill RedRidinghoodGroundPistol3 = new Skill {
                Id = RedRidinghoodGroundPistol3Id,
                   RecoveryFrames = 123,
                   RecoveryFramesOnBlock = 123,
                   RecoveryFramesOnHit = 123,
                   InvocationType = SkillInvocation.RisingEdge,
                   BoundChState = CharacterState.Atk3,
                   Atk1MagazineDelta = 1,
            }.AddHit(
                    new BulletConfig(BasicPistolBulletAir) 
                    .SetHitboxOffsets(16f, RedRidinghoodPistolOffsetY)
                    .SetStartupFrames(79)
                    .SetCooldownFrames(44)
                    .SetHitboxHalfSizes(8f, 8f)
                    .SetDamage(25)
                    .SetAnimName("PistolBullet4")
                    .SetSelfLockVel(0f, primitiveConsts.NoLockVel, 0)
                    .SetPushbacks(3f * BATTLE_DYNAMICS_FPS, 8f * BATTLE_DYNAMICS_FPS)
            );

             // [Policeman1] Atk1 cloned from RedRidinghoodGroundPistol1 (same wind-up and recovery), but with
             // 2x bullet speed, no air damping (0 => isAirLinearDampingApplicable is false, so the round keeps
             // its speed until it hits/vanishes), and damage tuned down to 1 for the ally. Deliberately
             // without "UpsertCancelTransit": pressing Atk1 again cannot chain into Atk2/Atk3, so the ally's
             // pistol is a single committed shot.
             Skill Policeman1Pistol1 = new Skill {
                Id = Policeman1Pistol1Id,
                   RecoveryFrames = 60,
                   RecoveryFramesOnBlock = 60,
                   RecoveryFramesOnHit = 60,
                   InvocationType = SkillInvocation.RisingEdge,
                   BoundChState = CharacterState.Atk1,
                   Atk1MagazineDelta = 1,
            }.AddHit(
                    new BulletConfig(BasicPistolBulletAir) {
                        Speed = BasicPistolBulletAir.Speed * 2f
                    }
                    .SetHitboxOffsets(16f, RedRidinghoodPistolOffsetY)
                    .SetStartupFrames(25)
                    .SetCooldownFrames(35)
                    .SetHitboxHalfSizes(8f, 8f)
                    .SetDamage(1)
                    .SetAnimName("PistolBullet3")
                    .SetSelfLockVel(0f, primitiveConsts.NoLockVel, 0)
                    .SetPushbacks(2.0f * BATTLE_DYNAMICS_FPS, primitiveConsts.NoLockVel)
                    .SetCancellableFrames(40, 60)
                    .SetAirLinearDamping(0.0f)
            );

            BulletConfig TerrainSpikeHit = new BulletConfig {
                  StartupFrames = 1,
                  ActiveFrames = primitiveConsts.MagicRdfCntInfinite,
                  HitStunFrames = 18,
                  BlockStunFrames = 18,
                  Damage = 8,
                  PushbackVelX = primitiveConsts.NoLockVel,
                  PushbackVelY = primitiveConsts.NoLockVel,
                  AnimName = "MeleeSlash1",
                  HitAnimRdfCnt = 45,
                  VanishingAnimRdfCnt = 25,
                  BType = BulletType.TerrainMelee,
                  Hardness = 100,
                  GuardBreakerExtraHitCnt = 100,
                  CharacterEmitSfxName = "SlashEmitSpd1",
                  HitSfxName="Melee_Hit2",
                  RemainsUponHit = true,
            };

            Skill TerrainSpike = new Skill {
                Id = TerrainSpikeId,
                   InvocationType = SkillInvocation.HighLevel,
                // Other field values don't matter
            }.AddHit(TerrainSpikeHit);

            BulletConfig DefaultAirJumpVfx = new BulletConfig {
                  AnimName = "AirJumpRipple",
                  HitAnimRdfCnt = 45,
                  VanishingAnimRdfCnt = 25,
                  BType = BulletType.MagicalFireball,
            };

            Skill DefaultAirJump = new Skill {
                Id = DefaultAirJumpSkillId,
                   InvocationType = SkillInvocation.HighLevel,
                // Other field values don't matter
            }.AddHit(DefaultAirJumpVfx);

            /*
            [DEMO] "HopperMissileDemo" -- the authoring sample of a "hopper_missile" homing projectile.

            ENGINE BEHAVIOR (see "BaseBattle::addNewCharacterBulletToNextFrame" & "BaseBattle::stepHopperMissileHoming"):

            1. Upon firing, the bullet inherits "CharacterDownsync.locking_on_ud" into "Bullet.target_ud".

            2. While "Bullet.target_ud" is non-empty, the bullet KEEPS its linear velocity MAGNITUDE while rotating its heading -- and the velocity direction along with it, i.e. it actually curves -- toward "target_ud" at "MissileAngularSpeed" rad/s, stopping once its heading points at the target within "cAngleEps" (see "CppOnlyConsts.h"). Its local +X axis always stays aligned with the velocity.

            3. The "MissileVision*" fields make it VISION-GUIDED. The tapered-cylinder volume below lives in the bullet's LOCAL frame (local +X axis == the instantaneous heading, the tip offset by "MissileVisionOffsetX/Y", extending +/- "MissileVisionHalfHeight" along that axis with "MissileVisionTopRadius"/"MissileVisionBottomRadius" as the radii), and is queried by the very same Jolt narrow phase "CollideShape" plus the line-of-sight "CastRay" that "BaseNpcReaction" uses for an NPC's vision.
               - "target_ud" is DROPPED as soon as it escapes that volume, and a new target is searched once per "(MissileSearchIntervalPow2Minus1 + 1)" render frames (the same "&" trick as "CharacterConfig.VisionSearchIntervalPow2Minus1", i.e. the value is "2^k - 1").
               - A candidate must be a living character of a DIFFERENT "bullet_team_id" without "frames_invincible".
               - Leaving "MissileVisionHalfHeight"/"MissileVisionTopRadius"/"MissileVisionBottomRadius" unset turns vision OFF, and the bullet then just traces its emission-time "target_ud" until its active frames end.

            UNITS: like every other "BulletConfig" of this file, distances are CANVAS PIXELS ("PbSkillsOverride.rectifyByPPU" converts them to world units on the Unity side); "MissileAngularSpeed" is in rad/s and is NOT a length.

            [WARNING] This skill is deliberately NOT referenced by any "CharacterConfig.init_skill_transit" nor by any "BulletConfig.cancel_transit", i.e. no character can fire it until someone wires it up -- it exists as an authoring sample, and "FrontendTest/TestCase48/49/50" drive "hits[0]" (vision-guided) and "hits[1]" (lock-only, no vision) directly through a pre-populated "RenderFrame".
            */
            BulletConfig HopperMissileDemoHit1 = new BulletConfig(BasicPistolBulletAir) {
                StartupFrames = 6,
                ActiveFrames = 300, // long enough to fly the whole arc of "FrontendTest/TestCase48"
                CooldownFrames = 30,
                Damage = 10,
                Speed = 6.0f * BATTLE_DYNAMICS_FPS,
                // [REMINDER] "MagicalFireball" is a KINEMATIC sensor, i.e. its trajectory is fully determined by "Bullet.vel_*" -- exactly what a homing missile wants.
                BType = BulletType.MagicalFireball,
                RenderRotationAlongVelocity = true,
                HopperMissile = true,
                MissileAngularSpeed = 2.0f, // rad/s, i.e. 180 degrees in ~1.57 s
                MissileSearchIntervalPow2Minus1 = (1u << 5) - 1, // re-search once per 32 rdf
                MissileVisionOffsetX = 16f,
                MissileVisionOffsetY = 0f,
                MissileVisionHalfHeight = 500f,
                MissileVisionTopRadius = 380f,
                MissileVisionBottomRadius = 380f,
            };

            // The lock-only variant: no vision at all, i.e. it traces whatever "target_ud" it inherited upon firing until its active frames end (see point 3 above).
            BulletConfig HopperMissileDemoHit2 = new BulletConfig(HopperMissileDemoHit1);
            HopperMissileDemoHit2.ClearMissileVisionOffsetX();
            HopperMissileDemoHit2.ClearMissileVisionOffsetY();
            HopperMissileDemoHit2.ClearMissileVisionHalfHeight();
            HopperMissileDemoHit2.ClearMissileVisionTopRadius();
            HopperMissileDemoHit2.ClearMissileVisionBottomRadius();

            Skill HopperMissileDemo = new Skill {
                Id = HopperMissileDemoId,
                RecoveryFrames = 30,
                RecoveryFramesOnBlock = 30,
                RecoveryFramesOnHit = 30,
                InvocationType = SkillInvocation.RisingEdge,
                BoundChState = CharacterState.Atk1,
            }
            .AddHit(HopperMissileDemoHit1)
            .AddHit(HopperMissileDemoHit2);

            /*
            [ThunderBolt] Acrobat1's Atk1 (PatternB) three-hit thunder super, ported from the BrightWitch pickable
            super "ThunderBolt" in DelayNoMoreUnity:
            - hits[0] is a non-colliding, invisible Melee seeker whose bullet vision ("FromVisionSeekOrDefault") picks
              the opponent closest to its vision rectangle once and locks that point (or a point above the caster when
              none is in vision). The client renders no seeker bullet or startup orb. On its first Active frame it
              silently retires and emits hits[1] from that locked point.
            - hits[1] is a stationary MagicalFireball whose hitbox grows from zero height; it emits hits[2]
              ("FromPrevHitActual") only when it actually hits a character or a harder bullet.
            - hits[2] is a straight-line hopping missile: on every Hit (the main ThunderBolt hit and each of its own
              hits) it selects the closest different eligible opponent in its 300x300 bullet-vision rectangle
              ("HopperMissile" + rectangular bullet vision), always excluding the victim just struck, and flies
              straight at it. No different victim means no Hopper is created on the initial Hit; after a later Hit it
              vanishes instead of re-hitting that victim. It has no in-flight steering or periodic re-search. The
              client keeps the Hopper invisible during Startup/Vanishing and only shows it once it is Active or
              resolving a Hit.
            All lengths are canvas pixels before "PbSkillsOverride.rectifyByPPU"; "MissileAngularSpeed" is rad/s.
            */
            BuffConfig ThunderBoltLongParalyzer = new BuffConfig {
                SpeciesId = 7,
                StockType = BuffStockType.Timed,
                Stock = 480,
                XformChSpeciesId = primitiveConsts.ChSpecies.None,
            }.AddAssociatedDebuff(primitiveConsts.DebuffSpecies.LongParalyzed);

            BulletConfig ThunderBoltStarterHit = new BulletConfig {
                StartupFrames = 30,
                StartupInvincibleFrames = 40,
                ActiveFrames = 30,
                CooldownFrames = 27,
                PushbackVelX = primitiveConsts.NoLockVel,
                PushbackVelY = primitiveConsts.NoLockVel,
                SelfLockVelX = primitiveConsts.NoLockVel,
                SelfLockVelY = primitiveConsts.NoLockVel,
                SelfLockVelYWhenFlying = primitiveConsts.NoLockVel,
                Speed = 0f,
                HitboxOffsetX = 60f,
                HitboxOffsetY = 8f,
                HitboxHalfSizeX = 1f,
                HitboxHalfSizeY = 1f,
                BType = BulletType.Melee,
                VisionOffsetX = 0f,
                VisionOffsetY = 0f,
                VisionSizeX = 120f,
                VisionSizeY = 32f,
                MhType = MultiHitType.FromVisionSeekOrDefault,
                MhNotTriggerOnHarderBulletHit = true,
                // Kept as the client's startup-anchor lookup key; the seeker itself is never rendered.
                AnimName = "ThunderBoltStriker",
                CharacterEmitSfxName = "SlashEmitSpd1",
                HitSfxName = "Melee_Explosion1",
                HitAnimRdfCnt = 45,
                VanishingAnimRdfCnt = 25,
            };

            BulletConfig ThunderBoltStrikerHit = new BulletConfig {
                StartupFrames = 120,
                StartupInvincibleFrames = 40,
                ActiveFrames = 30,
                CooldownFrames = 27,
                HitStunFrames = 60,
                HitInvincibleFrames = 6,
                BlockStunFrames = 2,
                Damage = 40,
                PushbackVelX = 0f,
                PushbackVelY = 0f,
                SelfLockVelX = primitiveConsts.NoLockVel,
                SelfLockVelY = primitiveConsts.NoLockVel,
                SelfLockVelYWhenFlying = primitiveConsts.NoLockVel,
                HitboxOffsetX = 0f,
                HitboxOffsetY = 8f,
                HitboxHalfSizeX = 18f,
                HitboxHalfSizeY = 0f,
                HitboxSizeIncY = 0.1f,
                Speed = 0f,
                Hardness = 10,
                DelaySelfVelToActive = true,
                BType = BulletType.MagicalFireball,
                MhType = MultiHitType.FromPrevHitActual,
                ElementalAttrs = 4,
                BuffConfig = ThunderBoltLongParalyzer,
                // Tags in "ThunderBoltStriker": StartUp is the looping 0.249 s seek orb, Active the Fireball27 pillar,
                // Hit the Explosion26 burst (0.348 s -> 25 rdf cap). The 120-rdf startup repeats the StartUp clip.
                AnimName = "ThunderBoltStriker",
                HitAnimRdfCnt = 25,
                // The Vanishing tag mirrors Active; inheriting the Active frame index lets the full pillar finish.
                VanishingInheritsFramesInBlState = true,
                VanishingAnimRdfCnt = 56,
            };

            BulletConfig ThunderBoltHopperHit = new BulletConfig {
                StartupFrames = 12,
                ActiveFrames = 120,
                CooldownFrames = 27,
                HitStunFrames = 45,
                HitInvincibleFrames = 6,
                BlockStunFrames = 2,
                Damage = 12,
                PushbackVelX = primitiveConsts.NoLockVel,
                PushbackVelY = primitiveConsts.NoLockVel,
                SelfLockVelX = primitiveConsts.NoLockVel,
                SelfLockVelY = primitiveConsts.NoLockVel,
                SelfLockVelYWhenFlying = primitiveConsts.NoLockVel,
                HitboxOffsetX = 0f,
                HitboxOffsetY = 0f,
                HitboxHalfSizeX = 8f,
                HitboxHalfSizeY = 8f,
                Speed = 5f * BATTLE_DYNAMICS_FPS,
                Hardness = 5,
                BType = BulletType.MagicalFireball,
                MhType = MultiHitType.None,
                HopperMissile = true,
                RemainsUponHit = true,
                RepeatQuota = 9,
                // No MissileAngularSpeed: ThunderBolt's Hopper flies straight between hits (the tower/cannon tracking
                // missile is the variant with a positive value). It also has no periodic in-flight vision search.
                RenderRotationAlongVelocity = true,
                BeamRendering = true,
                BeamVisualSizeY = 11f,
                VisionOffsetX = 0f,
                VisionOffsetY = 0f,
                VisionSizeX = 300f,
                VisionSizeY = 300f,
                ElementalAttrs = 4,
                BuffConfig = ThunderBoltLongParalyzer,
                MhNotTriggerOnHardPushbackHit = true,
                // Reference: Fireball26 with the HoppingBolt active overlay; Explosion26 provides the hit-feedback burst (0.348 s -> 25 rdf cap).
                AnimName = "ThunderBoltHopper",
                HitAnimRdfCnt = 25,
                VanishingAnimRdfCnt = 25,
            };

            Skill ThunderBolt = new Skill {
                Id = ThunderBoltId,
                MpDelta = 260,
                RecoveryFrames = 75,
                RecoveryFramesOnBlock = 75,
                RecoveryFramesOnHit = 75,
                InvocationType = SkillInvocation.RisingEdge,
                BoundChState = CharacterState.Atk1,
            }
            .AddHit(ThunderBoltStarterHit)
            .AddHit(ThunderBoltStrikerHit)
            .AddHit(ThunderBoltHopperHit);

            /*
            [DEMONFIRESLIME] Ground attacks; the old Smash1/Atk2 entry was removed.
            Atk1 = arm cleave, Atk3 = fire breath projectile, Atk4 = lobbed fire bomb.
            The final numbers are tuned in "PbSkillsOverride" on both client and server.
            */
            BulletConfig DemonFireSlimeCleaveHit1 = new BulletConfig(SlowButPowerfulBladeHit2) {
                StartupFrames = 22,
                StartupInvincibleFrames = 0,
                ActiveFrames = 10,
                HitStunFrames = 26,
                BlockStunFrames = 20,
                CooldownFrames = 18,
                Damage = 16,
                PushbackVelX = 0.6f * BATTLE_DYNAMICS_FPS,
                PushbackVelY = 2.0f * BATTLE_DYNAMICS_FPS,
                SelfLockVelX = 1.5f * BATTLE_DYNAMICS_FPS,
                SelfLockVelY = primitiveConsts.NoLockVel,
                SelfLockVelYWhenFlying = primitiveConsts.NoLockVel,
                HitboxOffsetX = 34f,
                HitboxOffsetY = 36f,
                HitboxHalfSizeX = 34f,
                HitboxHalfSizeY = 26f,
                AnimName = "MeleeSlash2",
                CharacterEmitSfxName = "SlowClawWhoosh1",
                HitSfxName = "SlashHit1",
                HitAnimRdfCnt = 45,
                VanishingAnimRdfCnt = 25,
                BType = BulletType.Melee,
                Hardness = 10,
                GuardBreakerExtraHitCnt = 10,
                ReflectFireballXIfNotHarder = true,
                RemainsUponHit = true,
            };

            Skill DemonFireSlimeCleave1 = new Skill {
                Id = DemonFireSlimeCleave1Id,
                RecoveryFrames = 90,
                RecoveryFramesOnBlock = 90,
                RecoveryFramesOnHit = 90,
                InvocationType = SkillInvocation.RisingEdge,
                BoundChState = CharacterState.Atk1,
            }.AddHit(DemonFireSlimeCleaveHit1
                .SetCancellableFrames(34, 91)
                .SetDelaySelfVelToActive(true));

            BulletConfig DemonFireSlimeFireBreathHit1 = new BulletConfig(BasicChargedPistolBulletAir) {
                StartupFrames = 26,
                ActiveFrames = 90,
                HitStunFrames = 14,
                BlockStunFrames = 8,
                CooldownFrames = 14,
                Damage = 10,
                PushbackVelX = 2.0f * BATTLE_DYNAMICS_FPS,
                PushbackVelY = 2.0f * BATTLE_DYNAMICS_FPS,
                HitboxOffsetX = 40f,
                HitboxOffsetY = 44f,
                HitboxHalfSizeX = 8f,
                HitboxHalfSizeY = 8f,
                AnimName = "PistolBullet3",
                Speed = 9.0f * BATTLE_DYNAMICS_FPS,
                Hardness = 5,
                HitAnimRdfCnt = 35,
                VanishingAnimRdfCnt = 25,
                FireballEmitSfxName = "ChargedPistolEmit",
                HitSfxName = "Piercing",
                HitOnRockSfxName = "Vanishing8",
                GuardBreakerExtraHitCnt = 6,
                BlowUp = false,
            };

            Skill DemonFireSlimeFireBreath1 = new Skill {
                Id = DemonFireSlimeFireBreath1Id,
                RecoveryFrames = 126,
                RecoveryFramesOnBlock = 126,
                RecoveryFramesOnHit = 126,
                InvocationType = SkillInvocation.RisingEdge,
                BoundChState = CharacterState.Atk3,
            }.AddHit(DemonFireSlimeFireBreathHit1
                .SetCancellableFrames(44, 127)
                .UpsertCancelTransit(EncodePatternForCancelTransit(primitiveConsts.PatternB, false, false, false, false, false), DemonFireSlimeCastSpell1Id)
                .UpsertCancelTransit(EncodePatternForCancelTransit(primitiveConsts.PatternB, false, false, false, false, true), DemonFireSlimeCastSpell1Id));

            BulletConfig DemonFireSlimeCastSpellHit1 = new BulletConfig(BasicTimedBombHit1) {
                StartupFrames = 18,
                ActiveFrames = 90,
                CooldownFrames = 18,
                Damage = 8,
                HitboxOffsetX = 34f,
                HitboxOffsetY = 38f,
                HitboxHalfSizeX = 7f,
                HitboxHalfSizeY = 7f,
                Speed = 7.0f * BATTLE_DYNAMICS_FPS,
                GravityFactor = 0.5f,
                FireballEmitSfxName = "PistolEmit",
                HitSfxName = "Piercing",
                NoHitAnim = true,
            };

            BulletConfig DemonFireSlimeCastSpellHit2 = new BulletConfig(BasicTimedBombHit2) {
                StartupFrames = 22,
                ActiveFrames = 10,
                CooldownFrames = 14,
                Damage = 24,
                HitStunFrames = 32,
                BlockStunFrames = 24,
                PushbackVelX = 2.5f * BATTLE_DYNAMICS_FPS,
                PushbackVelY = 4.0f * BATTLE_DYNAMICS_FPS,
                HitboxHalfSizeX = 26f,
                HitboxHalfSizeY = 26f,
                BlowUp = false,
                HitSfxName = "Piercing",
            };

            Skill DemonFireSlimeCastSpell1 = new Skill {
                Id = DemonFireSlimeCastSpell1Id,
                RecoveryFrames = 48,
                RecoveryFramesOnBlock = 48,
                RecoveryFramesOnHit = 48,
                InvocationType = SkillInvocation.RisingEdge,
                BoundChState = CharacterState.Atk4,
            }.AddHit(DemonFireSlimeCastSpellHit1).AddHit(DemonFireSlimeCastSpellHit2);

            /*
            [Commented out 2027-01-02 per request — new skills from the character/bullet backlog session.]
            // [CB-06] Auto two-stage melee lash (Succubus two-crack pattern, no legacy cancel-transit).
            // Hit 0 hit-confirms immediately; a whiff spawns the follow-up at the end of Active.
            BulletConfig AutoTwoStageMeleeLashHit1 = new BulletConfig {
                StartupFrames = 5,
                              StartupInvincibleFrames = 3,
                              ActiveFrames = 12,
                              HitStunFrames = 18,
                              BlockStunFrames = 8,
                              CooldownFrames = 30,
                              Damage = 10,
                              PushbackVelX = 0.3f * BATTLE_DYNAMICS_FPS,
                              PushbackVelY = primitiveConsts.NoLockVel,
                              SelfLockVelX = 0,
                              SelfLockVelY = primitiveConsts.NoLockVel,
                              SelfLockVelYWhenFlying = primitiveConsts.NoLockVel,
                              HitboxOffsetX = 11f,
                              HitboxOffsetY = 17f,
                              HitboxHalfSizeX = 12f,
                              HitboxHalfSizeY = 17f,
                              CancellableStFrame = 10,
                              CancellableEdFrame = 21,
                              AnimName = "MeleeSlash1",
                              HitAnimRdfCnt = 45,
                              VanishingAnimRdfCnt = 25,
                              BType = BulletType.Melee,
                              Hardness = 5,
                              GuardBreakerExtraHitCnt = 1,
                              ReflectFireballXIfNotHarder = true,
                              CharacterEmitSfxName = "SlashEmitSpd1",
                              HitSfxName = "Melee_Hit2",
                              MhType = MultiHitType.FromPrevHitActualOrActiveTimeUp,
                              RemainsUponHit = false,
            };

            BulletConfig AutoTwoStageMeleeLashHit2 = new BulletConfig {
                StartupFrames = 6,
                              ActiveFrames = 10,
                              HitStunFrames = 20,
                              BlockStunFrames = 8,
                              CooldownFrames = 8,
                              Damage = 8,
                              PushbackVelX = 0.5f * BATTLE_DYNAMICS_FPS,
                              PushbackVelY = primitiveConsts.NoLockVel,
                              SelfLockVelX = 0.1f * BATTLE_DYNAMICS_FPS,
                              SelfLockVelY = primitiveConsts.NoLockVel,
                              SelfLockVelYWhenFlying = primitiveConsts.NoLockVel,
                              HitboxOffsetX = 12f,
                              HitboxOffsetY = 17f,
                              HitboxHalfSizeX = 13f,
                              HitboxHalfSizeY = 18f,
                              AnimName = "MeleeSlash1",
                              HitAnimRdfCnt = 45,
                              VanishingAnimRdfCnt = 25,
                              BType = BulletType.Melee,
                              Hardness = 6,
                              GuardBreakerExtraHitCnt = 1,
                              ReflectFireballXIfNotHarder = true,
                              CharacterEmitSfxName = "SlashEmitSpd2",
                              HitSfxName = "Melee_Hit2",
                              MhType = MultiHitType.None,
                              RemainsUponHit = true,
            };

            Skill AutoTwoStageMeleeLash = new Skill {
                Id = AutoTwoStageMeleeLashId,
                RecoveryFrames = AutoTwoStageMeleeLashHit1.StartupFrames + AutoTwoStageMeleeLashHit1.CooldownFrames,
                RecoveryFramesOnBlock = AutoTwoStageMeleeLashHit1.StartupFrames + AutoTwoStageMeleeLashHit1.CooldownFrames,
                RecoveryFramesOnHit = AutoTwoStageMeleeLashHit1.StartupFrames + AutoTwoStageMeleeLashHit1.CooldownFrames,
                MpDelta = 100,
                InvocationType = SkillInvocation.RisingEdge,
                BoundChState = CharacterState.Atk1,
            }.AddHit(AutoTwoStageMeleeLashHit1).AddHit(AutoTwoStageMeleeLashHit2);

            // [CB-07] Contact-fused bouncing bomb. Reuse the timed-bomb throw/bounce physics and the
            // explosion child, but detonate ONLY on character/harder-bullet contact (FromPrevHitAnyway):
            // terrain contact bounces and never self-detonates, and the long ActiveFrames means no
            // timeout spawn.
            BulletConfig ContactFusedBombHit1 = new BulletConfig(BasicTimedBombHit1)
                .SetAnimName("GoblinBomb")
                .SetMhType(MultiHitType.FromPrevHitAnyway);

            BulletConfig ContactFusedBombHit2 = new BulletConfig(BasicTimedBombHit2);

            Skill ContactFusedBomb = new Skill {
                Id = ContactFusedBombId,
                RecoveryFrames = ContactFusedBombHit1.StartupFrames + ContactFusedBombHit1.CooldownFrames,
                RecoveryFramesOnBlock = ContactFusedBombHit1.StartupFrames + ContactFusedBombHit1.CooldownFrames,
                RecoveryFramesOnHit = ContactFusedBombHit1.StartupFrames + ContactFusedBombHit1.CooldownFrames,
                MpDelta = 220,
                InvocationType = SkillInvocation.RisingEdge,
                BoundChState = CharacterState.Atk1,
            }.AddHit(ContactFusedBombHit1).AddHit(ContactFusedBombHit2);

            // [CB-08] Ballistic arrow: hard cartridge lobbed on a 22.5-degree upward arc that falls
            // under gravity and rotates to follow its velocity along the parabola.
            BulletConfig BallisticArrowHit1 = new BulletConfig {
                StartupFrames = 6,
                              ActiveFrames = 240,
                              HitStunFrames = 12,
                              BlockStunFrames = 7,
                              CooldownFrames = 11,
                              Damage = 12,
                              PushbackVelX = primitiveConsts.NoLockVel,
                              PushbackVelY = primitiveConsts.NoLockVel,
                              SelfLockVelX = primitiveConsts.NoLockVel,
                              SelfLockVelY = primitiveConsts.NoLockVel,
                              SelfLockVelYWhenFlying = primitiveConsts.NoLockVel,
                              HitboxOffsetX = 16f,
                              HitboxOffsetY = 0f,
                              HitboxHalfSizeX = 2,
                              HitboxHalfSizeY = 2,
                              AnimName = "BoltHead",
                              Speed = 11.0f * BATTLE_DYNAMICS_FPS,
                              Hardness = 5,
                              HitAnimRdfCnt = 45,
                              VanishingAnimRdfCnt = 25,
                              BType = BulletType.MechanicalCartridge,
                              FireballEmitSfxName = "PistolEmit",
                              HitSfxName = "Piercing",
                              HitOnRockSfxName = "Vanishing7",
                              MhType = MultiHitType.None,
                              RenderRotationAlongVelocity = true,
                              GravityFactor = 0.55f,
                              AirLinearDamping = 0.2f,
                              InitQ = new PbQuat {
                                  X = cTurn22_5DegsWrtZAxis.X,
                                  Y = cTurn22_5DegsWrtZAxis.Y,
                                  Z = cTurn22_5DegsWrtZAxis.Z,
                                  W = cTurn22_5DegsWrtZAxis.W,
                              },
            };

            Skill BallisticArrow = new Skill {
                Id = BallisticArrowId,
                RecoveryFrames = BallisticArrowHit1.StartupFrames + BallisticArrowHit1.CooldownFrames,
                RecoveryFramesOnBlock = BallisticArrowHit1.StartupFrames + BallisticArrowHit1.CooldownFrames,
                RecoveryFramesOnHit = BallisticArrowHit1.StartupFrames + BallisticArrowHit1.CooldownFrames,
                MpDelta = 120,
                InvocationType = SkillInvocation.RisingEdge,
                BoundChState = CharacterState.Atk1,
            }.AddHit(BallisticArrowHit1);

            // [CB-09] Impact-fan arrow: the arrow detonates on wall/enemy into a 3-arrow fan at the
            // impact point (-15 / 0 / +15 degrees), all staged by SimultaneousMultiHitCnt on one RDF.
            BulletConfig ImpactFanArrowHit0 = new BulletConfig {
                StartupFrames = 6,
                              ActiveFrames = 240,
                              HitStunFrames = 10,
                              BlockStunFrames = 7,
                              CooldownFrames = 11,
                              Damage = 10,
                              PushbackVelX = primitiveConsts.NoLockVel,
                              PushbackVelY = primitiveConsts.NoLockVel,
                              SelfLockVelX = primitiveConsts.NoLockVel,
                              SelfLockVelY = primitiveConsts.NoLockVel,
                              SelfLockVelYWhenFlying = primitiveConsts.NoLockVel,
                              HitboxOffsetX = 16f,
                              HitboxOffsetY = 0f,
                              HitboxHalfSizeX = 2,
                              HitboxHalfSizeY = 2,
                              AnimName = "BoltHead",
                              Speed = 11.0f * BATTLE_DYNAMICS_FPS,
                              Hardness = 5,
                              HitAnimRdfCnt = 45,
                              VanishingAnimRdfCnt = 25,
                              BType = BulletType.MechanicalCartridge,
                              FireballEmitSfxName = "PistolEmit",
                              HitSfxName = "Piercing",
                              HitOnRockSfxName = "Vanishing7",
                              MhType = MultiHitType.FromPrevHitAnyway,
            };

            BulletConfig ImpactFanArrowHit1 = new BulletConfig(ImpactFanArrowHit0) {
                MhType = MultiHitType.None,
                StartupFrames = 0,
                ActiveFrames = 60,
                SimultaneousMultiHitCnt = 2,
                Speed = 10.0f * BATTLE_DYNAMICS_FPS,
                InitQ = new PbQuat {
                    X = cTurnNeg15DegsWrtZAxis.X,
                    Y = cTurnNeg15DegsWrtZAxis.Y,
                    Z = cTurnNeg15DegsWrtZAxis.Z,
                    W = cTurnNeg15DegsWrtZAxis.W,
                },
            };

            BulletConfig ImpactFanArrowHit2 = new BulletConfig(ImpactFanArrowHit0) {
                MhType = MultiHitType.None,
                StartupFrames = 0,
                ActiveFrames = 60,
                SimultaneousMultiHitCnt = 1,
            };

            BulletConfig ImpactFanArrowHit3 = new BulletConfig(ImpactFanArrowHit0) {
                MhType = MultiHitType.None,
                StartupFrames = 0,
                ActiveFrames = 60,
                SimultaneousMultiHitCnt = 0,
                Speed = 10.0f * BATTLE_DYNAMICS_FPS,
                InitQ = new PbQuat {
                    X = cTurn15DegsWrtZAxis.X,
                    Y = cTurn15DegsWrtZAxis.Y,
                    Z = cTurn15DegsWrtZAxis.Z,
                    W = cTurn15DegsWrtZAxis.W,
                },
            };

            Skill ImpactFanArrow = new Skill {
                Id = ImpactFanArrowId,
                RecoveryFrames = ImpactFanArrowHit0.StartupFrames + ImpactFanArrowHit0.CooldownFrames,
                RecoveryFramesOnBlock = ImpactFanArrowHit0.StartupFrames + ImpactFanArrowHit0.CooldownFrames,
                RecoveryFramesOnHit = ImpactFanArrowHit0.StartupFrames + ImpactFanArrowHit0.CooldownFrames,
                MpDelta = 160,
                InvocationType = SkillInvocation.RisingEdge,
                BoundChState = CharacterState.Atk1,
            }.AddHit(ImpactFanArrowHit0).AddHit(ImpactFanArrowHit1).AddHit(ImpactFanArrowHit2).AddHit(ImpactFanArrowHit3);

            // [CB-10] Contact-burst fireball (a) and bomb arrow (b), sharing one zero-speed burst child.
            // The burst is a stationary MagicalFireball at the impact point (Speed unset => 0), no BlowUp.
            BulletConfig ContactBurstChild = new BulletConfig {
                StartupFrames = 0,
                              ActiveFrames = 8,
                              HitStunFrames = 20,
                              BlockStunFrames = 12,
                              CooldownFrames = 10,
                              Damage = 16,
                              PushbackVelX = 2.0f * BATTLE_DYNAMICS_FPS,
                              PushbackVelY = 2.5f * BATTLE_DYNAMICS_FPS,
                              SelfLockVelX = primitiveConsts.NoLockVel,
                              SelfLockVelY = primitiveConsts.NoLockVel,
                              SelfLockVelYWhenFlying = primitiveConsts.NoLockVel,
                              HitboxOffsetX = 0f,
                              HitboxOffsetY = 0f,
                              HitboxHalfSizeX = 14f,
                              HitboxHalfSizeY = 14f,
                              Hardness = 6,
                              HitAnimRdfCnt = 45,
                              VanishingAnimRdfCnt = 25,
                              AnimName = "Explosion31",
                              BType = BulletType.MagicalFireball,
                              HitSfxName = "Piercing",
                              HitOnRockSfxName = "Vanishing8",
                              MhType = MultiHitType.None,
            };

            BulletConfig ContactBurstFireballHit0 = new BulletConfig(BasicPistolBulletAir) {
                ActiveFrames = 240,
                Damage = 14,
                AnimName = "FireBullet",
                Speed = 8.0f * BATTLE_DYNAMICS_FPS,
                BType = BulletType.MagicalFireball,
                MhType = MultiHitType.FromPrevHitAnyway,
            };

            Skill ContactBurstFireball = new Skill {
                Id = ContactBurstFireballId,
                RecoveryFrames = ContactBurstFireballHit0.StartupFrames + ContactBurstFireballHit0.CooldownFrames,
                RecoveryFramesOnBlock = ContactBurstFireballHit0.StartupFrames + ContactBurstFireballHit0.CooldownFrames,
                RecoveryFramesOnHit = ContactBurstFireballHit0.StartupFrames + ContactBurstFireballHit0.CooldownFrames,
                MpDelta = 140,
                InvocationType = SkillInvocation.RisingEdge,
                BoundChState = CharacterState.Atk1,
            }.AddHit(ContactBurstFireballHit0).AddHit(ContactBurstChild);

            BulletConfig BombArrowHit0 = new BulletConfig(BasicPistolBulletAir) {
                ActiveFrames = 240,
                Damage = 12,
                AnimName = "BoltHead",
                Speed = 9.0f * BATTLE_DYNAMICS_FPS,
                CooldownFrames = 30,
                MhType = MultiHitType.FromPrevHitActualOrActiveTimeUp,
            };

            Skill BombArrow = new Skill {
                Id = BombArrowId,
                RecoveryFrames = BombArrowHit0.StartupFrames + BombArrowHit0.CooldownFrames,
                RecoveryFramesOnBlock = BombArrowHit0.StartupFrames + BombArrowHit0.CooldownFrames,
                RecoveryFramesOnHit = BombArrowHit0.StartupFrames + BombArrowHit0.CooldownFrames,
                MpDelta = 130,
                InvocationType = SkillInvocation.RisingEdge,
                BoundChState = CharacterState.Atk1,
            }.AddHit(BombArrowHit0).AddHit(ContactBurstChild);

            // [CB-14] Ice freeze carrier: IcePick projectile that freezes on hit (ShortFreezer) and
            // carries ice elemental attrs (bit 1 == 2; thunder is bit 2 == 4). Mirrors AdhocFreezerBomb.
            BuffConfig IcePickShortFreezer = new BuffConfig {
                SpeciesId = 1,
                StockType = BuffStockType.Timed,
                Stock = 480,
                XformChSpeciesId = primitiveConsts.ChSpecies.None,
            }.AddAssociatedDebuff(primitiveConsts.DebuffSpecies.ShortFrozen);

            BulletConfig IcePickFreezeHit = new BulletConfig(BasicPistolBulletAir) {
                ActiveFrames = 240,
                Damage = 8,
                AnimName = "IcePick",
                HitVfxAnimName = "IceSpark",
                Speed = 8.0f * BATTLE_DYNAMICS_FPS,
                BType = BulletType.MechanicalCartridge,
                MhType = MultiHitType.None,
                ElementalAttrs = 2,
                BuffConfig = IcePickShortFreezer,
            };

            Skill IcePickFreeze = new Skill {
                Id = IcePickFreezeId,
                RecoveryFrames = IcePickFreezeHit.StartupFrames + IcePickFreezeHit.CooldownFrames,
                RecoveryFramesOnBlock = IcePickFreezeHit.StartupFrames + IcePickFreezeHit.CooldownFrames,
                RecoveryFramesOnHit = IcePickFreezeHit.StartupFrames + IcePickFreezeHit.CooldownFrames,
                MpDelta = 150,
                InvocationType = SkillInvocation.RisingEdge,
                BoundChState = CharacterState.Atk1,
            }.AddHit(IcePickFreezeHit);

            // [CB-19] Thunder paralyze carrier: BoltHead projectile that paralyzes on hit, symmetric to IcePickFreeze.
            BuffConfig BoltHeadLongParalyzer = new BuffConfig {
                SpeciesId = 7,
                StockType = BuffStockType.Timed,
                Stock = 480,
                XformChSpeciesId = primitiveConsts.ChSpecies.None,
            }.AddAssociatedDebuff(primitiveConsts.DebuffSpecies.LongParalyzed);

            BulletConfig BoltHeadParalyzeHit = new BulletConfig(BasicPistolBulletAir) {
                ActiveFrames = 240,
                Damage = 10,
                AnimName = "BoltHead",
                HitVfxAnimName = "BoltHit",
                Speed = 9.0f * BATTLE_DYNAMICS_FPS,
                BType = BulletType.MechanicalCartridge,
                MhType = MultiHitType.None,
                ElementalAttrs = 4,
                BuffConfig = BoltHeadLongParalyzer,
            };

            Skill BoltHeadParalyze = new Skill {
                Id = BoltHeadParalyzeId,
                RecoveryFrames = BoltHeadParalyzeHit.StartupFrames + BoltHeadParalyzeHit.CooldownFrames,
                RecoveryFramesOnBlock = BoltHeadParalyzeHit.StartupFrames + BoltHeadParalyzeHit.CooldownFrames,
                RecoveryFramesOnHit = BoltHeadParalyzeHit.StartupFrames + BoltHeadParalyzeHit.CooldownFrames,
                MpDelta = 160,
                InvocationType = SkillInvocation.RisingEdge,
                BoundChState = CharacterState.Atk1,
            }.AddHit(BoltHeadParalyzeHit);

            // [CB-19] Fire carrier (third spell): a MagicalFireball with FireBullet art and fire attrs,
            // no debuff (fire is pure damage vs the ice/thunder status carriers).
            BulletConfig FireBallHit = new BulletConfig(BasicPistolBulletAir) {
                ActiveFrames = 240,
                Damage = 16,
                AnimName = "FireBullet",
                HitVfxAnimName = "Explosion31",
                Speed = 8.0f * BATTLE_DYNAMICS_FPS,
                BType = BulletType.MagicalFireball,
                MhType = MultiHitType.None,
                ElementalAttrs = 1,
                RenderRotationAlongVelocity = true,
            };

            Skill FireBall = new Skill {
                Id = FireBallId,
                RecoveryFrames = FireBallHit.StartupFrames + FireBallHit.CooldownFrames,
                RecoveryFramesOnBlock = FireBallHit.StartupFrames + FireBallHit.CooldownFrames,
                RecoveryFramesOnHit = FireBallHit.StartupFrames + FireBallHit.CooldownFrames,
                MpDelta = 140,
                InvocationType = SkillInvocation.RisingEdge,
                BoundChState = CharacterState.Atk1,
            }.AddHit(FireBallHit);
            */

            underlying = new MapField<uint, Skill> {
                { BladeGirlAirSlash1Id, BladeGirlAirSlash1 },
                { BladeGirlGroundSlash1Id, BladeGirlGroundSlash1 },
                { BladeGirlGroundSlash2Id, BladeGirlGroundSlash2 },
                { BladeGirlGroundSlash3Id, BladeGirlGroundSlash3 },
                { BladeGirlCrouchSlashId, BladeGirlCrouchSlash1 },
                { BladeGirlSlidingId, BladeGirlSliding },
                { BladeGirlAirDashingId, BladeGirlAirDashing },
                { BladeGirlDragonPunchId, BladeGirlDragonPunch },
                { BladeGirlDiverImpactId, BladeGirlDiverImpact },

                { HunterPistolAirId, HunterPistolAir },
                { HunterPistolId, HunterPistol },
                { HunterPistolWallId, HunterPistolWall },
                { HunterPistolWalkingId, HunterPistolWalking },
                { HunterPistolCrouchId, HunterPistolCrouch },
                { HunterChargedPistolAirId, HunterChargedPistolAir },
                { HunterChargedPistolId, HunterChargedPistol },
                { HunterChargedPistolWallId, HunterChargedPistolWall },
                { HunterChargedPistolWalkingId, HunterChargedPistolWalking },
                { HunterChargedPistolCrouchId, HunterChargedPistolCrouch },
                { HunterSlidingId, BountyhunterSliding },

                { BlackSaber1GroundSlash1Id, BlackSaber1GroundSlash1 },
                { BlackSaber1AirSlash1Id, BlackSaber1AirSlash1 },

                { BlackShooter1RapidFireId, BlackShooter1RapidFire },
                { BlackThrower1TimedBombId, BlackThrower1TimedBomb },
                { ShieldGuard1AirSlashId, ShieldGuard1AirSlash },
                { ShieldGuard1GroundSlashId, ShieldGuard1GroundSlash },
                { Bat1BiteId, Bat1Bite },
                { FireBat1BiteId, FireBat1Bite },
                { BlackShooter2CannonId, BlackShooter2Cannon },
                { BlackShooter2PistolId, BlackShooter2Pistol },
                { BlackSaber2GroundSlash1Id, BlackSaber2GroundSlash1 },
                { BlackSaber2AirSlash1Id, BlackSaber2AirSlash1 },

                { Wolverine1GroundSlash1Id, WolverineGroundSlash1 },
                { Wolverine1GroundSlash2Id, WolverineGroundSlash2 },
                { Wolverine1GroundSlash3Id, WolverineGroundSlash3 },
                { Wolverine1AirSlash1Id, WolverineAirSlash1 },
                { Wolverine1GroundSlash1NoComboId, WolverineGroundSlash1NoCombo },
                { Wolverine1Summon1Id, WolverineSummon1 },

                { RedRidinghoodGroundPistol1Id, RedRidinghoodGroundPistol1 }, 
                { RedRidinghoodGroundPistol2Id, RedRidinghoodGroundPistol2 }, 
                { RedRidinghoodGroundPistol3Id, RedRidinghoodGroundPistol3 }, 
                { Policeman1Pistol1Id, Policeman1Pistol1 },

                { TerrainSpikeId, TerrainSpike },
                { DefaultAirJumpSkillId, DefaultAirJump },
                { HopperMissileDemoId, HopperMissileDemo },
                { ThunderBoltId, ThunderBolt },
                { AdhocBombId, AdhocBomb },
                { AdhocFreezerBombId, AdhocFreezerBomb },
                { DemonFireSlimeCleave1Id, DemonFireSlimeCleave1 },
                { DemonFireSlimeFireBreath1Id, DemonFireSlimeFireBreath1 },
                { DemonFireSlimeCastSpell1Id, DemonFireSlimeCastSpell1 },
                /* [Commented out 2027-01-02 per request.]
                { AutoTwoStageMeleeLashId, AutoTwoStageMeleeLash },
                { ContactFusedBombId, ContactFusedBomb },
                { BallisticArrowId, BallisticArrow },
                { ImpactFanArrowId, ImpactFanArrow },
                { ContactBurstFireballId, ContactBurstFireball },
                { BombArrowId, BombArrow },
                { IcePickFreezeId, IcePickFreeze },
                { BoltHeadParalyzeId, BoltHeadParalyze },
                { FireBallId, FireBall },
                */
            };

            return true;
        }

        public MapField<uint, Skill> getUnderlying() {
            if (!lazyInit() || null == underlying) {
                throw new ArgumentNullException("Failed to initialize the underlying of PbSkills");
            }
            return underlying;
        }

    }
}
