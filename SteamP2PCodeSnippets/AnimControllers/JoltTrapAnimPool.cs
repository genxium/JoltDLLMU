using JoltCSharp;
using jtshared;
using UnityEngine;

public class JoltTrapAnimPool : AbstractCacheableAnimNodePool<Trap, TrapState, TrapConfigFromTiled, string, JoltTrapAnimController> {

    protected Material sprDefaultMaterial;

    public JoltTrapAnimPool(in AbstractJoltMapController joltMap, in Material theSprDefaultMaterial) : base(joltMap, Bindings.APP_CalcTrapUserData(PbPrimitivesOverride.Instance.getUnderlying().TerminatingTrapId), "") {
        this.sprDefaultMaterial = theSprDefaultMaterial;
    }

    protected override GameObject loadPrefab(TrapConfigFromTiled insConfig) {
        return joltMap.loadTrapPrefab(insConfig);
    }

    protected override JoltTrapAnimController CreateAnimNode(in string cacheGroupId, in TrapConfigFromTiled insConfig, in Transform parent, in int specifiedLayer = -1) {
        var g = base.CreateAnimNode(cacheGroupId, insConfig, parent, specifiedLayer);
        g.SetSprDefaultMaterial(sprDefaultMaterial);
        return g;
    }
}
