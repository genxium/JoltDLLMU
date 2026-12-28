using Assets.Scripts.MapParser;
using JoltCSharp;
using jtshared;
using UnityEngine;

public class PickablePlaceholder : MonoBehaviour {
    public enum PickableKind {
        HpSmall = 1,
        MpSmall = 2,
        InvCRefillSmall = 3,
        InvDRefillSmall = 4,
        Coin = 6,
        DragonCrystal = 7,
        Bomb = 8,
        FreezerBomb = 9,
    }

    public PickableKind pickupKind = PickableKind.Coin;

    public OptionalInt recurQuota;

    public OptionalInt lifetimeRdfCount;

    public uint PickupType => (uint)pickupKind;

    public int EffectiveRecurQuota => recurQuota.configured ? recurQuota.value : 1;

    public int EffectiveLifetimeRdfCount => lifetimeRdfCount.configured
        ? lifetimeRdfCount.value
        : PbPrimitivesOverride.Instance.getUnderlying().MagicRdfCntInfinite;

    public Pickable BuildPickable(uint id) {
        var pos = gameObject.transform.position;
        return new Pickable {
            Id = id,
            PickupType = PickupType,
            PkState = PickableState.Pidle,
            FramesInPkState = 0,
            X = pos.x,
            Y = pos.y,
            Z = 0,
            VelX = 0,
            VelY = 0,
            VelZ = 0,
            RemainingLifetimeRdfCount = EffectiveLifetimeRdfCount,
            RemainingRecurQuota = EffectiveRecurQuota,
            PickerUd = 0,
        };
    }

    void Start() {

    }

    void Update() {

    }
}
