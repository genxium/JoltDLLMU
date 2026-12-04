using JoltCSharp;
using jtshared;
using System;
using System.Collections.Generic;
using UnityEngine;

public class JoltPickableAnimController : AbstractCacheableAnimNode<Pickable, PickableState, PickableConfig, uint> {

    public JoltPickableAnimController() {
        SetUd(PbPrimitivesOverride.Instance.getUnderlying().TerminatingPickableId);
        SetCacheGroupId(PbPrimitivesOverride.Instance.getUnderlying().Pkts.None);
    }

    protected override bool lazyInit() {
        if (null != lookUpTable && 0 < lookUpTable.Count) return true;
        lookUpTable = new Dictionary<PickableState, AnimationClip>();
        animator = getMainAnimator();
        if (null == animator) return false;
        spr = gameObject.GetComponent<SpriteRenderer>();
        if (null != sprDefaultMaterial) {
            spr.material = sprDefaultMaterial; // [WARNING] This assignment creates a copy of the material for the current SpriteRenderer, thus independent from other SpriteRenderers when being updated.
        }
        material = spr.material;
        spr.sortingLayerName = "Pickable";
        if (null == spr) return false;
        // The authored scale of the pickable prefab; "applyIdleFlourish" pulses AROUND it rather than assuming 1:1.
        baseScale = transform.localScale;
        foreach (AnimationClip clip in animator.runtimeAnimatorController.animationClips) {
            PickableState pkState;
            Enum.TryParse(clip.name, out pkState);
            lookUpTable[pkState] = clip;
        }
        return true;
    }

    protected override bool updateAnimUnderlying(in int currRdfId, in Pickable currPickable, in PickableState newState, in PickableConfig insConfig, in int frameIdxInAnim) {
        var effNewState = newState;
        if (!lookUpTable.ContainsKey(newState)) {
            effNewState = PickableState.Pidle;
        }

        int targetLayer = 0; // We have only 1 layer, i.e. the baseLayer, playing at any time
        int targetClipIdx = 0; // We have only 1 frame anim playing at any time
        var curClip = animator.GetCurrentAnimatorClipInfo(targetLayer)[targetClipIdx].clip;
        var targetClip = lookUpTable[effNewState];
        float normalizedFromTime = (frameIdxInAnim / (targetClip.frameRate * targetClip.length)); // TODO: Anyway to avoid using division here?
        animator.Play(targetClip.name, targetLayer, normalizedFromTime);

        applyIdleFlourish(currRdfId, currPickable, insConfig, effNewState);

        return true;
    }

    /////////////////////////////////////////////////////////////////////////////////////////
    // Idle "vividness" for the collectables.
    //
    // Once a "Coin"/"DragonCrystal" comes to rest it reads as a dead still image: its "Pidle" clip only
    // swaps sprites (the imported clips carry no transform curves at all, verify with
    // "AnimationUtility.GetCurveBindings"/"GetObjectReferenceCurveBindings"), so nothing on screen moves.
    //
    // A sprite cannot really "rotate about the Y axis", so this uses the standard 2D substitute -- a
    // horizontal SQUASH cycle, i.e. the coin face turning away and coming back, exactly what a
    // Mario-style coin does -- plus a small BREATHING pulse on both axes. Each pickable gets a phase
    // offset derived from its id, so a row of coins does not pulse in lockstep.
    //
    // The phase is driven by "currRdfId" (like the sprite clip a few lines above) instead of "Time.time",
    // so the flourish freezes together with the battle clock instead of drifting on wall-clock time.
    //
    // [REMINDER] Pure presentation: the node's "Transform.localScale" is never uploaded to the C++ battle
    // (pickups are resolved by the Jolt hurtbox), hence this cannot affect any RenderFrame, the rollback
    // replay, or the addressables/caching behaviour. No other code writes a pickable node's "localScale"
    // either (the map controller only ever sets its position), and the authored scale is kept as
    // "baseScale" so a prefab that is not authored at 1:1 still pulses around its own size.
    /////////////////////////////////////////////////////////////////////////////////////////
    private const float IDLE_SPIN_HZ = 0.9f;            // full "front -> edge -> front" cycles per second
    private const float IDLE_BREATHE_HZ = 0.45f;
    private const float IDLE_BREATHE_AMPLITUDE = 0.07f; // +/- 7% on both axes
    private const float IDLE_MIN_SQUASH = 0.18f;        // never collapse the face completely, it would read as a flicker

    private Vector3 baseScale = Vector3.one;

    private void applyIdleFlourish(in int currRdfId, in Pickable currPickable, in PickableConfig insConfig, in PickableState effState) {
        var pkts = PbPrimitivesOverride.Instance.getUnderlying().Pkts;
        bool shouldFlourish = (pkts.Coin == insConfig.PickupType || pkts.DragonCrystal == insConfig.PickupType);
        if (!shouldFlourish || PickableState.Pidle != effState) {
            if (transform.localScale != baseScale) transform.localScale = baseScale;
            return;
        }

        // Deterministic per-pickable phase in [0, 1).
        float phase = ((currPickable.Id * 2654435761u) & 0xFFFFu) / 65536f;
        float phaseRad = phase * 2f * Mathf.PI;
        float nowSec = currRdfId / (float)PbPrimitivesOverride.BATTLE_DYNAMICS_FPS;
        float nowRad = nowSec * 2f * Mathf.PI;
        float spin = Mathf.Cos(nowRad * IDLE_SPIN_HZ + phaseRad);
        float breathe = 1f + IDLE_BREATHE_AMPLITUDE * Mathf.Sin(nowRad * IDLE_BREATHE_HZ + phaseRad);
        scaleHolder.Set(baseScale.x * Mathf.Max(Mathf.Abs(spin), IDLE_MIN_SQUASH) * breathe, baseScale.y * breathe, baseScale.z);
        transform.localScale = scaleHolder;
    }
}
