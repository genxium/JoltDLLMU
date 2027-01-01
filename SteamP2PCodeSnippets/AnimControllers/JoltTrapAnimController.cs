using JoltCSharp;
using jtshared;
using System;
using System.Collections.Generic;
using UnityEngine;

public class JoltTrapAnimController : AbstractCacheableAnimNode<Trap, TrapState, TrapConfigFromTiled, string> {

    public JoltTrapAnimController() {
        SetUd(PbPrimitivesOverride.Instance.getUnderlying().TerminatingTrapId);
        SetCacheGroupId("");
    }

    protected float absScaleX = 1.0f;
    protected float absScaleY = 1.0f;
    protected bool is3dTrap = false;

    protected override bool lazyInit() {
        if (is3dTrap) return true;
        if (null != lookUpTable && 0 < lookUpTable.Count) return true;
        lookUpTable = new Dictionary<TrapState, AnimationClip>();
        spr = gameObject.GetComponent<SpriteRenderer>();
        if (null == spr) {
            // A mesh-only trap prefab is driven by the Jolt trap transform; it has no clip playback.
            if (null == gameObject.GetComponentInChildren<MeshRenderer>(true)) {
                Debug.LogError($"{identifier()} has neither SpriteRenderer nor MeshRenderer");
                return false;
            }
            is3dTrap = true;
            // The default sorting layer is below the map's Ground/Background sprites, whose depth
            // test would hide the half of a rotated 3D trap that sits behind the z=0 map plane.
            foreach (var meshRend in gameObject.GetComponentsInChildren<Renderer>(true)) {
                meshRend.sortingLayerName = "Trap";
                meshRend.sortingOrder = 0;
            }
            return true;
        }
        animator = getMainAnimator();
        if (null == animator) return false;
        if (null != sprDefaultMaterial) {
            spr.material = sprDefaultMaterial; // [WARNING] This assignment creates a copy of the material for the current SpriteRenderer, thus independent from other SpriteRenderers when being updated.
        }
        material = spr.material;
        spr.sortingLayerName = "Trap";
        if (null == spr) return false;
        foreach (AnimationClip clip in animator.runtimeAnimatorController.animationClips) {
            TrapState trapState;
            Enum.TryParse(clip.name, out trapState);
            lookUpTable[trapState] = clip;
        }
        return true;
    }

    public void SetAbsScale(in float renderBoxHalfWidth, in float renderBoxHalfHeight) {
        if (!lazyInit() || is3dTrap) return;
        if (null != spr.sprite) {
            Vector4 spriteBorder = spr.sprite.border;
            if (0f < spriteBorder.x || 0f < spriteBorder.y || 0f < spriteBorder.z || 0f < spriteBorder.w) {
                // A bordered sprite opts into tiled rendering so long conveyor belts keep their end caps
                // and repeat the belt texture instead of stretching it with the root scale.
                spr.drawMode = SpriteDrawMode.Tiled;
                spr.tileMode = SpriteTileMode.Continuous;
                spr.size = new Vector2(2.0f * renderBoxHalfWidth, 2.0f * renderBoxHalfHeight);
                absScaleX = 1.0f;
                absScaleY = 1.0f;
                return;
            }
        }
        absScaleX = 2.0f * renderBoxHalfWidth / spr.size.x;
        absScaleY = 2.0f * renderBoxHalfHeight / spr.size.y;
    }

    protected override bool updateAnimUnderlying(in int currRdfId, in Trap currTrap, in TrapState newState, in TrapConfigFromTiled insConfig, in int frameIdxInAnim) {
        facingQ.Set(currTrap.QX, currTrap.QY, currTrap.QZ, currTrap.QW);
        if (is3dTrap) {
            this.gameObject.transform.localRotation = facingQ;
            return true;
        }
        if (!lookUpTable.ContainsKey(newState)) {
            if (TrapState.TpDeactivated == newState) {
                spr.enabled = false;
                return true;
            }
            return false;
        }
        if (!spr.enabled) {
            spr.enabled = true;
        }

        Vector3 trapFacing = facingQ * Vector3.right;

        if (insConfig.AllowsRotationFromPhySys) {
            this.gameObject.transform.localRotation = facingQ;
            scaleHolder.Set(+absScaleX, absScaleY, this.gameObject.transform.localScale.z);
            this.gameObject.transform.localScale = scaleHolder;
        } else {
            if (0 > trapFacing.x) {
                scaleHolder.Set(-absScaleX, absScaleY, this.gameObject.transform.localScale.z);
                this.gameObject.transform.localScale = scaleHolder;
            } else if (0 < trapFacing.x) {
                scaleHolder.Set(+absScaleX, absScaleY, this.gameObject.transform.localScale.z);
                this.gameObject.transform.localScale = scaleHolder;
            }
        }

        int targetLayer = 0; // We have only 1 layer, i.e. the baseLayer, playing at any time
        int targetClipIdx = 0; // We have only 1 frame anim playing at any time
        var curClip = animator.GetCurrentAnimatorClipInfo(targetLayer)[targetClipIdx].clip;
        var targetClip = lookUpTable[newState];
        float normalizedFromTime = (frameIdxInAnim / (targetClip.frameRate * targetClip.length)); // TODO: Anyway to avoid using division here?
        // Persistent trap states such as BossDoor TpActivated keep counting frames forever. A non-looping
        // close animation must hold its last frame instead of wrapping normalizedTime past 1 and reopening
        // visually while the door's collision stays solid.
        if (!targetClip.isLooping && 1.0f < normalizedFromTime) {
            normalizedFromTime = 1.0f;
        }
        animator.Play(targetClip.name, targetLayer, normalizedFromTime);

        return true;
    }
}
