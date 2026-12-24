using jtshared;

namespace JoltCSharp {
    public partial class PbPickablesOverride : PbPickables {
        /////////////////////////////////////////////////////////////////////////////////////////
        public PbPickablesOverride(PrimitiveConsts primitiveConsts) : base(primitiveConsts) {
        }

        // [M3-1] Playstyle run: HpSmall healed only 10 against 30-damage boss hits and 2 of 4 pickups were
        // wasted at/near full HP. Raise the effective heal to 15 here (frontend config only; no native change).
        // The "do not consume at full HP" rule would live on the native pickup path and is intentionally not
        // touched in this pass.
        protected override bool lazyInit() {
            if (!base.lazyInit()) {
                return false;
            }
            if (null == underlying) {
                return false;
            }
            var hpType = PbPrimitivesOverride.Instance.getUnderlying().Pkts.HpSmall;
            if (underlying.TryGetValue(hpType, out var hpConfig) && null != hpConfig) {
                hpConfig.Amount1 = 15;
            }
            return true;
        }

        public static PbPickablesOverride Instance {
            get {
                if (null != _instance) {
                    return _instance;
                }
                lock (_padLock) {
                    if (null == _instance) {
                        _instance = new PbPickablesOverride(PbPrimitivesOverride.Instance.getUnderlying());
                    }
                }
                return _instance;
            }
        }

        /////////////////////////////////////////////////////////////////////////////////////////
        private static PbPickablesOverride _instance = null;
        private static readonly object _padLock = new object();
    }
}
