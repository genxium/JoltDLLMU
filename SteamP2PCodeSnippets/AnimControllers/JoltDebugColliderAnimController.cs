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
    private readonly List<GameObject> trapSectionNodes = new List<GameObject>();
    private readonly List<GameObject> trapExtraColliderNodes = new List<GameObject>();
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
        if (!(target is Trap)) {
            cleanupTrapSectionRenderers();
        }
        if (newTargetConfig is BulletConfig bulletConfig) {
            if (target is Bullet bullet) {
                // Match JoltBulletAnimController: bullet.Q is the world rotation of the hit shape.
                // The position already comes from bullet.X/Y (the rotated box center for spin Melee).
                transform.localRotation = new Quaternion(bullet.QX, bullet.QY, bullet.QZ, bullet.QW);
            }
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
        } else if (target is Trap trap && newTargetConfig is TrapConfigFromTiled trapConfig) {
            cleanupPartRenderers();
            if (null == box2DRenderer) {
                box2DRenderer = gameObject.AddComponent<BoxMeshRenderer>();
            } else {
                box2DRenderer = gameObject.GetComponent<BoxMeshRenderer>();
            }

            float halfW = trapConfig.BoxHalfSizeX;
            float halfH = trapConfig.BoxHalfSizeY;
            Vector3 localCenter = Vector3.zero;
            Quaternion localRot = Quaternion.identity;
            var collidingOverride = trapConfig.CollidingSectionOverride;
            if (null != collidingOverride && collidingOverride.IsBox && 0 < collidingOverride.Points.Count) {
                float minX = float.MaxValue, maxX = float.MinValue;
                float minY = float.MaxValue, maxY = float.MinValue;
                foreach (var point in collidingOverride.Points) {
                    if (point.X < minX) minX = point.X;
                    if (point.X > maxX) maxX = point.X;
                    if (point.Y < minY) minY = point.Y;
                    if (point.Y > maxY) maxY = point.Y;
                }
                localCenter = new Vector3(0.5f * (minX + maxX), 0.5f * (minY + maxY), 0f);
                halfW = 0.5f * (maxX - minX);
                halfH = 0.5f * (maxY - minY);
                localRot = new Quaternion(collidingOverride.BoxQX, collidingOverride.BoxQY, collidingOverride.BoxQZ, collidingOverride.BoxQW);
            }
            box2DRenderer.SetHalfExtent(halfW, halfH);
            Quaternion trapQ = new Quaternion(trap.QX, trap.QY, trap.QZ, trap.QW);
            transform.localRotation = trapQ * localRot;
            transform.position += trapQ * localCenter;
            meshRenderer.sharedMaterial = hurtboxMateria;

            var sections = trapConfig.DamageProvidingSections;
            while (trapSectionNodes.Count < sections.Count) {
                var sectionNode = new GameObject("TrapDamageSection_" + trapSectionNodes.Count);
                sectionNode.transform.SetParent(transform, false);
                trapSectionNodes.Add(sectionNode);
            }
            while (trapSectionNodes.Count > sections.Count) {
                var obsolete = trapSectionNodes[trapSectionNodes.Count - 1];
                trapSectionNodes.RemoveAt(trapSectionNodes.Count - 1);
                Destroy(obsolete);
            }
            Quaternion invMainRot = Quaternion.Inverse(localRot);
            for (int i = 0; i < sections.Count; i++) {
                var section = sections[i];
                var node = trapSectionNodes[i];
                var sectionBox = node.GetComponent<BoxMeshRenderer>();
                if (null == sectionBox) sectionBox = node.AddComponent<BoxMeshRenderer>();
                if (null == section || !section.IsBox || 0 >= section.Points.Count) {
                    node.SetActive(false);
                    continue;
                }
                float minX = float.MaxValue, maxX = float.MinValue;
                float minY = float.MaxValue, maxY = float.MinValue;
                foreach (var point in section.Points) {
                    if (point.X < minX) minX = point.X;
                    if (point.X > maxX) maxX = point.X;
                    if (point.Y < minY) minY = point.Y;
                    if (point.Y > maxY) maxY = point.Y;
                }
                Vector3 sectionCenter = new Vector3(0.5f * (minX + maxX), 0.5f * (minY + maxY), 0f);
                sectionBox.SetHalfExtent(0.5f * (maxX - minX), 0.5f * (maxY - minY));
                node.transform.localPosition = invMainRot * (sectionCenter - localCenter);
                node.transform.localRotation = invMainRot * new Quaternion(section.BoxQX, section.BoxQY, section.BoxQZ, section.BoxQW);
                node.SetActive(true);
                var sectionRenderer = node.GetComponent<MeshRenderer>();
                if (null != sectionRenderer) {
                    sectionRenderer.sortingLayerName = "EmittingBullet";
                    sectionRenderer.sortingOrder = 0;
                    sectionRenderer.sharedMaterial = hitboxMaterial;
                }
            }

            // Standable pieces attached to the dynamic trap body (e.g. the carousel base/dome).
            var extraSections = trapConfig.ExtraCollidingSections;
            while (trapExtraColliderNodes.Count < extraSections.Count) {
                var extraNode = new GameObject("TrapExtraCollider_" + trapExtraColliderNodes.Count);
                extraNode.transform.SetParent(transform, false);
                trapExtraColliderNodes.Add(extraNode);
            }
            while (trapExtraColliderNodes.Count > extraSections.Count) {
                var obsolete = trapExtraColliderNodes[trapExtraColliderNodes.Count - 1];
                trapExtraColliderNodes.RemoveAt(trapExtraColliderNodes.Count - 1);
                Destroy(obsolete);
            }
            for (int i = 0; i < extraSections.Count; i++) {
                var extra = extraSections[i];
                var node = trapExtraColliderNodes[i];
                var extraBox = node.GetComponent<BoxMeshRenderer>();
                if (null == extraBox) extraBox = node.AddComponent<BoxMeshRenderer>();
                if (null == extra || 0 >= extra.Points.Count) {
                    node.SetActive(false);
                    continue;
                }
                float minX = float.MaxValue, maxX = float.MinValue;
                float minY = float.MaxValue, maxY = float.MinValue;
                foreach (var point in extra.Points) {
                    if (point.X < minX) minX = point.X;
                    if (point.X > maxX) maxX = point.X;
                    if (point.Y < minY) minY = point.Y;
                    if (point.Y > maxY) maxY = point.Y;
                }
                Vector3 extraCenter = new Vector3(0.5f * (minX + maxX), 0.5f * (minY + maxY), 0f);
                extraBox.SetHalfExtent(0.5f * (maxX - minX), 0.5f * (maxY - minY));
                node.transform.localPosition = invMainRot * (extraCenter - localCenter);
                node.transform.localRotation = invMainRot * (extra.IsBox ? new Quaternion(extra.BoxQX, extra.BoxQY, extra.BoxQZ, extra.BoxQW) : Quaternion.identity);
                node.SetActive(true);
                var extraRenderer = node.GetComponent<MeshRenderer>();
                if (null != extraRenderer) {
                    extraRenderer.sortingLayerName = "EmittingBullet";
                    extraRenderer.sortingOrder = 0;
                    extraRenderer.sharedMaterial = hurtboxMateria;
                }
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

    private void cleanupTrapSectionRenderers() {
        for (int i = 0; i < trapSectionNodes.Count; i++) {
            Destroy(trapSectionNodes[i]);
        }
        trapSectionNodes.Clear();
        for (int i = 0; i < trapExtraColliderNodes.Count; i++) {
            Destroy(trapExtraColliderNodes[i]);
        }
        trapExtraColliderNodes.Clear();
    }

    /*
    The capsule rule lives in the engine ("APP_CalcChdDerivedConfig"), including the multipart branch that pins the
    capsule to the core torso part -- a local copy here had drifted and drew the wrong shape for multipart characters.
    */
    void calcChdShape(in CharacterDownsync chd, in CharacterState chState, in CharacterConfig cc, out float outCapsuleRadius, out float outCapsuleHalfHeight) {
        Bindings.APP_CalcChdDerivedConfig(cc.SpeciesId, (int)chState, chd.GroundUd, chd.SkillTreeState, out outCapsuleRadius, out outCapsuleHalfHeight, out _, out _);
    }

}
