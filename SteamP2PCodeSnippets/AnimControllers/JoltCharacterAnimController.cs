using JoltCSharp;
using jtshared;
using System;
using System.Collections.Generic;
using System.Collections.Immutable;
using UnityEngine;
using static jtshared.CharacterState;

public class JoltCharacterAnimController : AbstractCacheableAnimNode<CharacterDownsync, CharacterState, CharacterConfig, uint> {
    public JoltCharacterAnimController() {
        SetUd(PbPrimitivesOverride.Instance.getUnderlying().TerminatingCharacterId);
        SetCacheGroupId(PbPrimitivesOverride.Instance.getUnderlying().ChSpecies.None);
    }

    private const int TARGET_LAYER = 0; // We have only 1 layer, i.e. the baseLayer, playing at any time

    private string MATERIAL_REF_FLASH_INTENSITY = "_FlashIntensity";
    private const float DODGE_FLASH_INTENSITY = 1.0f;
    // Fraction of the dodge window spent ramping up, and the same at the end; the middle stays at full intensity.
    private const float DODGE_FLASH_RAMP = 0.2f;
    // Extra silhouette size at full flash, as a multiplier offset (0.12 = 12% bigger). The flash alone competes against the HDR "_Color" (3.5),
    // so a size pop is what makes the cue register even when the added white is relatively small.
    private const float DODGE_POP_SCALE = 0.12f;
    // Latched while the size pop is applied, so it is undone exactly once when the dodge ends.
    private bool dodgePopApplied = false;
    private float DAMAGED_FLASH_INTENSITY = 0.4f;
    private static int DAMAGED_FLASH_SCALE_FRAMES = 2;
    private static int DEFAULT_FRAMES_TO_FLASH_DAMAGED = (PbPrimitivesOverride.Instance.getUnderlying().DefaultFramesToShowDamaged >> DAMAGED_FLASH_SCALE_FRAMES);
    private static int DEFAULT_FRAMES_TO_SHOW_DAMAGED_REDUCTION = (PbPrimitivesOverride.Instance.getUnderlying().DefaultFramesToShowDamaged - DEFAULT_FRAMES_TO_FLASH_DAMAGED);

    public static ImmutableDictionary<uint, Color> ELE_DAMAGED_COLOR = ImmutableDictionary.Create<uint, Color>()
       .Add(PbPrimitivesOverride.Instance.getUnderlying().Elets.None, Color.white)
       .Add(PbPrimitivesOverride.Instance.getUnderlying().Elets.Fire, new Color(191 / 255f, 5 / 255f, 0 / 255f))
       .Add(PbPrimitivesOverride.Instance.getUnderlying().Elets.Thunder, new Color(191 / 255f, 171 / 255f, 43 / 255f))
       ;

    private bool hasIdle1Charging = false;
    private bool hasWalkingCharging = false;
    private bool hasOnWallCharging = false;
    private bool hasInAirIdleCharging = false;
    private bool hasCrouchCharging = false;

    // [NEGATIVE "LoopingChStates"] First post-impact "framesInNewState" of the state being played, see "updateAnimUnderlying".
    // -1 means "not in the post-impact phase".
    private int impactAnchorRdf = -1;

    // [AIM] Optional per-species arm child driven by "CharacterDownsync.aiming_q", see "syncAimingArm".
    // The arm sprite's pivot is authored at the shoulder, so the AimingPivot sits at the shoulder in character
    // local space and the arm child sits at local zero; rotating the pivot aims the arm around the shoulder.
    private Transform aimingPivot = null;
    private SpriteRenderer aimingArmSr = null;
    private bool aimingArmTried = false;
    // Only these species own a "JoltChPrefabs/<SpeciesName>Arm" Sprite addressable. Probing an unregistered
    // address makes Addressables log an "InvalidKeyException" (from "AsyncOperationBase.Complete", not catchable).
    private static readonly HashSet<string> SPECIES_WITH_AIMING_ARM = new HashSet<string> { "BlackShooter2" };
    private const float AIM_SHOULDER_X = 0.0f, AIM_SHOULDER_Y = 0.46875f;

    private void syncAimingArm(in CharacterConfig chConfig, in CharacterDownsync chd) {
        if (!SPECIES_WITH_AIMING_ARM.Contains(chConfig.SpeciesName)) { aimingArmTried = true; return; }
        if (!aimingArmTried) {
            aimingArmTried = true;
            Sprite armSprite = null;
            try {
                armSprite = UnityEngine.AddressableAssets.Addressables.LoadAssetAsync<Sprite>($"JoltChPrefabs/{chConfig.SpeciesName}Arm").WaitForCompletion();
            } catch (System.Exception) {
                // a species without a "<SpeciesName>Arm" addressable simply has no aiming arm
            }
            if (null != armSprite) {
                var pivotGo = new GameObject("AimingPivot");
                aimingPivot = pivotGo.transform;
                aimingPivot.SetParent(transform, false);
                aimingPivot.localPosition = new Vector3(AIM_SHOULDER_X, AIM_SHOULDER_Y, 0f);
                var armGo = new GameObject("AimingArm");
                armGo.transform.SetParent(aimingPivot, false);
                armGo.transform.localPosition = Vector3.zero;
                aimingArmSr = armGo.AddComponent<SpriteRenderer>();
                aimingArmSr.sprite = armSprite;
                aimingArmSr.color = Color.white;
                if (null != spr) { aimingArmSr.sortingLayerName = "Character"; aimingArmSr.sortingOrder = spr.sortingOrder + 1; }
            }
        }
        if (null == aimingPivot) return;
        // [AIM] The pivot sits at the shoulder and only the arm ROTATES with the aim, which keeps it attached to the
        // torso. The parent mirrors with scale.x = -1 when facing left, so under a flipped parent a local angle "a"
        // renders as world direction (-cos a, sin a); the X negation below compensates. The ray's start is snapped to
        // this arm's muzzle by the map controller (see "TryGetAimingMuzzleWorld").
        Vector3 facingDir = facingQ * Vector3.right;
        Quaternion aimingQ = new Quaternion(chd.AimingQX, chd.AimingQY, chd.AimingQZ, chd.AimingQW);
        Vector3 worldAimDir = 0 != chd.LockingOnUd ? aimingQ * facingDir : facingDir;
        bool facingLeft = 0 > facingDir.x;
        float localAngle = Mathf.Atan2(worldAimDir.y, facingLeft ? -worldAimDir.x : worldAimDir.x) * Mathf.Rad2Deg;
        aimingPivot.localRotation = Quaternion.Euler(0f, 0f, localAngle);
        aimingPivot.localScale = Vector3.one;
        if (null != aimingArmSr) aimingArmSr.flipX = false;
    }

    // Muzzle tip in the arm sprite's pivot-relative pixel space: (17, -1) px for the 29x19 "BlackShooter2Arm".
    private const float AIM_MUZZLE_OFFSET_PX_X = 17f, AIM_MUZZLE_OFFSET_PX_Y = -1f;

    /// <summary>
    /// World position of the aiming arm's muzzle, used by the map controller to snap the engine-emitted aiming ray's
    /// START point onto the arm (the engine rotates its bullet offset around the feet, not the shoulder, so the two
    /// drift apart whenever the aim is angled). Returns false when this character has no aiming arm.
    /// </summary>
    public bool TryGetAimingMuzzleWorld(out Vector3 muzzle) {
        muzzle = Vector3.zero;
        if (null == aimingArmSr || null == aimingArmSr.sprite) return false;
        float ppu = 0 < aimingArmSr.sprite.pixelsPerUnit ? aimingArmSr.sprite.pixelsPerUnit : 32f;
        muzzle = aimingArmSr.transform.TransformPoint(new Vector3(AIM_MUZZLE_OFFSET_PX_X / ppu, AIM_MUZZLE_OFFSET_PX_Y / ppu, 0f));
        return true;
    }

    protected static HashSet<CharacterState> INTERRUPT_WAIVE_SET = new HashSet<CharacterState> {
        Idle1,
        Atk1Charging,
        CrouchAtk1Charging,
        Walking,
        WalkingAtk1Charging,
        InAirWalkingAtk1Charging,
        InAirWalking,
        OnWallIdle1,
        Def1Broken,
    };

    public Material GetMaterial() {
        if (!lazyInit()) return null;
        return material;
    }

    protected override bool lazyInit() {
        if (null != lookUpTable && 0 < lookUpTable.Count) return true;
        animator = getMainAnimator();
        if (null == animator) { UnityEngine.Debug.LogError($"[DIAG] lazyInit: no Animator on '{name}'"); return false; }
        spr = GetComponent<SpriteRenderer>();
        if (null == spr) { UnityEngine.Debug.LogError($"[DIAG] lazyInit: no SpriteRenderer on '{name}'"); return false; }
        if (null == animator.runtimeAnimatorController) { UnityEngine.Debug.LogError($"[DIAG] lazyInit: Animator has NO controller on '{name}'"); return false; }
        if (null != sprDefaultMaterial) {
            spr.material = sprDefaultMaterial; // [WARNING] This assignment creates a copy of the material for the current SpriteRenderer, thus independent from other SpriteRenderers when being updated.
        }
        material = spr.material;
        spr.sortingLayerName = "Character";
        lookUpTable = new Dictionary<CharacterState, AnimationClip>();
        foreach (AnimationClip clip in animator.runtimeAnimatorController.animationClips) {
            CharacterState chState;
            Enum.TryParse(clip.name, out chState);
            switch (chState) {
                case Atk1Charging:
                    hasIdle1Charging = true;
                    break;
                case WalkingAtk1Charging:
                    hasWalkingCharging = true;
                    break;
                case OnWallAtk1Charging:
                    hasOnWallCharging = true;
                    break;
                case InAirAtk1Charging:
                    hasInAirIdleCharging = true;
                    break;
                case CrouchAtk1Charging:
                    hasCrouchCharging = true;
                    break;
                default:
                    break;
            }
            lookUpTable[chState] = clip;
        }
        if (0 == lookUpTable.Count) {
            var names = "";
            foreach (AnimationClip clip in animator.runtimeAnimatorController.animationClips) names += clip.name + ",";
            UnityEngine.Debug.LogError($"[DIAG] lazyInit: no CharacterState clips on '{name}', clips=[{names}]");
        }
        if (!lookUpTable.ContainsKey(AdhocBomb) && lookUpTable.ContainsKey(Atk1)) {
            lookUpTable[AdhocBomb] = lookUpTable[Atk1];
        }
        return true;
    }

    protected override bool updateAnimUnderlying(in int rdfId, in CharacterDownsync rdfCharacter, in CharacterState newCharacterState, in CharacterConfig chConfig, in int framesInNewState) {
        // [WARNING] Being frozen might invoke this function with "newCharacterState != rdfCharacter.ChState" 

        // As this function might be called after many frames of a rollback, it's possible that the playing animation was predicted, different from "prevRdfCharacter.CharacterState" but same as "newCharacterState". More granular checks are needed to determine whether we should interrupt the playing animation.
        facingQ.Set(rdfCharacter.QX, rdfCharacter.QY, rdfCharacter.QZ, rdfCharacter.QW);
        syncAimingArm(chConfig, rdfCharacter);
        Vector3 chdFacing = facingQ * Vector3.right;

        if (0 > chdFacing.x) {
            scaleHolder.Set(-1.0f, 1.0f, this.gameObject.transform.localScale.z);
            this.gameObject.transform.localScale = scaleHolder;
        } else if (0 < chdFacing.x) {
            scaleHolder.Set(+1.0f, 1.0f, this.gameObject.transform.localScale.z);
            this.gameObject.transform.localScale = scaleHolder;
        }

        if (OnWallIdle1 == newCharacterState || OnWallAtk1 == newCharacterState) {
            if (0 < chdFacing.x) {
                scaleHolder.Set(-1.0f, 1.0f, this.gameObject.transform.localScale.z);
                this.gameObject.transform.localScale = scaleHolder;
            } else {
                scaleHolder.Set(+1.0f, 1.0f, this.gameObject.transform.localScale.z);
                this.gameObject.transform.localScale = scaleHolder;
            }
        }

        float flashIntensity = 0;
        var remainingFramesToFlash = (rdfCharacter.DamagedHintRdfCountdown > DEFAULT_FRAMES_TO_SHOW_DAMAGED_REDUCTION) ? (rdfCharacter.DamagedHintRdfCountdown - DEFAULT_FRAMES_TO_SHOW_DAMAGED_REDUCTION) : 0; // Such that the rate of remaining frame reduction is the same as BATTLE_DYNAMICS_FPS
        var frameIdxToPlayDef1Atked = (PbPrimitivesOverride.Instance.getUnderlying().DefaultFramesToShowDamaged - rdfCharacter.DamagedHintRdfCountdown);
        if (0 > frameIdxToPlayDef1Atked) frameIdxToPlayDef1Atked = 0;
        var midway = (DEFAULT_FRAMES_TO_FLASH_DAMAGED >> 1);
        if (remainingFramesToFlash >= midway) {
            flashIntensity = DAMAGED_FLASH_INTENSITY * (DEFAULT_FRAMES_TO_FLASH_DAMAGED - remainingFramesToFlash) / midway;
        } else {
            flashIntensity = DAMAGED_FLASH_INTENSITY * remainingFramesToFlash / midway;
        }
        bool dodgeFlashActive = false;
        if (0 < rdfCharacter.FramesToOmitSoftPushback && rdfCharacter.FramesToOmitSoftPushback == rdfCharacter.FramesInvincible && 0 < chConfig.DodgedFramesInvincible) {
            float dodgeProgress = 1f - Mathf.Clamp01((float)rdfCharacter.FramesToOmitSoftPushback / chConfig.DodgedFramesInvincible);
            float dodgeRampIn = Mathf.SmoothStep(0f, 1f, Mathf.Clamp01(dodgeProgress / DODGE_FLASH_RAMP));
            float dodgeRampOut = 1f - Mathf.SmoothStep(0f, 1f, Mathf.Clamp01((dodgeProgress - (1f - DODGE_FLASH_RAMP)) / DODGE_FLASH_RAMP));
            float dodgeFlashIntensity = DODGE_FLASH_INTENSITY * Mathf.Min(dodgeRampIn, dodgeRampOut);
            if (dodgeFlashIntensity > flashIntensity) {
                flashIntensity = dodgeFlashIntensity;
                dodgeFlashActive = true;
                // Size pop, applied AFTER the facing block above so it overrides that block's "+-1,1" scale while keeping its sign.
                float popSign = (0 > chdFacing.x ? -1f : 1f);
                float popMagnitude = 1f + DODGE_POP_SCALE * (dodgeFlashIntensity / DODGE_FLASH_INTENSITY);
                scaleHolder.Set(popSign * popMagnitude, popMagnitude, this.gameObject.transform.localScale.z);
                this.gameObject.transform.localScale = scaleHolder;
                dodgePopApplied = true;
            } else if (dodgePopApplied) {
                /* [WARNING] The facing block above only rewrites the scale when "chdFacing.x" is non-zero, so the pop must be undone explicitly
                or it would stick for a character whose facing lands exactly on 0. */
                float resetSign = (0 > chdFacing.x ? -1f : 1f);
                scaleHolder.Set(resetSign, 1f, this.gameObject.transform.localScale.z);
                this.gameObject.transform.localScale = scaleHolder;
                dodgePopApplied = false;
            }
        }
        material.SetFloat(MATERIAL_REF_FLASH_INTENSITY, flashIntensity);
        material.SetInt("_EleDamageFlash", 0);
        material.SetColor("_FlashColor", ELE_DAMAGED_COLOR[PbPrimitivesOverride.Instance.getUnderlying().Elets.None]);
        if (0 < flashIntensity && !dodgeFlashActive) {
            if (PbPrimitivesOverride.Instance.getUnderlying().Elets.Fire == rdfCharacter.DamagedElementalAttrs) {
                material.SetInt("_EleDamageFlash", 1);
                material.SetColor("_FlashColor", ELE_DAMAGED_COLOR[PbPrimitivesOverride.Instance.getUnderlying().Elets.Fire]);
            } else if (PbPrimitivesOverride.Instance.getUnderlying().Elets.Thunder == rdfCharacter.DamagedElementalAttrs) {
                material.SetInt("_EleDamageFlash", 1);
                material.SetColor("_FlashColor", ELE_DAMAGED_COLOR[PbPrimitivesOverride.Instance.getUnderlying().Elets.Thunder]);
            }
        }
        /*
        [WARNING] "CharacterState.TurnAround" no longer exists in "serializable_data.proto" -- a 2D sprite cannot be correct for it.

        A turn-around tag has to be scrubbed by "how far has the character rotated", but the rotation is carried only by "facingQ", which is an
        ORIENTATION (a position on the yaw circle), not a rotation HISTORY -- "q" for 75 degrees is bit-identical whether the character is on its
        way from "+x" to "-x" or is already on its way back to "+x" (e.g. reversing at 170 degrees). No amount of algebra over "facingQ" recovers
        that sign; even the engine has to break the exact-90-degrees tie with the input direction instead (see "BaseBattleCollisionFilter::clampChdQ").
        Guessing a start side per sprite would at best mirror the wrong half of the clip, at worst show the character rotating backwards, and only a
        3D model could express the intermediate attitudes faithfully -- hence a character that actually turns is left playing "Walking"/"InAirWalking"
        (already mirrored by "chdFacing.x" below). This is also why "CharacterConfig.has_turn_around_anim" was deleted rather than merely ignored.
        */
        var effNewChState = newCharacterState;
        if (chConfig.HasBtnBCharging && PbPrimitivesOverride.Instance.getUnderlying().BtnBHoldingRdfCntThreshold2 <= rdfCharacter.BtnBHoldingRdfCnt) {
            switch (newCharacterState) {
                case Idle1:
                    if (hasIdle1Charging) {
                        effNewChState = Atk1Charging;
                    }
                    break;
                case Walking:
                    if (hasWalkingCharging) {
                        effNewChState = WalkingAtk1Charging;
                    }
                    break;
                case InAirIdle1NoJump:
                case InAirIdle1ByJump:
                case InAirIdle1BySlipJump:
                    if (hasInAirIdleCharging) {
                        effNewChState = InAirAtk1Charging;
                    }
                    break;
                case InAirIdle2ByJump:
                case InAirIdle1ByWallJump:
                    if (hasInAirIdleCharging && framesInNewState >= chConfig.TrailingRdfChargeableChStates[(int)newCharacterState]) {
                        effNewChState = InAirAtk1Charging;
                    }
                    break;
                case OnWallIdle1:
                    if (hasOnWallCharging) {
                        effNewChState = OnWallAtk1Charging;
                    }
                    break;
                case CrouchIdle1:
                    if (hasCrouchCharging) {
                        effNewChState = CrouchAtk1Charging;
                    }
                    break;
                default:
                    break;
            }
        } else {
            if (InAirIdle1BySlipJump == newCharacterState) {
                effNewChState = InAirIdle1ByJump;
            }
        }

        if (0 < rdfCharacter.Def1BrokenRdfCountdown) {
            effNewChState = Def1Broken;
            //Debug.Log($"@currRdfId={rdfId}, ud={GetUd()} playing framesInNewState={framesInNewState} and newCharacterState={newCharacterState}/effNewChState={effNewChState}, def1BrokenRdfCountdown={rdfCharacter.Def1BrokenRdfCountdown}");
        }

        int targetClipIdx = 0; // We have only 1 frame anim playing at any time
        var curClip = animator.GetCurrentAnimatorClipInfo(TARGET_LAYER)[targetClipIdx].clip;
        var playingAnimName = curClip.name;
        if ((Def1Broken == effNewChState || BlownUp1 == effNewChState || LayDown1 == effNewChState || GetUp1 == effNewChState) && !lookUpTable.ContainsKey(effNewChState)) {
            effNewChState = InAirAtked1; // Fallback
        }
        if (InAirAtked1 == effNewChState && !lookUpTable.ContainsKey(effNewChState)) {
            effNewChState = Atked1; // Fallback
        }
        if (!lookUpTable.ContainsKey(effNewChState)) {
            //Debug.LogWarning(chConfig.SpeciesName + " does not have effNewChState = " + effNewChState + "@FramesInChState=" + framesInNewState);
            effNewChState = Idle1; // Ultimate Fallback
        }
        var targetClip = lookUpTable[effNewChState];

        /*
        [NEGATIVE "LoopingChStates"] A NEGATIVE value means: cycle the FIRST (|value|) RDFs of the clip for as long as the state
        keeps going, then -- once an IMPACT truncates the state -- play the REST of the clip once, so the "commit" part is not skipped.

        The engine stamps "frames_in_ch_state" past "MagicRdfCntInfinite" when "WallImpactMeleeCollision"/"GroundImpactMeleeCollision"
        truncates a state (see "BaseBattle::postStepSingleChdStateCorrection"), which is the phase switch this needs; before that the
        value is just the elapsed time. This is for charge/held states whose duration is bounded by the world (e.g. a retreat that ends
        on a wall) instead of by the clip, where a plain non-looping state would freeze on its last frame for an arbitrary time.

        [WARNING] The impact stamp is "active_frames + startup_frames" (i.e. 65535 + startup for an infinite active phase), NOT a
        constant, hence the anchor below: using "framesInNewState - MagicRdfCntInfinite" directly would start the commit part
        "startup_frames" too late.
        */
        int loopCfg;
        if (null != chConfig.LoopingChStates && chConfig.LoopingChStates.TryGetValue(((int)effNewChState), out loopCfg) && 0 > loopCfg) {
            var loopPrefixRdf = -loopCfg;
            var primitives = PbPrimitivesOverride.Instance.getUnderlying();
            var totRdfCnt = (primitives.BattleDynamicsFps * targetClip.length);
            bool impactTruncated = (framesInNewState >= primitives.MagicRdfCntInfinite);
            float frameIdxInAnim;
            if (impactTruncated) {
                if (0 > impactAnchorRdf) {
                    impactAnchorRdf = framesInNewState;
                }
                frameIdxInAnim = (loopPrefixRdf + (framesInNewState - impactAnchorRdf));
            } else {
                impactAnchorRdf = -1;
                frameIdxInAnim = (framesInNewState % loopPrefixRdf);
            }
            float normalizedTime = (frameIdxInAnim / totRdfCnt);
            if (1.0f < normalizedTime) {
                normalizedTime = 1.0f;
            }
            animator.Play(targetClip.name, TARGET_LAYER, normalizedTime);
            return true;
        }
        /*
        if (BlownUp1 == newCharacterState || LayDown1 == newCharacterState || GetUp1 == newCharacterState) {
            Debug.Log($"@currRdfId={rdfId}, ud={GetUd()} playing framesInNewState={framesInNewState} and newCharacterState={newCharacterState}/effNewChState={effNewChState} while playingAnimName={playingAnimName}");
        }
        */
        if (null == chConfig.LoopingChStates || !chConfig.LoopingChStates.ContainsKey(((int)effNewChState))) {
            if (playingAnimName.Equals(targetClip.name) && INTERRUPT_WAIVE_SET.Contains(effNewChState)) {
                return true;
            }

            var frameIdxInAnim = (Def1Atked1 == newCharacterState ? frameIdxToPlayDef1Atked : framesInNewState);
            var estimatedSecondsInAnim = PbPrimitivesOverride.Instance.getUnderlying().EstimatedSecondsPerRdf * frameIdxInAnim;
            float normalizedTime = (estimatedSecondsInAnim / targetClip.length); // TODO: Anyway to avoid using division here?
            if (1.0f < normalizedTime) {
                normalizedTime = 1.0f;
            }
            animator.Play(targetClip.name, TARGET_LAYER, normalizedTime);
        } else {
            var primitives = PbPrimitivesOverride.Instance.getUnderlying();
            var totRdfCnt = (primitives.BattleDynamicsFps * targetClip.length);
            int animLoopingRdfOffset = chConfig.LoopingChStates[((int)effNewChState)];
            if (animLoopingRdfOffset <= 0 && framesInNewState >= primitives.MagicRdfCntInfinite) {
                /*
                [WARNING] Held states (idle/walking/...) carry the engine's "MagicRdfCntInfinite" stamp in
                "frames_in_ch_state" instead of an elapsed frame count, so a frame-count-derived phase is CONSTANT
                (e.g. 65535 % 30 / 30 = 0.5) and the clip sits on one frame forever -- which reads as a frozen
                animation. Such states are purely visual loops, so drive the phase from wall clock instead.
                */
                float normTime;
                if (0f < targetClip.length) {
                    normTime = (Time.time % targetClip.length) / targetClip.length;
                } else {
                    normTime = 0f;
                }
                animator.Play(targetClip.name, TARGET_LAYER, normTime);
                return true;
            }
            var frameIdxInAnim = framesInNewState;
            if (frameIdxInAnim > animLoopingRdfOffset) {
                var frameIdxInAnimFloat = animLoopingRdfOffset + ((frameIdxInAnim - animLoopingRdfOffset) % (totRdfCnt - animLoopingRdfOffset));
                float normalizedTime = (frameIdxInAnimFloat / totRdfCnt); // TODO: Anyway to avoid using division here?
                if (1.0f < normalizedTime) {
                    normalizedTime = 1.0f;
                }
                animator.Play(targetClip.name, TARGET_LAYER, normalizedTime);
            } else {
                float normalizedTime = (frameIdxInAnim / totRdfCnt); // TODO: Anyway to avoid using division here?
                if (1.0f < normalizedTime) {
                    normalizedTime = 1.0f;
                }
                animator.Play(targetClip.name, TARGET_LAYER, normalizedTime);
            }
        }

        return true;
    }
}
