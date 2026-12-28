using Google.Protobuf.Collections;
using jtshared;
using System;

namespace JoltCSharp {
    public class PbPickables {

        private PrimitiveConsts primitiveConsts;
        public PbPickables(PrimitiveConsts primitiveConsts) {
            this.primitiveConsts = primitiveConsts;
        }

        protected MapField<uint, PickableConfig>? underlying;

        protected virtual bool lazyInit() {
            if (null != underlying) return true;

             PickableConfig HpSmall = new PickableConfig {
                 PickupType = primitiveConsts.Pkts.HpSmall,
                 TakesGravity = true,
                 ActiveAnimName = "HpSmall",
                 Amount1 = 10
             };

            PickableConfig MpSmall = new PickableConfig {
                PickupType = primitiveConsts.Pkts.MpSmall,
                TakesGravity = true,
                ActiveAnimName = "MpSmall",
                Amount1 = 10
            };

            PickableConfig InvCRefillSmall = new PickableConfig {
                PickupType = primitiveConsts.Pkts.InvCRefillSmall,
                TakesGravity = true,
                ActiveAnimName = "InvCRefillSmall",
                Amount1 = 1
            };

            PickableConfig InvDRefillSmall = new PickableConfig {
                PickupType = primitiveConsts.Pkts.InvDRefillSmall,
                TakesGravity = true,
                ActiveAnimName = "InvDRefillSmall",
                Amount1 = 1
            };

             PickableConfig Coin = new PickableConfig {
                 PickupType = primitiveConsts.Pkts.Coin,
                 TakesGravity = true,
                 ActiveAnimName = "Coin",
                 Amount1 = 1,
                 HurtboxHalfSizeX = 5f / 32f,
                 HurtboxHalfSizeY = 7.25f / 32f
             };

             PickableConfig DragonCrystal = new PickableConfig {
                 PickupType = primitiveConsts.Pkts.DragonCrystal,
                 TakesGravity = true,
                 ActiveAnimName = "DragonCrystal",
                 Amount1 = 1,
                 HurtboxHalfSizeX = 5f / 32f,
                 HurtboxHalfSizeY = 8.25f / 32f
             };

             // Pickup type 8 is the regular Bomb; FreezerBomb is the freezing variant on type 9.
             PickableConfig Bomb = new PickableConfig {
                 PickupType = primitiveConsts.Pkts.Bomb,
                 TakesGravity = true,
                 ActiveAnimName = "Bomb",
                 Amount1 = 1,
                 GrantsAdhocSkillId = PbPrimitives.AdhocBombId,
             };

             PickableConfig FreezerBomb = new PickableConfig {
                 PickupType = primitiveConsts.Pkts.FreezerBomb,
                 TakesGravity = true,
                 ActiveAnimName = "FreezerBomb",
                 Amount1 = 1,
                 GrantsAdhocSkillId = PbPrimitives.AdhocFreezerBombId,
             };

            underlying = new MapField<uint, PickableConfig> {
                { HpSmall.PickupType, HpSmall },
                { MpSmall.PickupType, MpSmall },
                { InvCRefillSmall.PickupType, InvCRefillSmall },
                { InvDRefillSmall.PickupType, InvDRefillSmall },
                { Coin.PickupType, Coin },
                { DragonCrystal.PickupType, DragonCrystal },
                { Bomb.PickupType, Bomb },
                { FreezerBomb.PickupType, FreezerBomb },
            };

            return true;
        }

        public MapField<uint, PickableConfig> getUnderlying() {
            if (!lazyInit() || null == underlying) {
                throw new ArgumentNullException("Failed to initialize the underlying of PbPickables");
            }
            return underlying;
        }
    }
}
