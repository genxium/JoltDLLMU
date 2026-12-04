using Google.Protobuf;
using JoltCSharp;
using jtshared;
using System;
using System.Collections.Generic;
using UnityEngine;
using static JoltDebugColliderAnimPool;

public class JoltDebugColliderAnimController : AbstractCacheableAnimNode<IMessage, Enum, IMessage, MeshType> {
    public Material hitboxMaterial;
    public Material hurtboxMateria;

    private CircleMeshRenderer circle2DRenderer;
    public CircleMeshRenderer GetCircle2DRenderer() {
        return circle2DRenderer;
    }

    private BoxMeshRenderer box2DRenderer;
    public BoxMeshRenderer GetBox2DRenderer() {
        return box2DRenderer;
    }

    private CapsuleMeshRenderer capsule2DRenderer;
    public CapsuleMeshRenderer GetCapsule2DRenderer() {
        return capsule2DRenderer;
    }

    private readonly List<GameObject> partNodes = new List<GameObject>();
    private static readonly Vector3 facingHolder = new Vector3(1, 0, 0);
    private static readonly Quaternion facingQHolder = new Quaternion();

    public JoltDebugColliderAnimController() {
        SetUd(PbPrimitivesOverride.Instance.getUnderlying().TerminatingCharacterId);
        SetCacheGroupId(MeshType.None);
    }

    public Material GetMaterial() {
        if (!lazyInit()) return null;
        return material;
    }

    public float GetCapsuleHalfHeight() {
        if (null == capsule2DRenderer) {
            return 0.0f;
        }
        return capsule2DRenderer.GetHalfHeight();
    }

    protected new Animator getMainAnimator() {
        return null;
    }

    private MeshFilter meshFilter = null;
    private MeshRenderer meshRenderer = null;
    protected bool initialized = false;

    protected override bool lazyInit() {
        if (initialized) return true;
        meshFilter = gameObject.AddComponent<MeshFilter>();
        meshFilter.mesh = new Mesh { };
        meshRenderer = gameObject.AddComponent<MeshRenderer>();
        meshRenderer.sortingLayerName = "EmittingBullet";
        initialized = true;
        return true;
    }

    protected override bool updateAnimUnderlying(in int rdfId, in IMessage target, in Enum newTargetState, in IMessage newTargetConfig, in int framesInNewState) {
        MeshType cacheGroupId = GetCacheGroupId();
        if (newTargetConfig is BulletConfig bulletConfig) {
            switch (cacheGroupId) {
                case MeshType.Circle:
                    if (null == circle2DRenderer) {
                        circle2DRenderer = gameObject.AddComponent<CircleMeshRenderer>();
                    } else {
                        circle2DRenderer = gameObject.GetComponent<CircleMeshRenderer>();
                    }
                    circle2DRenderer.SetRadius(bulletConfig.HitboxHalfSizeX);
                    meshRenderer.sharedMaterial = hitboxMaterial;
                    break;
                case MeshType.Box:
                    if (null == box2DRenderer) {
                        box2DRenderer = gameObject.AddComponent<BoxMeshRenderer>();
                    } else {
                        box2DRenderer = gameObject.GetComponent<BoxMeshRenderer>();
                    }
                    box2DRenderer.SetHalfExtent(bulletConfig.HitboxHalfSizeX, bulletConfig.HitboxHalfSizeY);
                    meshRenderer.sharedMaterial = hitboxMaterial;
                    break;
                case MeshType.Capsule:
                    break;
            }
        } else if (target is CharacterDownsync chd && newTargetConfig is CharacterConfig chConfig && newTargetState is CharacterState newChState) {
            if (0 < chConfig.Parts.Count) {
                cleanupSinglePartRenderers();
                renderParts(chd, newChState, chConfig);
            } else {
                cleanupPartRenderers();
                if (null == capsule2DRenderer) {
                    capsule2DRenderer = gameObject.AddComponent<CapsuleMeshRenderer>();
                } else {
                    capsule2DRenderer = gameObject.GetComponent<CapsuleMeshRenderer>();
                }
                float capsuleRadius = 0, capsuleHalfHeight = 0;
                calcChdShape(chd, newChState, chConfig, out capsuleRadius, out capsuleHalfHeight);
                capsule2DRenderer.SetRadiusAndHalfHeight(capsuleRadius, capsuleHalfHeight);
                meshRenderer.sharedMaterial = hurtboxMateria;
            }
        }

        return true;
    }

    private void renderParts(in CharacterDownsync chd, in CharacterState newChState, in CharacterConfig chConfig) {
        while (partNodes.Count < chConfig.Parts.Count) {
            var go = new GameObject("Part_" + partNodes.Count);
            go.transform.SetParent(transform, false);
            partNodes.Add(go);
        }
        while (partNodes.Count > chConfig.Parts.Count) {
            Destroy(partNodes[partNodes.Count - 1]);
            partNodes.RemoveAt(partNodes.Count - 1);
        }

        // The engine rotates the compound body by the facing quaternion ("SetPositionAndRotation" with the clamped
        // turnback), so the joint offsets must be mirrored the same way or the debug boxes land on the wrong side.
        facingQHolder.Set(chd.QX, chd.QY, chd.QZ, chd.QW);
        Vector3 chdFacing = facingQHolder * facingHolder;
        float facingSign = (0 > chdFacing.x) ? -1f : 1f;

        float capsuleRadius = 0, capsuleHalfHeight = 0;
        calcChdShape(chd, newChState, chConfig, out capsuleRadius, out capsuleHalfHeight);

        for (int i = 0; i < chConfig.Parts.Count; i++) {
            var part = chConfig.Parts[i];
            var node = partNodes[i];

            if (part.IsCoreCapsule) {
                var capsule = node.GetComponent<CapsuleMeshRenderer>();
                if (null == capsule) capsule = node.AddComponent<CapsuleMeshRenderer>();
                capsule.SetRadiusAndHalfHeight(capsuleRadius, capsuleHalfHeight);
                node.transform.localRotation = Quaternion.identity;
                node.transform.localPosition = new Vector3(0, chConfig.CoreCapsuleOffsetY, 0);
            } else {
                var box = node.GetComponent<BoxMeshRenderer>();
                if (null == box) box = node.AddComponent<BoxMeshRenderer>();
                box.SetHalfExtent(part.BoxHalfSizeX, part.BoxHalfSizeY);
                node.transform.localRotation = new Quaternion(part.BaseQX, part.BaseQY, part.BaseQZ, part.BaseQW);
                node.transform.localPosition = new Vector3(
                    facingSign * (part.JointOffsetX + part.ShapeOffsetX),
                    part.JointOffsetY + part.ShapeOffsetY,
                    part.JointOffsetZ + part.ShapeOffsetZ);
            }

            var partRenderer = node.GetComponent<MeshRenderer>();
            partRenderer.sortingLayerName = "EmittingBullet";
            partRenderer.sharedMaterial = (part.IsCoreCapsule || CharacterPartKind.CpkHurtbox == part.Kind ? hurtboxMateria : hitboxMaterial);
        }
    }

    private void cleanupSinglePartRenderers() {
        if (null != capsule2DRenderer) { Destroy(capsule2DRenderer); capsule2DRenderer = null; }
        if (null != box2DRenderer) { Destroy(box2DRenderer); box2DRenderer = null; }
        if (null != meshFilter) meshFilter.mesh = new Mesh { };
    }

    private void cleanupPartRenderers() {
        for (int i = 0; i < partNodes.Count; i++) {
            Destroy(partNodes[i]);
        }
        partNodes.Clear();
    }

    void calcChdShape(in CharacterDownsync chd, in CharacterState chState, in CharacterConfig cc, out float outCapsuleRadius, out float outCapsuleHalfHeight) {
        switch (chState) {
            case CharacterState.LayDown1:
            case CharacterState.GetUp1:
                outCapsuleRadius = cc.LayDownCapsuleRadius;
                outCapsuleHalfHeight = cc.LayDownCapsuleHalfHeight;
                break;
            case CharacterState.Dying:
                outCapsuleRadius = cc.DyingCapsuleRadius;
                outCapsuleHalfHeight = cc.DyingCapsuleHalfHeight;
                break;
            case CharacterState.BlownUp1:
            case CharacterState.InAirIdle1NoJump:
            case CharacterState.InAirIdle1ByJump:
            case CharacterState.InAirIdle2ByJump:
            case CharacterState.InAirIdle1ByWallJump:
            case CharacterState.InAirWalking:
            case CharacterState.InAirAtk1:
            case CharacterState.OnWallIdle1:
            case CharacterState.OnWallAtk1:
            case CharacterState.Sliding:
            case CharacterState.Dashing:
                outCapsuleRadius = cc.ShrinkedCapsuleRadius;
                outCapsuleHalfHeight = cc.ShrinkedCapsuleHalfHeight;
                break;
            case CharacterState.Dimmed:
                if (0 != cc.DimmedCapsuleRadius && 0 != cc.DimmedCapsuleHalfHeight) {
                    outCapsuleRadius = cc.DimmedCapsuleRadius;
                    outCapsuleHalfHeight = cc.DimmedCapsuleHalfHeight;
                } else {
                    outCapsuleRadius = cc.CapsuleRadius;
                    outCapsuleHalfHeight = cc.CapsuleHalfHeight;
                }
                break;
            case CharacterState.InAirIdle1BySlipJump:
                outCapsuleRadius = cc.ShrinkedCapsuleRadius * PbPrimitivesOverride.Instance.getUnderlying().DefaultSlipjumpXShrinkFactor;
                outCapsuleHalfHeight = cc.ShrinkedCapsuleHalfHeight;
                break;
            case CharacterState.CrouchIdle1:
            case CharacterState.CrouchAtk1:
            case CharacterState.CrouchAtked1:
                outCapsuleRadius = cc.ShrinkedCapsuleRadius;
                outCapsuleHalfHeight = cc.ShrinkedCapsuleHalfHeight * PbPrimitivesOverride.Instance.getUnderlying().DefaultCrouchingYShrinkFactor;
                break;
            case CharacterState.Atked1:
                if (0 == chd.GroundUd) {
                    outCapsuleRadius = cc.ShrinkedCapsuleRadius;
                    outCapsuleHalfHeight = cc.ShrinkedCapsuleHalfHeight;
                } else {
                    outCapsuleRadius = cc.CapsuleRadius;
                    outCapsuleHalfHeight = cc.CapsuleHalfHeight;
                }
                break;
            default:
                outCapsuleRadius = cc.CapsuleRadius;
                outCapsuleHalfHeight = cc.CapsuleHalfHeight;
                break;
        }
    }

}
