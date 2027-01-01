using Assets.Scripts.MapParser;
using Google.Protobuf.Collections;
using JoltCSharp;
using jtshared;
using UnityEngine;

public class TrapPlaceholder : MonoBehaviour {

    public uint id;
    public uint tpt;
    // 0 leaves the trap on the global "default_trap_bullet_team_id" fallback.
    public int bulletTeamId;
    public OptionalInt quota;

    public Vector3 initLinearVel;
    public Vector3 initSpinAngVel;
    public Vector3 initPrecessionAngVel;
    public OptionalInt cooldownRdfCount;

    public OptionalFloat pseudoKinematicFactor;

    public OptionalUint subscribesToTriggerId;

    public OptionalInt hp;
    public bool destructible;
    public bool allowsRotationFromPhySys;

    public OptionalFloat friction;
    public OptionalFloat restitution;
    public OptionalFloat colliderDensity;
    public OptionalFloat gravityFactor;

    // Used for constraint limit assignment
    public OptionalFloat limit1;
    public OptionalFloat limit2;
    public OptionalFloat limit3;
    public OptionalFloat limit4;
    public OptionalFloat linearLimit1;
    public OptionalFloat linearLimit2;
    public OptionalFloat precessionLimit1;
    public OptionalFloat precessionLimit2;

    // World-space center of the COM precession orbit. The trap's
    // transform position remains the dynamic cabin's initial position.
    public OptionalFloat precessionCenterX;
    public OptionalFloat precessionCenterY;
    public OptionalFloat precessionCenterZ;

    public bool initNotMoving; // ConveyorBelt compatibility; rigid traps use initNotComMove/initNotSpin
    public bool initNotSpin;
    public bool initNotComMove;
    public bool triggerReverseSpin;

    public MapColliderOptions colliderOptions;

    // Start is called once before the first execution of Update after the MonoBehaviour is created
    void Start() {

    }

    // Update is called once per frame
    void Update() {

    }

    public TrapConfigFromTiled buildTrapConfigFromTiled() {

        var colliderAttr = new BarrierColliderAttr {
            ProvidesSlipJump = colliderOptions.providesSlipJump,
            ProvidesStairsP = colliderOptions.providesStairsP,
            ProvidesStairsN = colliderOptions.providesStairsN,
            ProvidesDamage = colliderOptions.providesDamage,
            ProhibitsWallGrabbing = !colliderOptions.providesWallGrabbing,
        };

        var ret = new TrapConfigFromTiled {
            Id = id,
            Name = name,
            Tpt = tpt,

            InitX = gameObject.transform.position.x,
            InitY = gameObject.transform.position.y,
            InitZ = gameObject.transform.position.z,

            InitQX = gameObject.transform.rotation.x,
            InitQY = gameObject.transform.rotation.y,
            InitQZ = gameObject.transform.rotation.z,
            InitQW = gameObject.transform.rotation.w,

            InitLinearVelX = initLinearVel.x,
            InitLinearVelY = initLinearVel.y,
            InitLinearVelZ = initLinearVel.z,

            InitSpinAngVelX = initSpinAngVel.x,
            InitSpinAngVelY = initSpinAngVel.y,
            InitSpinAngVelZ = initSpinAngVel.z,

            InitPrecessionAngVelX = initPrecessionAngVel.x,
            InitPrecessionAngVelY = initPrecessionAngVel.y,
            InitPrecessionAngVelZ = initPrecessionAngVel.z,

            Destructible = destructible,
            AllowsRotationFromPhySys = allowsRotationFromPhySys,
            InitNotMoving = initNotMoving,
            InitNotSpin = initNotSpin,
            InitNotComMove = initNotComMove,
            TriggerReverseSpin = triggerReverseSpin,

            BarrierAttr = colliderAttr,
        };

        if (0 < bulletTeamId) {
            ret.BulletTeamId = bulletTeamId;
        }

        if (pseudoKinematicFactor.configured) {
            ret.PseudoKinematicFactor = pseudoKinematicFactor.value;
        }

        if (quota.configured) {
            ret.Quota = quota.value;
        } else {
            ret.Quota = PbPrimitivesOverride.Instance.getUnderlying().MagicQuotaInfinite;
        }

        if (subscribesToTriggerId.configured) {
            ret.SubscribesToTriggerId = subscribesToTriggerId.value;
        } else {
            ret.SubscribesToTriggerId = PbPrimitivesOverride.Instance.getUnderlying().TerminatingTriggerId;
        }

        if (cooldownRdfCount.configured) {
            ret.CooldownRdfCount = cooldownRdfCount.value;
        } else {
            ret.CooldownRdfCount = PbPrimitivesOverride.Instance.getUnderlying().MagicRdfCntInfinite;
        }

        if (hp.configured) {
            ret.Hp = hp.value;
        }

        if (friction.configured) {
            ret.Friction = friction.value;
        }

        if (restitution.configured) {
            ret.Restitution = restitution.value;
        }

        if (colliderDensity.configured) {
            ret.ColliderDensity = colliderDensity.value;
        }

        if (gravityFactor.configured) {
            ret.GravityFactor = gravityFactor.value;
        }

        if (limit1.configured) {
            ret.Limit1 = limit1.value;
        }

        if (limit2.configured) {
            ret.Limit2 = limit2.value;
        }

        if (limit3.configured) {
            ret.Limit3 = limit3.value;
        }

        if (limit4.configured) {
            ret.Limit4 = limit4.value;
        }

        if (linearLimit1.configured) {
            ret.LinearLimit1 = linearLimit1.value;
        }

        if (linearLimit2.configured) {
            ret.LinearLimit2 = linearLimit2.value;
        }

        if (precessionLimit1.configured) {
            ret.PrecessionLimit1 = precessionLimit1.value;
        }

        if (precessionLimit2.configured) {
            ret.PrecessionLimit2 = precessionLimit2.value;
        }

        if (precessionCenterX.configured) {
            ret.PrecessionCenterX = precessionCenterX.value;
        }

        if (precessionCenterY.configured) {
            ret.PrecessionCenterY = precessionCenterY.value;
        }

        if (precessionCenterZ.configured) {
            ret.PrecessionCenterZ = precessionCenterZ.value;
        }

        var animatorChild = gameObject.GetComponentInChildren<Animator>();
        // Authored traps are not required to carry an Animator: the map-side visual can be a plain
        // SpriteRenderer (the runtime trap prefab is loaded separately by "AbstractJoltMapController").
        Renderer renderer = (null != animatorChild) ? animatorChild.GetComponent<Renderer>() : gameObject.GetComponentInChildren<Renderer>();
        if (null != renderer) {
            Bounds worldBounds = renderer.bounds;
            Vector3 scaledSize = worldBounds.size;
            ret.BoxHalfSizeX = scaledSize.x * 0.5f;
            ret.BoxHalfSizeY = scaledSize.y * 0.5f;
            ret.RenderBoxHalfSizeX = scaledSize.x * 0.5f;
            ret.RenderBoxHalfSizeY = scaledSize.y * 0.5f;
        }

        var collidingSectionOverride = MapLayer.parseSerializableConvexPolygon(gameObject.transform.Find("CollidingSectionOverride"));
        if (null != collidingSectionOverride) {
            ret.CollidingSectionOverride = collidingSectionOverride;
        }

        // Extra standable pieces (carousel base/dome) ride on the same dynamic trap body as the main collider.
        foreach (Transform child in gameObject.transform) {
            if (!child.name.StartsWith("CollidingSectionOverride_")) continue;
            var extraCollidingSection = parseDamageSectionShape(child);
            if (null != extraCollidingSection) {
                ret.ExtraCollidingSections.Add(extraCollidingSection);
            }
        }

        // A trap can own several blade boxes; keep the legacy singular name and accept suffixed siblings.
        foreach (Transform child in gameObject.transform) {
            if (child.name != "DamageSection" && !child.name.StartsWith("DamageSection_")) continue;
            var damageSection = parseDamageSectionShape(child);
            if (null != damageSection) {
                ret.DamageProvidingSections.Add(damageSection);
            }
        }

        return ret;
    }

    private static SerializableConvexPolygon parseDamageSectionShape(Transform shapeChild) {
        var boxCollider2D = shapeChild.GetComponent<BoxCollider2D>();
        if (null == boxCollider2D) {
            return MapLayer.parseSerializableConvexPolygon(shapeChild);
        }

        // BoxCollider2D.bounds is a world AABB and collapses a blade box yawed around Y; the trap
        // serializes the box in its own local frame instead, so use the collider's local size and rotation.
        Vector3 scale = shapeChild.lossyScale;
        float halfW = 0.5f * boxCollider2D.size.x * Mathf.Abs(scale.x);
        float halfH = 0.5f * boxCollider2D.size.y * Mathf.Abs(scale.y);
        Vector3 offsetInParent = shapeChild.localRotation * new Vector3(boxCollider2D.offset.x * scale.x, boxCollider2D.offset.y * scale.y, 0f);
        float centerX = shapeChild.localPosition.x + offsetInParent.x;
        float centerY = shapeChild.localPosition.y + offsetInParent.y;

        float minX = centerX - halfW, maxX = centerX + halfW;
        float minY = centerY - halfH, maxY = centerY + halfH;
        RepeatedField<PbVec2> points = new RepeatedField<PbVec2> {
            new PbVec2 { X = minX, Y = minY },
            new PbVec2 { X = minX, Y = maxY },
            new PbVec2 { X = maxX, Y = maxY },
            new PbVec2 { X = maxX, Y = minY },
        };
        Quaternion localQ = shapeChild.localRotation;
        return new SerializableConvexPolygon { }.AddPoints(points).SetBox(true, localQ.x, localQ.y, localQ.z, localQ.w);
    }
}
