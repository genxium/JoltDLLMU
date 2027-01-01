using Google.Protobuf.Collections;
using jtshared;
using System;
using static JoltCSharp.PbPrimitives;

namespace JoltCSharp {
    public class PbTraps {
        private PrimitiveConsts primitiveConsts;

        public PbTraps(in PrimitiveConsts primitiveConsts) {
            this.primitiveConsts = primitiveConsts;
        }

        protected MapField<uint, TrapConfig>? underlying;

        protected virtual bool lazyInit() {
            if (null != underlying) return true;

            TrapConfig ConveyorBeltTrap = new TrapConfig {
                Tpt = primitiveConsts.Tpts.ConveyorBelt,
                Name = "ConveyorBelt",
                NoXFlipRendering = false,
                UseKinematic = true,
                BlPushbackAttenuation = 1.0f,
                DefaultBoxHalfSizeX = 100.0f,
                DefaultBoxHalfSizeY = 100.0f,
                DefaultLinearSpeed = 0, 
                DefaultCooldownRdfCount = 60
            };

            TrapConfig BossDoorTrap = new TrapConfig {
                Tpt = primitiveConsts.Tpts.BossDoor,
                Name = "BossDoor",
                NoXFlipRendering = false,
                UseKinematic = true,
                BlPushbackAttenuation = 1.0f,
                DefaultBoxHalfSizeX = 10.0f,
                DefaultBoxHalfSizeY = 32.0f,
                DefaultLinearSpeed = 0, 
                DefaultCooldownRdfCount = 0
            };

            TrapConfig SpringTrap = new TrapConfig {
                Tpt = primitiveConsts.Tpts.Spring,
                Name = "Spring",
                NoXFlipRendering = false,
                UseKinematic = true,
                BlPushbackAttenuation = 1.0f,
                DefaultBoxHalfSizeX = 10.0f,
                DefaultBoxHalfSizeY = 4.0f,
                DefaultLinearSpeed = 0, 
                DefaultCooldownRdfCount = 30,
            };

            TrapConfig BrickTrap = new TrapConfig {
                Tpt = primitiveConsts.Tpts.Brick,
                Name = "Brick1",
                NoXFlipRendering = true,
                UseKinematic = false,
                BlPushbackAttenuation = 1.0f,
                DefaultBoxHalfSizeX = 16.0f,
                DefaultBoxHalfSizeY = 16.0f,
                DefaultLinearSpeed = 0,
                Hp = 200,
                AllowsRotationFromPhySys = true,
                Destructible = true,
                GravityFactor = 1.0f,
            };

            // Reuse BlackThrower1's actual timed-bomb explosion hit so its damage and blow-up tuning stay shared.
            TrapConfig PowderBucketTrap = new TrapConfig {
                Tpt = primitiveConsts.Tpts.PowderBucket,
                Name = "PowderBucket",
                NoXFlipRendering = true,
                UseKinematic = false,
                BlPushbackAttenuation = 1.0f,
                DefaultBoxHalfSizeX = 16.0f,
                DefaultBoxHalfSizeY = 16.0f,
                DefaultLinearSpeed = 0,
                Hp = 200,
                AllowsRotationFromPhySys = true,
                Destructible = true,
                GravityFactor = 1.0f,
                BlowUp = true,
                DeathExplosionSkillId = BlackThrower1TimedBombId,
                DeathExplosionSkillHit = 2,
            };

            TrapConfig RigidTrap = new TrapConfig {
                Tpt = primitiveConsts.Tpts.RigidToy,
                Name = "Rigid",
                NoXFlipRendering = true,
                UseKinematic = false,
                PseudoKinematicFactor = 1.0f,
                BlPushbackAttenuation = 1.0f,
                DefaultBoxHalfSizeX = 100.0f,
                DefaultBoxHalfSizeY = 100.0f,
                DefaultCooldownRdfCount = 60,
                AllowsRotationFromPhySys = true,
            };

            underlying = new MapField<uint, TrapConfig> {
                { ConveyorBeltTrap.Tpt, ConveyorBeltTrap },
                { BossDoorTrap.Tpt, BossDoorTrap },
                { SpringTrap.Tpt, SpringTrap },
                { BrickTrap.Tpt, BrickTrap },
                { PowderBucketTrap.Tpt, PowderBucketTrap },
                { RigidTrap.Tpt, RigidTrap },
            };

            return true;
        }

        public MapField<uint, TrapConfig> getUnderlying() {
            if (!lazyInit() || null == underlying) {
                throw new ArgumentNullException("Failed to initialize the underlying of PbTraps");
            }
            return underlying;
        }
    }
}
