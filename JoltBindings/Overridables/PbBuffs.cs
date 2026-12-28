using Google.Protobuf.Collections;
using jtshared;
using System;
using static JoltCSharp.PbPrimitives;

namespace JoltCSharp {
    public class PbBuffs {

        private PrimitiveConsts primitiveConsts;

        public PbBuffs(PrimitiveConsts primitiveConsts) {
            this.primitiveConsts = primitiveConsts;

        }

        protected MapField<uint, BuffConfig>? underlying;

        protected virtual bool lazyInit() {
            if (null != underlying) return true;

            BuffConfig ShortFreezer = new BuffConfig {
                SpeciesId = 1,
                StockType = BuffStockType.Timed,
                Stock = 480,
                XformChSpeciesId = primitiveConsts.ChSpecies.None,
            }.AddAssociatedDebuff(primitiveConsts.DebuffSpecies.ShortFrozen);
            // These species ids preserve the shared DelayNoMore table's BuffSpecies numbering.
            BuffConfig ShortParalyzer = new BuffConfig {
                SpeciesId = 5,
                StockType = BuffStockType.Timed,
                Stock = 480,
                XformChSpeciesId = primitiveConsts.ChSpecies.None,
            }.AddAssociatedDebuff(primitiveConsts.DebuffSpecies.ShortParalyzed);
            BuffConfig LongFreezer = new BuffConfig {
                SpeciesId = 6,
                StockType = BuffStockType.Timed,
                Stock = 480,
                XformChSpeciesId = primitiveConsts.ChSpecies.None,
            }.AddAssociatedDebuff(primitiveConsts.DebuffSpecies.LongFrozen);
            BuffConfig LongParalyzer = new BuffConfig {
                SpeciesId = 7,
                StockType = BuffStockType.Timed,
                Stock = 480,
                XformChSpeciesId = primitiveConsts.ChSpecies.None,
            }.AddAssociatedDebuff(primitiveConsts.DebuffSpecies.LongParalyzed);

            underlying = new MapField<uint, BuffConfig>() {
                { ShortFreezer.SpeciesId, ShortFreezer },
                { ShortParalyzer.SpeciesId, ShortParalyzer },
                { LongFreezer.SpeciesId, LongFreezer },
                { LongParalyzer.SpeciesId, LongParalyzer }
            };
            return true;
        }
    
        public MapField<uint, BuffConfig> getUnderlying() {
            if (!lazyInit() || null == underlying) {
                throw new ArgumentNullException("Failed to initialize the underlying of PbBuffs");
            }

            return underlying;
        }
    }
}
