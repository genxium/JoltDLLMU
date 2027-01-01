using JoltCSharp;
using jtshared;
using System;
using System.Collections.Generic;
using TMPro;
using UnityEngine;
using static JoltCSharp.PbPrimitivesOverride;

public class JoltBulletAnimController : AbstractCacheableAnimNode<Bullet, BulletState, BulletConfig, string> {
    public JoltBulletAnimController() {
        SetUd(PbPrimitivesOverride.Instance.getUnderlying().TerminatingBulletId);
        SetCacheGroupId("");
    }

    private string MATERIAL_REF_THICKNESS = "_Thickness";
    private const float ANCHOR_DAMAGE_DEALED_INDICATOR_H = 10f / DEFAULT_PIXELS_PER_UNIT;
    private const float MAX_DAMAGE_INDICATOR_H = 20f / DEFAULT_PIXELS_PER_UNIT;
    private const int MAX_DAMAGE_INDICATOR_RDF_CNT = 20;
    private const float INV_MAX_DAMAGE_INDICATOR_RDF_CNT = 1f / MAX_DAMAGE_INDICATOR_RDF_CNT;

    private static Color DAMAGE_FONT_COLOR = new Color(0xDB / 255f, 0x0E / 255f, 0x37 / 255f);
    private static Color HP_HEAL_FONT_COLOR = new Color(0x00 / 255f, 0xFF / 255f, 0x00 / 255f);

    private bool hideDamageIndicator = false;

    public void SetHideDamageIndicator(bool val) {
        hideDamageIndicator = val;
    }

    public GameObject damageDealedIndicatorPrefab;
    public TMP_Text damageDealedIndicator;

    protected static HashSet<string> SUB_CHARACTER_SET = new HashSet<string> {
        "AirJumpRipple",
        "AirDashRipple",
        "SlidingDust",
    };

    protected override bool lazyInit() {
        if (null != lookUpTable && 0 < lookUpTable.Count) return true;
        animator = getMainAnimator();
        if (null == animator) return false;
        spr = GetComponent<SpriteRenderer>();
        if (null == spr) return false;
        if (null != sprDefaultMaterial) {
            spr.material = sprDefaultMaterial; // [WARNING] This assignment creates a copy of the material for the current SpriteRenderer, thus independent from other SpriteRenderers when being updated.
        }
        material = spr.material;
        spr.sortingLayerName = SUB_CHARACTER_SET.Contains(GetCacheGroupId()) ? "SubCharacterBullet" : "EmittingBullet";
        lookUpTable = new Dictionary<BulletState, AnimationClip>();
        foreach (AnimationClip clip in animator.runtimeAnimatorController.animationClips) {
            BulletState blState;
            Enum.TryParse(clip.name, out blState);
            lookUpTable[blState] = clip;
        }

        if (null == damageDealedIndicator) {
            GameObject damageDealedObject = Instantiate(damageDealedIndicatorPrefab, Vector3.zero, Quaternion.identity, this.transform);
            damageDealedIndicator = damageDealedObject.GetComponent<TMP_Text>();
        }
        return true;
    }

    // [Summon] 0-based frame index of the "very dense" peak of "SummonCarrier.aseprite" (f09 out of 25). Used by the
    // "BulletType.Summon" branch below, which must NOT index the clip by "StartupFrames" -- see the note there.
    private const int SUMMON_CARRIER_PEAK_CLIP_FRAME_IDX = 8;

    protected override bool updateAnimUnderlying(in int currRdfId, in Bullet bullet, in BulletState newState, in BulletConfig bulletConfig, in int frameIdxInAnim) {
        /*
        [Summon] A "BulletType.Summon" carrier owns ONE 25-frame clip ("SummonCarrier.aseprite" tag "Vanishing"): a
        blackhole swirl that is mid-dense -> dense on f01-f08, holds the "very dense" plateau on f09-f16, then diffuses
        to empty on f17-f25.

        "StartUp" is NOT an animatable state for it. That phase is the pure DELAY between the cast and this carrier's
        NPC spawn (see "PbSkills.WolverineSummonCarrier*", which staggers the three carriers with
        "SimultaneousMultiHitCnt" + "StartupFrames" 8/30/52), and it is typically LONGER than the whole clip, so
        indexing the clip by "StartupFrames" would clamp "normalizedTime" to 1.0 and park the swirl on its empty last
        frame. Returning false here leaves the node un-updated for that rdf, hence "HideInactiveAnimNodes" retires it,
        and the swirl appears together with its own NPC:
          Active    -> SUMMON_CARRIER_PEAK_CLIP_FRAME_IDX              (the "very dense" peak == the spawn frame)
          Vanishing -> SUMMON_CARRIER_PEAK_CLIP_FRAME_IDX + 1 + framesInVanishing ("diffuse" unwind)
        */
        BulletState clipState = newState;
        int clipFrameIdx = frameIdxInAnim;
        bool traceHit = BulletHitTrace.Watches(bulletConfig.AnimName);
        if (BulletType.Summon == bulletConfig.BType && BulletState.Hit != newState) {
            if (BulletState.StartUp == newState) {
                return false;
            }
            clipState = BulletState.Vanishing;
            if (BulletState.Active == newState) {
                clipFrameIdx = SUMMON_CARRIER_PEAK_CLIP_FRAME_IDX;
            } else { // Vanishing
                clipFrameIdx = SUMMON_CARRIER_PEAK_CLIP_FRAME_IDX + 1 + frameIdxInAnim;
            }
        }
        // Some HitVfx prefabs have an intentionally empty "Hit" tag (e.g. PistolBullet1);
        // for a substituted hit VFX, fall back to that prefab's actual impact burst in "Vanishing".
        if (BulletState.Hit == newState
            && !String.IsNullOrEmpty(bulletConfig.HitVfxAnimName)
            && bulletConfig.AnimName == bulletConfig.HitVfxAnimName) {
            AnimationClip hitClip;
            if ((!lookUpTable.TryGetValue(BulletState.Hit, out hitClip) || null == hitClip || hitClip.length <= 0f)
                && lookUpTable.ContainsKey(BulletState.Vanishing)) {
                clipState = BulletState.Vanishing;
            }
        }

        if (!lookUpTable.ContainsKey(clipState)) {
            return false;
        }
        if (BulletState.Hit == newState) {
            //Debug.Log($"@currRdfId={currRdfId}, bullet.Id={bullet.Id} typed {bulletConfig.BType} in Hit state is FramesInBlState={bullet.FramesInBlState}");
            if (frameIdxInAnim > bulletConfig.HitAnimRdfCnt) {
                if (traceHit) {
                    BulletHitTrace.Warn("hitExpired:" + bullet.Id, "id=" + bullet.Id + " hit VFX expired rdf=" + currRdfId + " framesInState=" + frameIdxInAnim + " > HitAnimRdfCnt=" + bulletConfig.HitAnimRdfCnt + ", node hidden");
                }
                return false;
            }
        }
        if (BulletState.Vanishing == newState) {
            if (frameIdxInAnim > bulletConfig.VanishingAnimRdfCnt) {
                return false;
            }
        }
        bool isHit = (BulletState.Hit == newState);
        bool isVanishing = (BulletState.Vanishing == newState);
        spr.transform.localRotation = new Quaternion(bullet.QX, bullet.QY, bullet.QZ, bullet.QW);
        if (null != damageDealedIndicator) {
            if (!isHit || hideDamageIndicator) {
                damageDealedIndicator.gameObject.SetActive(false);
            } else {
                damageDealedIndicator.gameObject.SetActive(true);
                // The bullet node turns with "bullet.Q*" (aim angle, facing flip, homing), while this popup is
                // HUD text: keep it world-upright and rising straight up instead of inheriting that rotation.
                float indicatorHeight = ANCHOR_DAMAGE_DEALED_INDICATOR_H + MAX_DAMAGE_INDICATOR_H * Mathf.Clamp01(bullet.FramesInBlState * INV_MAX_DAMAGE_INDICATOR_RDF_CNT);
                damageDealedIndicator.gameObject.transform.SetPositionAndRotation(spr.transform.position + Vector3.up * indicatorHeight, Quaternion.identity);
                if (0 < bullet.DamageDealed) {
                    damageDealedIndicator.text = ($"-{bullet.DamageDealed}");
                    if (DAMAGE_FONT_COLOR != damageDealedIndicator.color) {
                        damageDealedIndicator.color = DAMAGE_FONT_COLOR;
                    }
                } else if (0 > bullet.DamageDealed) {
                    damageDealedIndicator.text = ($"+{(-bullet.DamageDealed)}");
                    if (HP_HEAL_FONT_COLOR != damageDealedIndicator.color) {
                        damageDealedIndicator.color = HP_HEAL_FONT_COLOR;
                    }
                } else {
                    damageDealedIndicator.text = "";
                }
            }
        }

        int targetLayer = 0; // We have only 1 layer, i.e. the baseLayer, playing at any time
        int targetClipIdx = 0; // We have only 1 frame anim playing at any time

        var clipInfoList = animator.GetCurrentAnimatorClipInfo(targetLayer);
        var curClip = (0 >= clipInfoList.Length) ? null : clipInfoList[targetClipIdx].clip;
        var targetClip = lookUpTable[clipState];
        bool sameClipName = (null == curClip ? false : targetClip.name.Equals(curClip.name));

        int animLoopingRdfOffset = 0;
        if (BulletState.Active == clipState) {
            animLoopingRdfOffset = bulletConfig.ActiveAnimLoopingRdfOffset;
        }
        if (BulletState.Vanishing == clipState) {
            animLoopingRdfOffset = bulletConfig.VanishingAnimLoopingRdfOffset;
        }

        if (0 == animLoopingRdfOffset) {
            if (sameClipName && (null != curClip && curClip.isLooping)) {
                return true;
            }

            var estimatedSecondsInAnim = PbPrimitivesOverride.Instance.getUnderlying().EstimatedSecondsPerRdf * clipFrameIdx;
            float normalizedTime = (estimatedSecondsInAnim / targetClip.length); // TODO: Anyway to avoid using division here?
            if (1.0f < normalizedTime) {
                normalizedTime = 1.0f;
            }

            animator.Play(targetClip.name, targetLayer, normalizedTime);
        } else {
            var totRdfCnt = (PbPrimitivesOverride.Instance.getUnderlying().BattleDynamicsFps * targetClip.length);
            if (clipFrameIdx > animLoopingRdfOffset) {
                var clipFrameIdxFloat = animLoopingRdfOffset + ((clipFrameIdx - animLoopingRdfOffset) % (totRdfCnt - animLoopingRdfOffset));
                float normalizedTime = (clipFrameIdxFloat / totRdfCnt); // TODO: Anyway to avoid using division here?
                if (1.0f < normalizedTime) {
                    normalizedTime = 1.0f;
                }
                animator.Play(targetClip.name, targetLayer, normalizedTime);
            } else {
                float normalizedTime = (clipFrameIdx / totRdfCnt); // TODO: Anyway to avoid using division here?
                if (1.0f < normalizedTime) {
                    normalizedTime = 1.0f;
                }
                animator.Play(targetClip.name, targetLayer, normalizedTime);
            }
        }

        return true;
    }

    public new void hideSelfCleanUp() {
        if (null != damageDealedIndicator) {
            damageDealedIndicator.transform.localPosition = Vector3.zero;
            SetHideDamageIndicator(true);
        }
    }
}
