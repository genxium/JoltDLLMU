using JoltCSharp;
using jtshared;
using UnityEngine;
using static JoltCSharp.PbPrimitivesOverride;

public class JoltAimingRayAnimController : AbstractCacheableAnimNode<AimingRay, uint, uint, uint> {
    public Material meshMaterial;

    private BoxMeshRenderer lineRenderer;

    public JoltAimingRayAnimController(in AbstractJoltMapController theJoltMap) {
        SetUd(PbPrimitivesOverride.Instance.getUnderlying().TerminatingCharacterId);
        SetCacheGroupId(PbPrimitivesOverride.Instance.getUnderlying().ChSpecies.None);
    }

    public Material GetMaterial() {
        if (!lazyInit()) return null;
        return material;
    }

    protected new Animator getMainAnimator() {
        return null;
    }

    private uint appliedBulletTeamId = uint.MaxValue;
    public void applyAimRayColor(uint bulletTeamId) {
        if (!lazyInit() || bulletTeamId == appliedBulletTeamId || null == meshRenderer) return;
        appliedBulletTeamId = bulletTeamId;
        meshRenderer.material = meshMaterial; // per-instance copy: rays of different teams must not share one tint
        meshRenderer.material.SetColor("_Color", teamRayColor(bulletTeamId));
    }
    // Team 1 = bright red, 2 = bright blue, 3 = bright pink, 4 = bright purple; anything else stays the default hostile orange.
    public static Color teamRayColor(uint bulletTeamId) {
        switch (bulletTeamId) {
            case 1u: return new Color(1.00f, 0.20f, 0.15f);
            case 2u: return new Color(0.20f, 0.65f, 1.00f);
            case 3u: return new Color(1.00f, 0.35f, 0.75f);
            case 4u: return new Color(0.70f, 0.30f, 1.00f);
            default: return new Color(1.00f, 0.55f, 0.25f);
        }
    }
    protected bool initialized = false;
    private MeshFilter meshFilter = null;
    private MeshRenderer meshRenderer = null;
    protected override bool lazyInit() {
        if (initialized) return true;
        meshFilter = gameObject.AddComponent<MeshFilter>();
        meshFilter.mesh = new Mesh { };
        meshRenderer = gameObject.AddComponent<MeshRenderer>();
        meshRenderer.sortingLayerName = "EmittingBullet";
        meshRenderer.sharedMaterial = meshMaterial;
        initialized = true;
        return true;
    }

    protected override bool updateAnimUnderlying(in int rdfId, in AimingRay aimingRay, in uint ignored1, in uint ignored2, in int framesInNewState) {
        if (null == lineRenderer) {
            lineRenderer = gameObject.AddComponent<BoxMeshRenderer>();
        } else {
            lineRenderer = gameObject.GetComponent<BoxMeshRenderer>();
        }

        // BoxMeshRenderer builds an axis-aligned box, so the vertical delta must be carried by the transform:
        // the object sits at the st/ed midpoint (set by the caller), the box spans the FULL length, and the
        // rotation tilts it onto the st->ed direction.
        float dx = aimingRay.EdX - aimingRay.StX;
        float dy = aimingRay.EdY - aimingRay.StY;
        float len = Mathf.Sqrt(dx * dx + dy * dy);
        lineRenderer.SetHalfExtent(0.5f * len, 0.5f / DEFAULT_PIXELS_PER_UNIT);
        transform.rotation = Quaternion.Euler(0f, 0f, Mathf.Atan2(dy, dx) * Mathf.Rad2Deg);

        return true;
    }

    public new void hideSelfCleanUp() {
        if (null != lineRenderer) {
            lineRenderer.SetHalfExtent(0, 0);
        }
    }
}
